#include "RiderPawn.h"
#include "PhotoSights.h"

#include "LevelFile.h"
#include "Algo/Find.h"
#include "AnimationRuntime.h"
#include "Camera/CameraComponent.h"
#include "Components/PoseableMeshComponent.h"
#include "DynamicRHI.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "EngineGlobals.h"
#include "EngineUtils.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerInput.h"
#include "HAL/PlatformTime.h"
#include "InputCoreTypes.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "HAL/FileManager.h"
#include "Misc/App.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "MountainStream.h"
#include "LaunchPicture.h"
#include "LifeActor.h"
#include "LoadTime.h"
#include "OpeningFilm.h"
#include "RHI.h"
#include "RideLook.h"
#include "RidePhotos.h"
#include "RideSound.h"
#include "RidersActor.h"
#include "SceneryActor.h"
#include "SnowCover.h"
#include "Styling/CoreStyle.h"
#include "Tasks/Pipe.h"
#include "TestCourse.h"
#include "Widgets/Layout/SBorder.h"

namespace
{
	constexpr double StepSeconds = 1.0 / 120.0;
	constexpr double ToCentimetres = 100.0;
	// Twist lets go quickly, so the board stays where it was turned.
	constexpr double KeyRelease = 1.2, TwistRelease = 10.0;

	FVector ToUnreal(const board::Vec3& V) { return FVector(V.x, V.y, V.z); }

	FString SettingsFile() { return FPaths::ProjectSavedDir() / TEXT("Ride.txt"); }
	UE::Tasks::FPipe& SettingsWriter()
	{
		static UE::Tasks::FPipe Pipe(TEXT("RideSettings"));
		return Pipe;
	}

	/** What a film's script calls a button. */
	std::string ButtonName(ui::Pad Button)
	{
		switch (Button)
		{
		case ui::Cross: return "cross";
		case ui::Circle: return "circle";
		case ui::Square: return "square";
		case ui::Triangle: return "triangle";
		case ui::Up: return "up";
		case ui::Down: return "down";
		case ui::Left: return "left";
		case ui::Right: return "right";
		case ui::Options: return "options";
		default: return "";
		}
	}

	/** Everything on the keyboard. */
	const TArray<FKey>& KeyboardKeys()
	{
		static const TArray<FKey> Keys = []
		{
			TArray<FKey> All;
			EKeys::GetAllKeys(All);
			All.RemoveAll([](const FKey& Key) { return Key == EKeys::AnyKey || Key.IsGamepadKey() || Key.IsMouseButton() || Key.IsTouch() || Key.IsAxis1D() || Key.IsAxis2D() || Key.IsAxis3D(); });
			return All;
		}();
		return Keys;
	}
}

ARiderPawn::ARiderPawn()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	Figure = CreateDefaultSubobject<UPoseableMeshComponent>(TEXT("Figure"));
	Figure->SetupAttachment(RootComponent);
	Figure->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Figure->SetBoundsScale(8.0f); // a fall past a tree can carry the rider 6 m from the board's place
	Figure->AddTickPrerequisiteActor(this); // drawn after this frame's pose is set: otherwise the body is a frame behind the camera and what it holds

	Sound = CreateDefaultSubobject<URideSoundPlayer>(TEXT("Sound"));
	Film = CreateDefaultSubobject<UOpeningFilm>(TEXT("Film"));

	Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
	Camera->SetupAttachment(RootComponent);
	Camera->SetFieldOfView(80.0f);
	// MoveCamera gives the angle across the picture. Unreal would read it as that of a 16:9 one, and zoom in on a tall one.
	Camera->bOverrideAspectRatioAxisConstraint = true;
	Camera->SetAspectRatioAxisConstraint(AspectRatio_MaintainXFOV);
	// The light is set for the ink pass, so exposure is fixed.
	Camera->PostProcessSettings.bOverride_AutoExposureMethod = true;
	Camera->PostProcessSettings.AutoExposureMethod = AEM_Manual;
	Camera->PostProcessSettings.bOverride_AutoExposureApplyPhysicalCameraExposure = true;
	Camera->PostProcessSettings.AutoExposureApplyPhysicalCameraExposure = false;
	Camera->PostProcessSettings.bOverride_AutoExposureBias = true;
	Camera->PostProcessSettings.AutoExposureBias = 0.0f;

	PhotoCamera = CreateDefaultSubobject<URidePhotos>(TEXT("PhotoCamera"));
	PhotoCamera->SetupAttachment(RootComponent);
}

void ARiderPawn::BeginPlay()
{
	Super::BeginPlay();
	Together = MakeUnique<FRideTogether>();
	Newer = MakeUnique<FGameUpdate>(!FRideFilm::IsOn() && !GetHalf());
	if (!FRideFilm::IsOn())
	{
		Clips = MakeUnique<FRideClips>();
	}
	TendControls(); // before the first PlayStation controller found is taken
	UGameViewportClient* Viewport = GetWorld()->GetGameViewport();
	if (Viewport && (Together->HostsAtOnce() || Together->JoinsAtOnce()))
	{
		CoverLeft = 2.0; // the first pictures are drawn before the sky has given its light
		// Laid over the window, because a few pictures come out before the HUD, and M_Ink replaces the pass that
		// would draw a camera fade.
		Cover = SNew(SBorder).BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush")).BorderBackgroundColor(FLinearColor(FColor(231, 220, 200))).Visibility(EVisibility::HitTestInvisible); // ui::paper
		Viewport->AddViewportWidgetContent(Cover.ToSharedRef(), 100);
		CoverStart(0.0);
	}

	const FLoadTime Time(TEXT("the rider, the scenes and the settings"));
	ReadScenes();
	if (FLiveEdit::IsOn() && !FRideFilm::IsOn() && !FRideMeasure::IsOn())
	{
		Live = MakeUnique<FLiveEdit>();
	}
	OwnLevels->Read(); // before the settings, which name the level ridden last
	FString Saved;
	Ui.canPick = URidePhotos::CanPick();
	if (!FRideFilm::IsPlay() && FPaths::FileExists(SettingsFile()) && FFileHelper::LoadFileToString(Saved, *SettingsFile()))
	{
		Ui.load(TCHAR_TO_UTF8(*Saved));
	}
	LightPick->start(Ui.autoLight);
	for (int32 Index = 0; Index < board::Lessons::Count; ++Index)
	{
		Lessons.best[Index] = Ui.stars(Index);
	}

	if (USkeletalMesh* Model = GetDefault<URideLook>()->Rider.LoadSynchronous())
	{
		Figure->SetSkinnedAssetAndUpdate(Model);
		const FReferenceSkeleton& Skeleton = Model->GetRefSkeleton();
		for (const rider::BoneInfo& Bone : rider::bones)
		{
			const int32 Index = Skeleton.FindBoneIndex(Bone.name);
			Rest.Add(Index == INDEX_NONE ? FQuat::Identity : FAnimationRuntime::GetComponentSpaceTransformRefPose(Skeleton, Index).GetRotation());
		}
	}
	else
	{
		UE_LOG(LogTemp, Error, TEXT("No rider model. Run Look/make_look.py with the models in SourceArt."));
	}
}

void ARiderPawn::EndPlay(const EEndPlayReason::Type Reason)
{
	if (!FRideFilm::IsOn() && !FRideMeasure::IsOn())
	{
		StoreSettings();
	}
	SettingsWriter().WaitUntilEmpty();
	FRideFilm::Keep(MoveTemp(Kept), true);
	Clips.Reset(); // finishes writing first
	Together.Reset(); // says goodbye
	OwnLevels.Reset(); // waits for its scripted riders
	Live.Reset();
	if (Cover)
	{
		CoverLeft = 0.0;
		CoverStart(0.0);
	}
	Film->PutAway();
	DualSense.Close();
	Super::EndPlay(Reason);
}

void ARiderPawn::ChooseCourse(int32 Number)
{
	board::Together& Session = Together->Session;
	if (Session.guest() && Session.course() > 0 && (Number != Session.course() || Session.errand() >= 0))
	{
		return; // the host picks
	}
	if (!bAllReady && Session.propose(Number))
	{
		return; // everybody is asked first, and MeetFriends goes on from here
	}
	Lessons.leave();
	Missions->leave();
	Raise(static_cast<board::CourseId>(Number - 1), 1.0);
	ResetRide();
	if (Session.stage() == board::Together::Hosting && (Number != Session.course() || Session.errand() >= 0))
	{
		Session.choose(Number, *Course->GetCourse());
	}
}

void ARiderPawn::ChooseLesson(int32 Index)
{
	Missions->leave();
	Lessons.choose(Index);
	ResetRide();
}

/** Everything in BoardSim/data/scenes, read afresh at each start, so a scene can be changed without building the game. */
void ARiderPawn::ReadScenes()
{
	board::SceneBook& Book = board::scenes();
	Book.clear();
	const FString Folder = FPaths::Combine(FPaths::ProjectDir(), TEXT("BoardSim/data/scenes"));
	const auto Read = [&](const FString& File, bool bCast)
	{
		FString Text;
		if (!FFileHelper::LoadFileToString(Text, *(Folder / File)))
		{
			UE_LOG(LogTemp, Error, TEXT("Could not read the scenes in %s"), *File);
			return;
		}
		const std::string Words = TCHAR_TO_UTF8(*Text);
		const std::string Wrong = bCast ? Book.readCast(Words) : Book.read(TCHAR_TO_UTF8(*FPaths::GetBaseFilename(File)), Words);
		if (!Wrong.empty())
		{
			UE_LOG(LogTemp, Error, TEXT("Scenes: %s, %s"), *File, UTF8_TO_TCHAR(Wrong.c_str()));
		}
	};
	Read(TEXT("cast.txt"), true);
	TArray<FString> Files;
	IFileManager::Get().FindFiles(Files, *(Folder / TEXT("*.scene")), true, false);
	for (const FString& File : Files)
	{
		Read(File, false);
	}
	// What has been recorded of it, on a computer that has the recordings. The rest is only written.
	FString Spoken;
	if (FFileHelper::LoadFileToString(Spoken, *FPaths::Combine(FPaths::ProjectDir(), TEXT("BoardSim/data/private/spoken.txt")), FFileHelper::EHashOptions::None, FILEREAD_Silent))
	{
		Book.readSpoken(TCHAR_TO_UTF8(*Spoken));
		for (auto Line = Book.recorded.begin(); Line != Book.recorded.end();)
		{
			Line = URideSoundPlayer::HasRecording(Line->first) ? std::next(Line) : Book.recorded.erase(Line);
		}
		Sound->LoadScenes();
	}
}

void ARiderPawn::TendLevels(double DeltaSeconds)
{
	LevelNoteLeft -= DeltaSeconds;
	if (Shoot || FRideMeasure::IsOn() || GetHalf() == 2)
	{
		return; // the first half looks after the files
	}
	for (const int32 Number : OwnLevels->Watch(DeltaSeconds))
	{
		if (Number != CourseNumber || (IsTogether() && !Together->IsHomely()) || Lessons.current() >= 0 || Missions->chosen())
		{
			continue;
		}
		const board::OwnLevel& File = *board::fileLevel(static_cast<board::CourseId>(Number - 1));
		const bool bGood = File.good();
		if (Live)
		{
			std::string Words = bGood ? "ok" : "";
			for (const std::string& Wrong : File.wrong)
			{
				Words += Wrong + "\n";
			}
			Live->Result(Words);
		}
		LevelNote = bGood ? std::string("Level reloaded") : "The level file has a mistake. See " + std::string(TCHAR_TO_UTF8(*OwnLevels->ReportFor(Number)));
		LevelNoteLeft = bGood ? 2.5 : 6.0;
		if (!IsTogether())
		{
			bLevelWaits = bGood;
			LevelNote = bGood ? std::string("The level has changed. Pause to see it") : LevelNote;
		}
		else if (bGood)
		{
			CourseNumber = 0; // so that it is built again
			board::Together& Session = Together->Session;
			const bool bSame = Session.stage() == board::Together::Hosting && Session.course() == Number;
			ChooseCourse(Number);
			if (bSame)
			{
				Session.choose(Number, *Course->GetCourse()); // the other half reads the file again too
			}
			if (!Ui.paused())
			{
				Ui.arrive(Number);
			}
		}
	}
	// Nobody has the ground changed under them at speed.
	if (bLevelWaits && !Ui.placing() && (Ui.paused() || Sim.s.fall != board::Fall::None || Timer.finish > 0.0))
	{
		RebuildHere();
		LevelNote = "Level reloaded";
		LevelNoteLeft = 2.5;
	}
}

void ARiderPawn::RebuildHere()
{
	const board::Standing Stood = LastStretch.leave(Sim.s, *Course->GetCourse());
	const board::LiveRide Stretch = LastStretch;
	const double Rode = Timer.time;
	const board::CourseId Id = static_cast<board::CourseId>(CourseNumber - 1);
	CourseNumber = 0; // so that it is built again
	Raise(Id, 1.0);
	const board::Course& Hill = *Course->GetCourse();
	const bool bPractice = Ui.practicing();
	const board::State There = Stood.on(Hill);
	board::LessonStart From;
	if (bPractice)
	{
		From = Ui.practice().start(Hill);
	}
	else
	{
		From.course = Id;
		From.x = There.pos.x;
		From.y = There.pos.y;
		From.heading = There.heading;
		From.speed = board::length(There.vel);
	}
	bPartWay = true;
	StartFrom(From);
	if (!bPractice)
	{
		Sim.s = There;
		Timer.returned(Hill, Sim.s, Rode);
		LastStretch = Stretch;
		const board::Vec3 Along = board::length(There.vel) > 1.0 ? board::onPlane(There.vel, There.up) : board::onPlane({1, 0, 0}, There.up);
		PreviousPosition = ToUnreal(There.pos);
		Up = ToUnreal(There.up);
		Watch.restart(Sim.s, Along, Hill);
		LeanAim.reset(Along);
		Course->GetSnow()->Restart(Sim.s);
		Pose(StepSeconds, 1.0);
	}
	Spots->plant(GetWholeRide()); // to try the new bit again and again from here
	const board::Vec3 Place = Spots->place();
	Course->ShowMarks(Lessons, &Place);
	bToldWhere = false;
}

void ARiderPawn::TendTalk(double DeltaSeconds)
{
	if (!Live)
	{
		return;
	}
	const board::OwnLevel* Own = board::riddenLevel(static_cast<board::CourseId>(CourseNumber - 1));
	const bool bCan = Ui.pausing() && Own && !IsTogether();
	if (bCan && !bToldWhere)
	{
		Live->Tell(LastStretch.tell(Sim.s, *Course->GetCourse(), Own->layout, TCHAR_TO_UTF8(*OwnLevels->FileOf(CourseNumber))));
	}
	bToldWhere = bCan;
	const APlayerController* Player = Cast<APlayerController>(GetController());
	const bool bHeld = Player && (Player->IsInputKeyDown(EKeys::T) || (!GetHalf() && Player->IsInputKeyDown(EKeys::Gamepad_FaceButton_Top)) || (DualSense.Get().buttons & dualsense::Triangle) != 0);
	Live->Hold(bCan && bHeld);
	Live->Update(DeltaSeconds);
}

void ARiderPawn::ChooseMission(int32 Index)
{
	board::Together& Session = Together->Session;
	const bool bHosting = Session.stage() == board::Together::Hosting;
	if (Session.guest() && Session.course() > 0 && Index != Session.errand())
	{
		return; // the host picks
	}
	if (!bAllReady && Session.propose(CourseNumber, Index))
	{
		return;
	}
	Lessons.leave();
	Missions->choose(Index);
	Missions->duo = IsTogether() && Session.people().size() == 2;
	Missions->seat = Session.guest() ? 1 : 0;
	ResetRide();
	if (bHosting)
	{
		Session.choose(CourseNumber, *Course->GetCourse(), Index);
	}
}

/** Two players in the campaign: each game has the whole mission, and only tells the other one how far its player is. */
void ARiderPawn::ShareMission()
{
	board::Together& Session = Together->Session;
	if (Missions->chosen() && Session.stage() == board::Together::Hosting && Session.people().size() > 2)
	{
		TGuardValue<bool> Going(bAllReady, true);
		ChooseCourse(CourseNumber); // it has room for two
		Ui.arrive(CourseNumber);
	}
	if (Missions->duo && (!IsTogether() || Session.people().size() != 2))
	{
		Missions->duo = false; // the other one has gone, and it goes on alone
	}
	board::Duet& Duet = Ui.duet;
	Duet.on = Missions->duo && Missions->chosen();
	if (!Duet.on)
	{
		Duet.theirs = {};
		Together->Split.SetWhole(false);
		return;
	}
	// The mission's own bytes, and behind them what goes on in its scenes.
	board::Bytes Mine = Missions->packed(), Theirs = Session.heard(), Scenes;
	const std::vector<uint8_t> Told = Duet.packed();
	Mine.insert(Mine.end(), Told.begin(), Told.end());
	Session.share(Mine);
	if (Theirs.size() > board::Duet::size)
	{
		Scenes.assign(Theirs.end() - board::Duet::size, Theirs.end());
		Theirs.resize(Theirs.size() - board::Duet::size);
	}
	Missions->hear(Theirs);
	Duet.hear(Scenes);
	Together->Split.SetWhole(Duet.mine.idle && Duet.theirs.idle);
}

void ARiderPawn::NextLesson()
{
	Lessons.next();
	ResetRide();
}

/** Builds the course unless it already stands. */
void ARiderPawn::Raise(board::CourseId Id, double NewSteepness)
{
	const int32 Number = static_cast<int32>(Id) + 1;
	if (Number != CourseNumber || NewSteepness != Steepness)
	{
		bLevelWaits = false; // whichever it is, it comes from what was read last
		Lift->cancel(); // before its course goes
		CourseNumber = Number;
		Steepness = NewSteepness;
		Out->clear();
		Sound->Forget();
		const FLoadTime Time(TEXT("a hill, in all"));
		TendLight(); // first, so that the shadows are worked out once
		LightPick->built();
		Course->Build(Id, Steepness);
		Sound->Surround(*Course->GetCourse(), *Course->GetScenery());
	}
}

void ARiderPawn::ResetRide()
{
	TendLight();
	board::LessonStart From;
	From.x = 0.0;
	From.y = Course->GetCourse()->startY;
	From.speed = StartSpeed;
	if (Lessons.current() >= 0)
	{
		Lessons.goofy = Ui.settings.goofy;
		Lessons.stick = &LeanAim;
		Lessons.retry();
		From = Lessons.start();
		Raise(From.course, From.steepness);
	}
	if (Missions->chosen())
	{
		From = Missions->start();
		Raise(From.course, From.steepness);
	}
	bPartWay = false;
	const board::Mountain::Drop* Drop = Ui.drop();
	if (Drop && Lessons.current() < 0 && !Missions->chosen() && Course->GetCourse()->mountain) // picked on the map
	{
		board::Vec3 At;
		board::theMountain().dropAt(Drop->trail, Drop->point, At, From.heading);
		From.x = At.x;
		From.y = At.y;
		From.speed = board::Mountain::dropSpeed;
		bPartWay = true;
	}
	if (Lessons.current() < 0 && !Missions->chosen() && IsTogether()) // a mission has its own places for two
	{
		const board::Vec3 Place = Together->Session.company.beside(*Course->GetCourse(), {From.x, From.y, 0.0}, From.heading, Together->Session.seat());
		From.x = Place.x;
		From.y = Place.y;
	}
	StartFrom(From);
}

void ARiderPawn::StartFrom(const board::LessonStart& From)
{
	Lift->cancel();
	Lost.clear();
	LastStretch.clear();
	Out->clear();
	Photos->clear();
	Photos->sights = board::photoSights(*Course->GetCourse(), Course->GetScenery()->GetAround());
	PhotoCamera->Clear();
	PhotoDue.reset();
	Together->Session.placed();
	Course->PressRide(Together->Session.sharesSnow()); // before anything reads the ground
	const board::Vec3 Place{From.x, From.y, 0.0};
	if (Course->GetCourse()->mountain && Together->Session.snowDue(Place, false))
	{
		Course->PressTogether(Together->Session, Place, false); // also what lies right here, now that nobody rides on it
	}
	// Friends all find the same ground, but in a mission where the hill does odd things that is what it is about.
	Course->RearmBlasts(IsTogether() && !(Missions->chosen() && Missions->mission().omens.any()));
	Course->ShowMarks(Lessons);
	const board::Ground Start = Course->GetCourse()->sample(From.x, From.y);
	Sim.reset(Start.point, board::onPlane(From.heading, Start.normal), From.speed);
	PreviousPosition = ToUnreal(Sim.s.pos);
	Watch.style = Ui.settings.camera;
	Watch.goofy = Ui.settings.goofy;
	Watch.restart(Sim.s, bPartWay ? Sim.s.heading : board::onPlane({1, 0, 0}, Start.normal), *Course->GetCourse()); // downhill, also when starting sideways
	LeanAim.reset(bPartWay ? Sim.s.heading : board::onPlane({1, 0, 0}, Start.normal));
	Helper.reset();
	Up = ToUnreal(Start.normal);
	LeanKeys = FeetKeys = TwistKeys = ForeKeys = PressKeys = FKeyAxis();
	Course->GetSnow()->Restart(Sim.s);
	Course->GetLife()->Restart(Sim.s);
	const bool bMission = Missions->chosen();
	Course->GetRiders()->Restart(Sim.s, Lessons.current() >= 0 || IsTogether() || Ui.practicing() || (bMission && !Missions->crowd()), Lessons.current() < 0 && !bPartWay && !bMission && Course->GetCourse()->charges().empty(), // a ghost would ride another ground
		Ui.settings.rivals && !bMission);
	if (bMission && Course->GetRiders()->GetPeople())
	{
		Missions->begin(*Course->GetRiders()->GetPeople(), *Course->GetCourse(), Sim.s);
		rider::Outfit Wears;
		bool bTheirGoofy = false;
		if (Missions->chair() > 0.0 && Missions->partner(Wears, bTheirGoofy))
		{
			if (Missions->duo)
			{
				AgreeOnLift(FPlatformTime::Seconds()); // so that both find the same chair
				Lift->boardWith(Sim.s, Ui.settings.goofy, *Course->GetCourse(), Missions->chair(), Missions->seat ? -1.0 : 1.0);
			}
			else
			{
				Lift->board(Sim.s, Ui.settings.goofy, *Course->GetCourse(), Missions->chair(), Wears, bTheirGoofy);
			}
			Lift->also = Missions->along();
			PreviousPosition = ToUnreal(Sim.s.pos);
			Watch.restart(Sim.s, Sim.s.vel, *Course->GetCourse());
			LeanAim.reset(Sim.s.vel);
			Course->GetSnow()->Restart(Sim.s);
		}
	}
	Course->GetScenery()->AskHours(bMission ? Missions->hours() : -1.0);
	Animator.reset();
	Coach.reset();
	Feel.reset();
	Motors.reset();
	Sound->Reset();
	Spots->clear();
	if (Shoot && Shoot->Script.play.on)
	{
		const board::FilmScript::Play& Play = Shoot->Script.play;
		Stand = MakeUnique<board::StandIn>(*Course->GetCourse(), board::StandIn::Way{Play.level, static_cast<unsigned>(Play.seed), Play.speed, Play.weave, Play.wave, 0.0, Play.goofy});
	}
	Accumulator = FallTime = 0.0;
	Timer.reset();
	RideInput = FRideInput();
	Hands = board::Input();
	Pose(StepSeconds, 1.0); // so that a menu has the new start behind it
	KeepNewRide(Lessons.current() >= 0 || IsTogether() || bMission);
}

bool ARiderPawn::IsTogether() const
{
	return Together && Together->Session.together();
}

void ARiderPawn::GoToFriend(int32 Who)
{
	board::LessonStart From;
	board::Vec3 At;
	if (Together->Session.company.find(Who, At, From.heading, From.speed))
	{
		At = Together->Session.company.beside(*Course->GetCourse(), At, From.heading, 0);
		From.x = At.x;
		From.y = At.y;
		bPartWay = true;
		StartFrom(From);
	}
}

void ARiderPawn::MeetFriends()
{
	Together->Update(Ui.atFriends(), Ui.settings.stacked);
	TendControls();
	board::Together& Session = Together->Session;
	if (Together->NeedsHost()) // also when a session with others has ended
	{
		ShareHill();
	}
	if (Together->TakeShown() && GetHalf() == 1)
	{
		ResetRide(); // both begin at the top
	}
	if (GetHalf() == 2 && !Cover && FramesDrawn >= 300)
	{
		Together->Split.SetReady();
	}
	if (GetHalf() == 2 && Session.stage() == board::Together::Joined && Session.turn() != HillTurn)
	{
		if (OwnLevels->Read().Contains(CourseNumber))
		{
			CourseNumber = 0; // the file has changed, so it is built again
		}
	}
	if (Session.stage() == board::Together::Joined && Session.course() > 0 && Session.turn() != HillTurn)
	{
		HillTurn = Session.turn();
		Course->PressRide(false); // the player's own last ride, on their own snow
		if (Session.errand() >= 0 && Session.errand() < board::Missions::count())
		{
			ChooseMission(Session.errand());
			Session.standing(*Course->GetCourse());
			Ui.arriveMission(Session.errand());
		}
		else
		{
			ChooseCourse(Session.course());
			Session.standing(*Course->GetCourse());
			Ui.arrive(CourseNumber);
		}
	}
	if (Session.agreed())
	{
		const board::Together::Plan Next = Session.plan();
		if (Next.errand >= 0 && Session.people().size() != 2)
		{
			Session.withdraw(); // a mission has room for two
		}
		else
		{
			TGuardValue<bool> Going(bAllReady, true);
			if (Next.errand >= 0)
			{
				ChooseMission(Next.errand);
				Ui.arriveMission(Next.errand);
			}
			else
			{
				Ui.arrive(Next.number); // first, as it knows where on the mountain they start
				ChooseCourse(Next.number);
			}
			Session.withdraw(); // also when it was the hill they are on
		}
	}
	ShareMission();
	// A guest's own last ride gets its number from the host a moment after the new start, and may lie right here. Over a slow
	// connection that moment has passed, and then it waits like all other snow: nothing moves the ground under somebody who rides.
	const bool bJustPlaced = Timer.time < 0.25 && Sim.s.fall == board::Fall::None && !Sim.s.airborne;
	board::Vec3& Place = Sim.s.pos;
	const board::Mountain* Mountain = Course->GetCourse()->mountain;
	const bool bRiding = !bJustPlaced && !Sim.s.seated; // up in a chair the snow can change
	if (Mountain && Session.snowDue(Place, bRiding))
	{
		const double Before = Mountain->height(Place.x, Place.y);
		Course->PressTogether(Session, Place, bRiding);
		const double Moved = Mountain->height(Place.x, Place.y) - Before;
		if (bJustPlaced && !Sim.s.seated && Moved != 0.0)
		{
			Place.z += Moved;
			PreviousPosition = ToUnreal(Place);
			Course->GetSnow()->Restart(Sim.s);
		}
	}
}

void ARiderPawn::ShareHill()
{
	Course->PressRide(false); // from here on, rides go to everybody
	Lessons.leave();
	Raise(static_cast<board::CourseId>(CourseNumber - 1), 1.0); // a lesson may have had it flatter
	Together->HostSplit(CourseNumber, *Course->GetCourse());
	ResetRide();
}

void ARiderPawn::TendControls()
{
	const FSplitScreen& Split = Together->Split;
	DualSense.Choose(GetHalf() ? Split.GetPad() : FDualSensePad::First);
	DualSense.SetBeside(Split.GetOtherWindow());
	DualSense.SetPlayer(GetHalf());
}

double ARiderPawn::ReadOtherPad(const FKey& Key) const
{
	const APlayerController* Player = Cast<APlayerController>(GetController());
	return GetHalf() || !Player || !Player->PlayerInput ? 0.0 : Player->PlayerInput->GetRawKeyValue(Key);
}

void ARiderPawn::DoWithFriends(const ui::Commands& Wanted)
{
	switch (Wanted.friends)
	{
	case ui::Commands::Host:
		Course->PressRide(false); // from here on, rides go to everybody
		Lessons.leave();
		Missions->leave();
		Raise(static_cast<board::CourseId>(Ui.course() - 1), 1.0);
		Together->Host(CourseNumber, *Course->GetCourse());
		ResetRide(); // without the other people
		break;
	case ui::Commands::Join:
		Together->Join(Wanted.who);
		break;
	case ui::Commands::JoinCode:
		Together->JoinCode(static_cast<int32>(Wanted.who));
		break;
	case ui::Commands::Invite:
		Together->Invite(Wanted.who);
		break;
	case ui::Commands::GoTo:
		GoToFriend(static_cast<int32>(Wanted.who));
		break;
	case ui::Commands::Leave:
		Together->Leave();
		break;
	case ui::Commands::Split:
		StoreSettings();
		SettingsWriter().WaitUntilEmpty();
		IFileManager::Get().Copy(*(FPaths::ProjectDir() / TEXT("Saved_Two/Ride.txt")), *SettingsFile(), false); // the second player starts out with the same ones, and keeps their own from then on
		Missions->leave();
		Lessons.leave();
		Raise(static_cast<board::CourseId>(Ui.course() - 1), 1.0);
		Together->StartSplit(CourseNumber, DualSense.GetId());
		break;
	case ui::Commands::Unsplit:
		Together->EndSplit();
		break;
	case ui::Commands::Agree:
		Together->Session.agree();
		break;
	case ui::Commands::Stay:
		Together->Session.withdraw();
		break;
	case ui::Commands::Swap:
		Together->Split.SwapControls();
		break;
	default:
		break;
	}
}

void ARiderPawn::TendClips(double DeltaSeconds)
{
	if (Clips)
	{
		// Scenes belong to the ride, menus and the opening film don't.
		Clips->Follow(!Ui.paused() || Ui.telling(), Ui.settings.clip, CourseNumber, GetHalf() > 0, GetWorld()->GetAudioDeviceRaw(), DeltaSeconds);
		Ui.canClip = Clips->IsPossible();
	}
}

void ARiderPawn::WatchFriends(double DeltaSeconds)
{
	if (!IsTogether())
	{
		return;
	}
	const double Now = FPlatformTime::Seconds();
	board::Snow& Snow = Course->GetSnow()->GetSnow();
	for (WatchTime += DeltaSeconds; WatchTime >= StepSeconds;)
	{
		WatchTime -= StepSeconds;
		Course->GetRiders()->StepFriends(Together->Session.company, Snow, Now - WatchTime, StepSeconds);
	}
	Course->GetRiders()->Draw(Snow, &Together->Session.company, Camera->GetComponentLocation(), Camera->GetForwardVector(), DeltaSeconds, WatchTime / StepSeconds);
	Course->GetSnow()->SetGroomer(Course->GetRiders()->GetGroomer(), Camera->GetComponentLocation());
	static const std::vector<board::Grain> Still;
	const board::Life* Life = Course->GetLife()->GetLife();
	Course->GetSnow()->Draw(Sim.s, *Course->GetCourse(), Camera->GetComponentLocation(), Life ? Life->gusts.haze : Still);
}

ui::MenuInput ARiderPawn::ReadMenuInput()
{
	struct FMatch
	{
		dualsense::Button Button;
		FKey Key;
		ui::Pad Bit;
	};
	static const FMatch Buttons[] = {
		{dualsense::Cross, EKeys::Gamepad_FaceButton_Bottom, ui::Cross},
		{dualsense::Circle, EKeys::Gamepad_FaceButton_Right, ui::Circle},
		{dualsense::Square, EKeys::Gamepad_FaceButton_Left, ui::Square},
		{dualsense::Triangle, EKeys::Gamepad_FaceButton_Top, ui::Triangle},
		{dualsense::Up, EKeys::Gamepad_DPad_Up, ui::Up},
		{dualsense::Down, EKeys::Gamepad_DPad_Down, ui::Down},
		{dualsense::Left, EKeys::Gamepad_DPad_Left, ui::Left},
		{dualsense::Right, EKeys::Gamepad_DPad_Right, ui::Right},
		{dualsense::Options, EKeys::Gamepad_Special_Right, ui::Options},
		{dualsense::Create, EKeys::Gamepad_Special_Left, ui::Create},
	};
	ui::MenuInput In;
	if (Shoot) // only the script plays
	{
		In.hasPad = true;
		for (const board::FilmScript::Press& Press : Shoot->Script.presses)
		{
			const bool bNow = Shoot->Passed(Press.at), bHeld = Shoot->GetTime() >= Press.at && Shoot->GetTime() < Press.at + Press.held;
			const FMatch* Match = Algo::FindByPredicate(Buttons, [&](const FMatch& Each) { return Press.key == ButtonName(Each.Bit); });
			if (!Match)
			{
				if (bNow)
				{
					In.keys.push_back(Press.key);
				}
				In.holding |= bHeld && Press.key == Ui.settings.keys[static_cast<int32>(ui::Action::Restart)];
				continue;
			}
			In.pressed |= bNow ? static_cast<uint32>(Match->Bit) : 0u;
			In.held |= bHeld ? static_cast<uint32>(Match->Bit) : 0u;
		}
		return In;
	}
	const APlayerController* Player = Cast<APlayerController>(GetController());
	if (!Player || !Player->PlayerInput)
	{
		return In;
	}
	for (const FKey& Key : KeyboardKeys())
	{
		if (Player->WasInputKeyJustPressed(Key))
		{
			In.keys.emplace_back(TCHAR_TO_UTF8(*Key.ToString()));
		}
	}
	const auto IsDown = [&](ui::Action Action) { return Player->IsInputKeyDown(FKey(FName(UTF8_TO_TCHAR(Ui.settings.keys[static_cast<int32>(Action)].c_str())))); };
	In.holding = IsDown(ui::Action::Restart);
	In.jumping = IsDown(ui::Action::Jump);
	In.leaving = Player->IsInputKeyDown(EKeys::Escape) || Player->IsInputKeyDown(EKeys::BackSpace);
	In.keysX = (Player->IsInputKeyDown(EKeys::D) ? 1.0 : 0.0) - (Player->IsInputKeyDown(EKeys::A) ? 1.0 : 0.0);
	In.keysY = (Player->IsInputKeyDown(EKeys::S) ? 1.0 : 0.0) - (Player->IsInputKeyDown(EKeys::W) ? 1.0 : 0.0);
	for (const FMatch& Match : Buttons)
	{
		const bool bOther = !GetHalf() && Player->WasInputKeyJustPressed(Match.Key);
		bOtherPad |= bOther;
		if (bOther || DualSense.WasJustPressed(Match.Button))
		{
			In.pressed |= Match.Bit;
		}
		if ((!GetHalf() && Player->IsInputKeyDown(Match.Key)) || (DualSense.Get().buttons & Match.Button))
		{
			In.held |= Match.Bit;
		}
	}
	const double OtherX = ReadOtherPad(EKeys::Gamepad_LeftX), OtherY = ReadOtherPad(EKeys::Gamepad_LeftY);
	bOtherPad |= FMath::Max(FMath::Abs(OtherX), FMath::Abs(OtherY)) > 0.5;
	In.stickX = DualSense.IsConnected() ? DualSense.Get().leftX : OtherX;
	In.stickY = DualSense.IsConnected() ? DualSense.Get().leftY : -OtherY;
	In.trigger = FMath::Max(FMath::Max(DualSense.Get().l2, DualSense.Get().r2), FMath::Max(ReadOtherPad(EKeys::Gamepad_LeftTriggerAxis), ReadOtherPad(EKeys::Gamepad_RightTriggerAxis)));
	In.filmLeft = Film->GetSecondsLeft();
	if (bFilmAhead)
	{
		bFilmAhead = LaunchPicture::HasFilm();
		In.filmLeft = bFilmAhead ? 60.0 : 0.0; // the title comes up on 0
	}
	if (DualSense.Get().buttons & (dualsense::ZL | dualsense::ZR))
	{
		In.trigger = 1.0;
	}
	bOtherPad |= In.trigger > 0.5 && !DualSense.IsConnected();
	In.hasPad = DualSense.IsConnected() || (!GetHalf() && (bOtherPad || FSlateApplication::Get().IsGamepadAttached())); // also one that has not been touched yet
	In.nintendo = DualSense.IsNintendo();
	In.xbox = !DualSense.IsPlayStation() && !In.nintendo;

	float MouseX = 0.0f, MouseY = 0.0f;
	int32 Width = 0, Height = 0;
	Player->GetViewportSize(Width, Height);
	if (bCursor && Height > 0 && Player->GetMousePosition(MouseX, MouseY))
	{
		In.mouseX = MouseX * ui::Canvas::height / Height;
		In.mouseY = MouseY * ui::Canvas::height / Height;
		In.click = Player->WasInputKeyJustPressed(EKeys::LeftMouseButton);
	}
	return In;
}

ui::RideView ARiderPawn::GetRideView() const
{
	ui::RideView View;
	View.state = &Sim.s;
	View.tune = &Sim.tune;
	View.course = Course->GetCourse();
	View.input = Hands;
	View.stick = &LeanAim;
	View.update = Newer ? &Newer->Get() : nullptr;
	View.time = Timer.time;
	View.finish = Timer.finish;
	View.lesson = &Lessons.view();
	View.mission = &Missions->view();
	View.advice = Coach.advice().line;
	View.landed = Coach.advice().kind == board::Advice::Landing;
	View.note = Spots->line();
	View.noteStrength = Spots->strength();
	if (LevelNoteLeft > 0.0)
	{
		View.note = LevelNote;
		View.noteStrength = FMath::Min(1.0, LevelNoteLeft);
	}
	if (Clips)
	{
		View.clip = TCHAR_TO_UTF8(*Clips->GetLine());
		View.clipStrength = Clips->GetStrength();
	}
	View.photos = &Photos->album;
	View.photoSaid = PhotoCamera->GetLine();
	View.returns = Spots->returns() + (bPartWay ? 1 : 0);
	View.friends = Crew ? &CrewView : Together ? &Together->GetView() : nullptr;
	View.riders = Course->GetRiders() ? Course->GetRiders()->GetPeople() : nullptr;
	View.camera = &Watch;
	View.trees = &Course->GetScenery()->GetAround().trees;
	View.spot = Spots->any();
	View.found = FoundTrail;
	View.lifted = Lift->on();
	View.idle = Missions->idle();
	View.skip = Lift->hint();
	if (Live)
	{
		View.live = !board::riddenLevel(static_cast<board::CourseId>(CourseNumber - 1)) ? ui::RideView::BuiltIn : Live->IsHeard() ? ui::RideView::Listens : ui::RideView::Nobody;
		View.talk = Live->GetLine();
	}
	View.cover = FMath::Max(Lift->fade(), Missions->gone.on() ? 0.0 : Lost.fade());
	return View;
}

const std::vector<ui::Vertex>& ARiderPawn::DrawUi(double Aspect)
{
	static const std::vector<ui::Vertex> Nothing;
	if (Together)
	{
		Together->Locate();
	}
	if (Crew)
	{
		for (ui::FriendsView::Person& Friend : CrewView.here)
		{
			Friend.seen = Crew->company.spot(static_cast<int>(Friend.id), Friend.head, Friend.there);
		}
	}
	if (Live && Live->IsLooking())
	{
		return Nothing;
	}
	const bool bWritten = !FRideFilm::IsOn() || (Shoot && (Shoot->Script.play.on || Shoot->Script.hud >= 0));
	return Course && bWritten ? Ui.draw(GetRideView(), Aspect) : Nothing;
}

void ARiderPawn::RunMenus(double DeltaSeconds)
{
	// Lessons name the controls of whatever was used last.
	Lessons.device = !Ui.onPad() ? board::Device::Keyboard : DualSense.IsPlayStation() ? board::Device::PlayStation : DualSense.IsNintendo() ? board::Device::Nintendo : board::Device::Xbox;
	const ui::MenuInput Pressed = ReadMenuInput();
	ui::Commands Wanted = Ui.update(PhotoCamera->IsAsking() ? ui::MenuInput() : Pressed, GetRideView(), DeltaSeconds);
	if (FString Folder; PhotoCamera->TakeAnswer(Folder))
	{
		Ui.settings.pictures = TCHAR_TO_UTF8(*Folder);
		Wanted.settingsChanged = true;
	}
	if (Course && Course->GetRiders())
	{
		Course->GetRiders()->SetVisiting(Ui.visiting());
		if (!bToldFinished && !Ui.visiting() && Course->GetRiders()->GetGhosts())
		{
			bToldFinished = true;
			Course->GetRiders()->GetGhosts()->eachFinished([this](const std::string& Run) { Ui.finishedBefore(Run); });
		}
	}
	if (Wanted.settingsChanged)
	{
		StoreSettings(); // the settings themselves are read wherever they are used
	}
	if (Wanted.course > 0 && board::standing(static_cast<board::CourseId>(Wanted.course - 1)))
	{
		ChooseCourse(Wanted.course);
	}
	else if (Wanted.lesson >= 0)
	{
		ChooseLesson(Wanted.lesson);
	}
	else if (Wanted.mission >= 0)
	{
		ChooseMission(Wanted.mission);
	}
	else if (Wanted.restart || (Lessons.current() >= 0 && Lessons.goofy != Ui.settings.goofy)) // a lesson's edges change sides with the stance
	{
		ResetRide();
	}
	else if (Wanted.back)
	{
		ReturnToSpot();
	}
	else if (Missions->moves()) // to the top again, or to where everybody meets
	{
		ResetRide();
	}
	else if (Wanted.getUp && Sim.s.fall != board::Fall::None)
	{
		if (!Sim.s.rising && Course->GetRiders()->GetPeople())
		{
			Sim.s.helped = Course->GetRiders()->GetPeople()->help(Sim.s, Animator); // somebody near comes to pull them up
		}
		Sim.s.rising = true; // the Animator gets the rider up, and says when in holdBack
	}
	if (Wanted.practice != ui::Commands::None)
	{
		PracticeSpot(Wanted.practice);
	}
	if (Wanted.skip)
	{
		Lift->skip();
	}
	if (Wanted.saveSpot)
	{
		SaveSpot();
	}
	if (Wanted.saveClip && Clips)
	{
		const FString Level = UTF8_TO_TCHAR(board::levelOf(static_cast<board::CourseId>(CourseNumber - 1)).name);
		Clips->Save(GetHalf() ? FString::Printf(TEXT("%s, player %d"), *Level, GetHalf()) : Level); // two players may press in the same second
	}
	if (Wanted.savePhoto >= 0)
	{
		PhotoCamera->Save(Wanted.savePhoto, UTF8_TO_TCHAR(board::levelOf(static_cast<board::CourseId>(CourseNumber - 1)).name), UTF8_TO_TCHAR(Ui.settings.pictures.c_str()));
	}
	if (Wanted.pickPictures)
	{
		PhotoCamera->Pick(UTF8_TO_TCHAR(Ui.settings.pictures.c_str()));
	}
	DoWithFriends(Wanted);
	if (Wanted.update && Newer->Proceed()) // the new version is about to take this one's place
	{
		StoreSettings();
		FPlatformMisc::RequestExit(false);
	}
	if (Wanted.quit)
	{
		UKismetSystemLibrary::QuitGame(this, Cast<APlayerController>(GetController()), EQuitPreference::Quit, false);
	}
	ShowCursor(Ui.paused());
}

void ARiderPawn::ShowCursor(bool bShow)
{
	APlayerController* Player = Cast<APlayerController>(GetController());
	if (!Player || bShow == bCursor)
	{
		return;
	}
	bCursor = bShow;
	Player->SetShowMouseCursor(bShow);
	if (bShow)
	{
		FInputModeGameAndUI Mode;
		Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
		Mode.SetHideCursorDuringCapture(false);
		Player->SetInputMode(Mode);
	}
	else
	{
		Player->SetInputMode(FInputModeGameOnly());
	}
}

void ARiderPawn::StoreSettings() const
{
	if (FRideFilm::IsOn())
	{
		return;
	}
	// Written beside the game, as this happens in the middle of a ride and a disk can take its time. One after the other.
	SettingsWriter().Launch(UE_SOURCE_LOCATION, [Text = FString(UTF8_TO_TCHAR(Ui.save().c_str())), File = SettingsFile()]
	{
		if (!FFileHelper::SaveStringToFile(Text, *File))
		{
			UE_LOG(LogTemp, Error, TEXT("Could not write %s"), *File);
		}
	});
}

void ARiderPawn::TendLight()
{
	int32 Wanted = Ui.settings.light;
	FParse::Value(FCommandLine::Get(), TEXT("lightlevel="), Wanted); // 1 to 3, to look at one
	const double Took = LightPick->measured();
	LightPick->choose(Wanted);
	if (LightPick->take())
	{
		UE_LOG(LogTemp, Display, TEXT("The light is now %d, %s. Before that a picture took the graphics %.1f ms (0 if not measured)."), LightPick->level() + 1, UTF8_TO_TCHAR(board::lightLevels[LightPick->level()].name), Took);
	}
	Ui.autoLight = LightPick->automatic();
	Course->SetLightLevel(LightPick->level());
}

void ARiderPawn::MixFilm()
{
	const float Share = static_cast<float>(Ui.filmSound());
	Sound->Loudness = static_cast<float>(Ui.settings.volume);
	Film->SetVolume(Sound->GetVolume() * Share);
	Sound->Loudness *= 1.0f - Share;
	if (!Film->IsOut())
	{
		return;
	}
	if (Share <= 0.0f && Ui.film() <= 0.0)
	{
		Film->PutAway();
	}
}

void ARiderPawn::HoldStill(double DeltaSeconds)
{
	if (!Lift->on()) // else the player would be left hanging without a chair
	{
		Lift->clock += DeltaSeconds;
	}
	ShowLift(1.0);
	DualSense.Send({}, {}, 0.0, 0.0);
	Sound->Play(Sim.s, GetMusic(), true, Film->IsOut() || bFilmAhead, DeltaSeconds);
	if (Course && Course->GetRiders())
	{
		Sound->Speak(Course->GetRiders()->GetVoices(), true);
	}
}

board::WholeRide ARiderPawn::GetWholeRide()
{
	return {Sim.s, Course->GetSnow()->GetSnow(), Lessons, Animator, Timer.time};
}

void ARiderPawn::SaveSpot()
{
	if (Spots->save(GetWholeRide(), Hands))
	{
		const board::Vec3 Place = Spots->place();
		Course->ShowMarks(Lessons, &Place);
	}
}

void ARiderPawn::PracticeSpot(int32 Wanted)
{
	const board::Course& Hill = *Course->GetCourse();
	const auto Look = [&]
	{
		PreviousPosition = ToUnreal(Sim.s.pos);
		Up = ToUnreal(Sim.s.up);
		Watch.style = Ui.settings.camera;
		Watch.goofy = Ui.settings.goofy;
		const bool bGoes = board::length(Sim.s.vel) > 1.0;
		Watch.restart(Sim.s, Ui.placing() ? Sim.s.heading : board::onPlane(bGoes ? Sim.s.vel : board::Vec3{1, 0, 0}, Sim.s.up), Hill);
	};
	if (Wanted == ui::Commands::Pick)
	{
		Spots->hold(GetWholeRide());
		Animator.reset();
	}
	if (Wanted == ui::Commands::Pick || Wanted == ui::Commands::Place)
	{
		if (Ui.practice().stand(Sim, Hill))
		{
			Look();
		}
		return;
	}
	Spots->release(GetWholeRide()); // first, so that the last ride is pressed into the snow as it was
	Course->GetSnow()->Restored();
	Look();
	if (Wanted == ui::Commands::Drop)
	{
		bPartWay = true;
		StartFrom(Ui.practice().start(Hill));
		Spots->plant(GetWholeRide());
		const board::Vec3 Place = Spots->place();
		Course->ShowMarks(Lessons, &Place);
	}
	else
	{
		Pose(StepSeconds, 1.0); // the pause menu has the ride behind it again
	}
}

void ARiderPawn::PutBack()
{
	const board::Course& Hill = *Course->GetCourse();
	const bool bGone = Missions->gone.on(); // a fall that would have ended a mission, the first time
	const board::LessonStart To = bGone ? Missions->gone.back(Hill) : Lost.back(Hill);
	if (bGone)
	{
		Missions->putBack();
		Lost.clear();
	}
	const board::Ground Ground = Hill.sample(To.x, To.y);
	Sim.reset(Ground.point, board::onPlane(To.heading, Ground.normal), To.speed);
	PreviousPosition = ToUnreal(Sim.s.pos);
	Up = ToUnreal(Ground.normal);
	Together->Session.placed();
	Watch.restart(Sim.s, Sim.s.heading, Hill);
	LeanAim.reset(Sim.s.heading);
	Helper.reset();
	LeanKeys = FeetKeys = TwistKeys = ForeKeys = PressKeys = FKeyAxis();
	Course->GetSnow()->Restart(Sim.s);
	Course->GetLife()->Restored();
	Course->GetRiders()->Moved(Sim.s, true);
	Animator.reset();
	Coach.reset();
	Feel.reset();
	Motors.reset();
	Hands = board::Input();
	FallTime = 0.0;
}

void ARiderPawn::ReturnToSpot()
{
	if (Missions->chosen() || !Spots->goBack(GetWholeRide()))
	{
		ResetRide();
		return;
	}
	if (Ui.practicing())
	{
		Course->RearmBlasts(false); // the same hill for every try
	}
	Lift->cancel();
	Lost.clear();
	Together->Session.placed();
	const board::Ground Ground = Course->GetCourse()->beneath(Sim.s.pos);
	const board::Vec3 Along = board::onPlane(Sim.s.vel, Ground.normal);
	PreviousPosition = ToUnreal(Sim.s.pos);
	Watch.style = Ui.settings.camera;
	Watch.goofy = Ui.settings.goofy;
	Watch.restart(Sim.s, board::length(Along) > 1.0 ? Along : board::onPlane({1, 0, 0}, Ground.normal), *Course->GetCourse());
	LeanAim.reset(board::length(Along) > 1.0 ? Along : board::onPlane({1, 0, 0}, Ground.normal));
	Helper.reset();
	Up = ToUnreal(Sim.s.up);
	LeanKeys = FeetKeys = TwistKeys = ForeKeys = PressKeys = FKeyAxis();
	Course->GetSnow()->Restored();
	Course->GetLife()->Restored();
	Course->GetRiders()->Restored(Sim.s, Timer.time);
	Coach.reset();
	Feel.reset();
	Motors.reset();
	Sound->Reset();
	Accumulator = FallTime = 0.0;
	Timer.returned(*Course->GetCourse(), Sim.s, Timer.time);
	Photos->again();
	KeepNewRide(Lessons.current() >= 0 || IsTogether());
}

void ARiderPawn::ReadInput(double DeltaSeconds)
{
	const APlayerController* Player = Cast<APlayerController>(GetController());
	if (!Player || !Player->PlayerInput)
	{
		return;
	}
	const auto Keys = [&](FKeyAxis& Axis, const FKey& Negative, const FKey& Positive, double Release, dualsense::Button PadNegative = dualsense::Button(0), dualsense::Button PadPositive = dualsense::Button(0))
	{
		if (Player->WasInputKeyJustPressed(Negative) || DualSense.WasJustPressed(PadNegative))
		{
			Axis.Press(-1);
		}
		if (Player->WasInputKeyJustPressed(Positive) || DualSense.WasJustPressed(PadPositive))
		{
			Axis.Press(1);
		}
		const uint32 Held = DualSense.Get().buttons;
		Axis.Update(Player->IsInputKeyDown(Negative) || (Held & PadNegative) != 0, Player->IsInputKeyDown(Positive) || (Held & PadPositive) != 0, DeltaSeconds, Release, Ui.trials().on[board::Trials::Weight] ? 1.0 : 0.8);
	};
	const auto Chosen = [&](ui::Action Action) { return FKey(FName(UTF8_TO_TCHAR(Ui.settings.keys[static_cast<int32>(Action)].c_str()))); };
	Keys(LeanKeys, Chosen(ui::Action::LeanLeft), Chosen(ui::Action::LeanRight), KeyRelease);
	// Triggers that only click work as the keys do: a tap gives a little, holding gives more, and tapping on keeps it there.
	Keys(FeetKeys, Chosen(ui::Action::FootLeft), Chosen(ui::Action::FootRight), KeyRelease, dualsense::ZL, dualsense::ZR);
	Keys(TwistKeys, Chosen(ui::Action::TwistLeft), Chosen(ui::Action::TwistRight), TwistRelease);
	Keys(ForeKeys, Chosen(ui::Action::LeanBack), Chosen(ui::Action::LeanForward), KeyRelease);
	Keys(PressKeys, Chosen(ui::Action::BackFoot), Chosen(ui::Action::FrontFoot), TwistRelease);

	// Raw values, because the engine's default dead zone would swallow small movements.
	const auto Read = [&](const FKey& Key, double Pad)
	{
		const double Other = ReadOtherPad(Key);
		return FMath::Abs(Pad) > FMath::Abs(Other) ? Pad : Other; // whichever controller is in use
	};
	const auto Stick = [&](const FKey& Key, double Pad, double Otherwise, double DeadZone = 0.08)
	{
		const double Raw = Read(Key, Pad);
		return FMath::Abs(Raw) > DeadZone ? FMath::Sign(Raw) * (FMath::Abs(Raw) - DeadZone) / (1.0 - DeadZone) : Otherwise;
	};
	const auto Trigger = [&](const FKey& Key, double Pad, double Otherwise)
	{
		return FMath::Clamp(FMath::Max3<double>(Otherwise, Pad, ReadOtherPad(Key)), 0.0, 1.0);
	};
	FKey LeanStick = EKeys::Gamepad_LeftX, TwistStick = EKeys::Gamepad_RightX, ForeStick = EKeys::Gamepad_LeftY, PressStick = EKeys::Gamepad_RightY;
	double LeanPad = DualSense.Get().leftX, TwistPad = DualSense.Get().rightX, ForePad = -DualSense.Get().leftY, PressPad = -DualSense.Get().rightY; // down is positive there
	if (Ui.settings.swapSticks)
	{
		Swap(LeanStick, TwistStick);
		Swap(LeanPad, TwistPad);
		Swap(ForeStick, PressStick);
		Swap(ForePad, PressPad);
	}
	RideInput.Lean = Stick(LeanStick, LeanPad, LeanKeys.Value);
	const board::StickLean::Feet Pushed = board::StickLean::feet(Read(TwistStick, TwistPad), Read(PressStick, PressPad));
	RideInput.Twist = Pushed.twist != 0.0 ? Pushed.twist : TwistKeys.Value;
	RideInput.Feet = Pushed.press != 0.0 ? Pushed.press : PressKeys.Value;
	RideInput.Fore = Stick(ForeStick, ForePad, ForeKeys.Value);
	RideInput.Left = Trigger(EKeys::Gamepad_LeftTriggerAxis, DualSense.Get().l2, -FeetKeys.Value);
	RideInput.Right = Trigger(EKeys::Gamepad_RightTriggerAxis, DualSense.Get().r2, FeetKeys.Value);
	RideInput.bJump = Ui.jumping();
	const double Reins = Ui.reins(); // none while a scene hands over to the ride
	for (double* Value : {&RideInput.Lean, &RideInput.Twist, &RideInput.Feet, &RideInput.Fore, &RideInput.Left, &RideInput.Right})
	{
		*Value *= Reins;
	}
	const auto Hand = [&](ui::Action Key, uint32 Button, const FKey& Shoulder)
	{
		return Reins > 0.5 && (Player->IsInputKeyDown(Chosen(Key)) || (DualSense.Get().buttons & Button) != 0 || (!GetHalf() && Player->IsInputKeyDown(Shoulder)));
	};
	RideInput.bHandLeft = Hand(ui::Action::HandLeft, dualsense::L1, EKeys::Gamepad_LeftShoulder);
	RideInput.bHandRight = Hand(ui::Action::HandRight, dualsense::R1, EKeys::Gamepad_RightShoulder);
}

void ARiderPawn::CoverStart(double DeltaSeconds)
{
	if (!Cover)
	{
		return;
	}
	if (CoverLeft <= 0.0)
	{
		GAreScreenMessagesEnabled = true;
		if (UGameViewportClient* Viewport = GetWorld()->GetGameViewport())
		{
			Viewport->RemoveViewportWidgetContent(Cover.ToSharedRef());
		}
		Cover.Reset();
		return;
	}
	const board::Together& Session = Together->Session;
	const bool bOnTheWay = Together->JoinsAtOnce() || Session.stage() == board::Together::Joining || (Session.stage() == board::Together::Joined && Session.course() == 0);
	CoveredFor += DeltaSeconds;
	if (Course && (!bOnTheWay || CoveredFor > 12.0)) // nobody may be there to join
	{
		const bool bWasWhole = CoverLeft > 0.7;
		CoverLeft = FMath::Max(0.0, CoverLeft - DeltaSeconds);
		if (bWasWhole && CoverLeft <= 0.7 && Session.stage() == board::Together::Alone)
		{
			ResetRide(); // no host turned up, and the rider went off unseen
		}
	}
	GAreScreenMessagesEnabled = false; // Unreal writes about its unfinished light across the picture
	Cover->SetRenderOpacity(static_cast<float>(FMath::Min(1.0, CoverLeft / 0.7)));
}

void ARiderPawn::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	CoverStart(FMath::Min(DeltaSeconds, 0.05f));
	if (!Course)
	{
		TActorIterator<ATestCourse> Found(GetWorld());
		if (!Found || !Found->GetSnow())
		{
			return;
		}
		Course = *Found;
		if (FRideFilm::IsOn())
		{
			if (!StartFilm())
			{
				Shoot.Reset();
				FPlatformMisc::RequestExitWithStatus(false, 1);
			}
			return;
		}
		// Behind the film and the title stands the shortest hill. The one to be ridden is built once it is picked, behind its painting.
		const auto Asks = [](const TCHAR* Word) { return FCString::Stristr(FCommandLine::Get(), Word) != nullptr; };
		const bool bPicked = Asks(TEXT("-course=")) || Asks(TEXT("-lesson=")) || Asks(TEXT("-mission=")) || Asks(TEXT("-level=")) || Asks(TEXT("-levelkey=")) || FParse::Param(FCommandLine::Get(), TEXT("ride"));
		int32 First = bPicked ? Ui.course() : static_cast<int32>(board::CourseId::BunnyHill) + 1;
		FParse::Value(FCommandLine::Get(), TEXT("course="), First);
		FString Level; // -level=sawmill is Levels/sawmill.json
		std::string Key;
		if (FParse::Value(FCommandLine::Get(), TEXT("levelkey="), Level)) // from the first half of a split screen
		{
			Key = TCHAR_TO_UTF8(*Level);
		}
		else if (FParse::Value(FCommandLine::Get(), TEXT("level="), Level))
		{
			Key = board::LevelFile::keyOf(TCHAR_TO_UTF8(*FPaths::GetBaseFilename(Level)));
		}
		if (!Key.empty())
		{
			for (const std::shared_ptr<board::OwnLevel>& Own : board::ownLevels())
			{
				if (Own->key == Key)
				{
					First = static_cast<int32>(Own->level.id) + 1;
				}
			}
			for (const auto& [Id, File] : board::runFiles()) // one of the game's own
			{
				if (File.newest->key == Key)
				{
					First = Id + 1;
				}
			}
		}
		const bool bShared = Together->HostsAtOnce() || Together->JoinsAtOnce(); // the others don't have the files
		ChooseCourse(board::standing(static_cast<board::CourseId>(First - 1)) && !(bShared && board::isOwn(static_cast<board::CourseId>(First - 1))) ? First : 1);
		int32 Lesson = 0; // counted from 1 here, like the courses
		const bool bLesson = FParse::Value(FCommandLine::Get(), TEXT("lesson="), Lesson);
		if (bLesson)
		{
			ChooseLesson(Lesson - 1);
		}
		int32 Mission = 0; // from 1 as well
		if (FParse::Value(FCommandLine::Get(), TEXT("mission="), Mission))
		{
			Mission = FMath::Clamp(Mission, 1, board::Missions::count()) - 1;
			ChooseMission(Mission);
			Ui.startMission(Mission);
			FString Part; // -scene=after goes straight to that one of its scenes
			if (FParse::Value(FCommandLine::Get(), TEXT("scene="), Part))
			{
				for (int32 When = 0; When <= board::Scene::Amid; ++When)
				{
					if (Part == UTF8_TO_TCHAR(board::Scene::nameOf(static_cast<board::Scene::When>(When))))
					{
						Missions->stand(static_cast<board::Scene::When>(When));
						if (Missions->moves())
						{
							ResetRide();
						}
						Ui.startScene(static_cast<board::Scene::When>(When));
					}
				}
			}
		}
		else if (bLesson || FParse::Param(FCommandLine::Get(), TEXT("ride")) || Asks(TEXT("-course=")) || Asks(TEXT("-level=")))
		{
			Ui.startRide(CourseNumber, Lessons.current()); // past the title
			if (GetHalf() == 2)
			{
				Ui.startSecond();
			}
		}
		else
		{
			// Only for someone starting the game to play it.
			if (GetWorld()->WorldType == EWorldType::Game && !FApp::IsUnattended() && !FParse::Param(FCommandLine::Get(), TEXT("nofilm")))
			{
				bFilmAhead = LaunchPicture::HasFilm();
				if (bFilmAhead || Film->Start())
				{
					Ui.startFilm();
				}
			}
		}
		if (Together->HostsAtOnce())
		{
			ui::Commands Open;
			Open.friends = ui::Commands::Host;
			DoWithFriends(Open);
		}
	}
	if (FRideFilm::IsOn())
	{
		if (!Shoot || IsReplay())
		{
			TickFilm();
			return;
		}
		if (!Shoot->Next())
		{
			if (Kept)
			{
				Shoot->SavePlayed(*Kept);
			}
			Shoot.Reset();
			FPlatformMisc::RequestExit(false);
			return;
		}
		DeltaSeconds = static_cast<float>(Shoot->GetStep());
		if (DeltaSeconds <= 0.0f)
		{
			return; // everything waits, as before the first picture
		}
		for (const double At : Shoot->Script.falls)
		{
			if (Shoot->Passed(At) && Sim.s.fall == board::Fall::None && !Sim.s.airborne)
			{
				Sim.s.fall = board::Fall::CaughtEdge;
			}
		}
	}
	DeltaSeconds = FMath::Min(DeltaSeconds, 0.05f); // after a long frame everything falls behind together, the clock and the keys included
	DualSense.Read(DeltaSeconds);
	MeetFriends();
	TendLevels(DeltaSeconds);
	{
		TRACE_CPUPROFILER_EVENT_SCOPE(HeelsideMenus);
		RunMenus(DeltaSeconds);
	}
	TendTalk(DeltaSeconds);
	TendClips(DeltaSeconds);
	Sound->Share(Together->Split.GetEars(), GetHalf());
	if (UGameViewportClient* Viewport = GetWorld()->GetGameViewport(); Viewport && GetHalf() == 2)
	{
		Viewport->bDisableWorldRendering = Together->Split.IsHidden(); // the other half needs the graphics card
	}
	Sound->bToldBeside = Ui.hushed() && Ui.aloud();
	if (const double Pitch = Ui.blip(); Pitch > 0.0)
	{
		Sound->PlayLetter(Pitch);
	}
	Sound->Tell(Ui.voiceSerial(), Ui.voiceClip(), Ui.paused() && !Ui.telling());
	if (Shoot)
	{
		Shoot->NotePlay(Kept ? Kept->seconds() : 0.0, Ui.voiceSerial(), UTF8_TO_TCHAR(Ui.voiceClip().c_str()));
	}
	if (Ui.aloud() && Course && Course->GetRiders())
	{
		Course->GetRiders()->GiveWay();
	}
	if (bFilmAhead && !Ui.filming()) // skipped here
	{
		bFilmAhead = false;
		LaunchPicture::SkipFilm();
	}
	MixFilm();
	double Aspect = 0.0;
	// The first pictures come out before the sky has given its light, and the film needs a moment for its first one.
	if (++FramesDrawn == 300 || (FramesDrawn > 5 && FramesDrawn < 300 && (!Film->IsOut() || Film->GetPicture(Aspect))))
	{
		LaunchPicture::PutAway();
		FramesDrawn = 300;
	}
	if (Ui.paused())
	{
		TendLight();
		HoldStill(DeltaSeconds);
		if (Ui.placing())
		{
			Pose(DeltaSeconds, 1.0); // where the start of a practice would be
		}
		if (Ui.telling()) // the ride stands still, but everybody breathes and looks about, and the camera has its own way
		{
			Pose(DeltaSeconds, 1.0);
			Together->Session.stand(Sim.s, Ui.settings.goofy, FPlatformTime::Seconds());
		}
		WatchFriends(DeltaSeconds);
		return;
	}
	if (FRideMeasure::IsOn())
	{
		if (!Measure)
		{
			Measure = MakeUnique<FRideMeasure>(*Course);
			Figure->ComponentTags.Add(TEXT("rider"));
		}
		if (board::LessonStart From; Measure->Wants(From))
		{
			StartFrom(From);
		}
		if (Measure->Next(Sim.s))
		{
			if (Measure->IsOver())
			{
				FPlatformMisc::RequestExit(false);
			}
			return;
		}
	}
	LightPick->feed(FPlatformTime::ToMilliseconds(RHIGetGPUFrameCycles(0)), DeltaSeconds);
	ReadInput(DeltaSeconds);

	const double Now = FPlatformTime::Seconds();
	board::Together& Session = Together->Session;
	Accumulator += DeltaSeconds * Ui.pace(); // slower for a moment as a scene hands over
	AgreeOnLift(Now - Accumulator);
	while (Accumulator >= StepSeconds)
	{
		TRACE_CPUPROFILER_EVENT_SCOPE(HeelsideStep);
		Accumulator -= StepSeconds;
		PreviousPosition = ToUnreal(Sim.s.pos);
		const board::Course& Hill = *Course->GetCourse();
		Ui.trials().apply(Sim, LeanAim, Course->GetSnow()->GetSnow(), Animator, Ui.board());
		Spots->pushes = Ui.trials().on[board::Trials::Push];
		if (StepLift(Now - Accumulator))
		{
			if (Missions->chosen() && Course->GetRiders()->GetPeople())
			{
				Missions->update(Sim.s, *Course->GetRiders()->GetPeople(), Hill, StepSeconds);
			}
			NoteStep(Hands);
			continue;
		}
		Course->StepBlasts(Sim.s, Course->GetSnow()->GetSnow(), StepSeconds);
		Missions->school.goofy = Ui.settings.goofy;
		Missions->school.device = Lessons.device;
		Missions->school.stick = &LeanAim;
		Missions->school.level = Ui.control();
		Missions->school.speaking = Ui.talking();
		Missions->act = Ui.act();
		for (int32 Kind = board::Gone::Pit; Kind <= board::Gone::Sky; ++Kind)
		{
			Missions->taught[Kind] = Ui.taught(Kind);
		}
		// A player in the middle of a lesson has slower time than everybody else.
		const double Slow = Missions->slow(), OwnSeconds = Slow * StepSeconds;
		const board::Ground Ground = Course->GetSnow()->GetSnow().under(Hill.beneath(Sim.s), Sim.s, Sim.tune, OwnSeconds); // with the tracks in it
		// The stick's up and down has a wide dead zone, the keys none.
		LeanAim.onScreen = Ui.settings.screenLean;
		LeanAim.swapped = Ui.settings.swapSticks;
		const board::Input Given = RideInput.ForRide();
		Helper.level = Ui.control();
		Helper.holds = Ui.trials().on[board::Trials::Holds];
		Helper.whips = Ui.trials().on[board::Trials::Whips];
		Sim.tune.assist = board::Helper::assistOf(Helper.level);
		const bool bFree = Lessons.current() < 0 && !Missions->chosen();
		const bool bOut = bFree && !Ui.practicing() && Out->on(Hill, Sim.s, Timer.finish);
		Hands = Measure ? Measure->Ride(Sim.s, StepSeconds) : bOut ? Out->ride(Hill, Sim.s, StepSeconds) : Missions->plays() ? Missions->play(Sim.s, Hill, StepSeconds)
			: Stand ? Stand->ride(Sim.s, Ground, Sim.tune, StepSeconds, Missions.Get())
			: Helper.help(Given, LeanAim.aim(Given, Sim.s, Ui.onPad() ? 0.185 : 0.0, StepSeconds), Sim.s, Ground, Sim.tune, StepSeconds);
		const board::Input Input = Spots->ease(Hands, StepSeconds);
		Missions->prepare(Sim.tune, Sim.s);
		{
			const FTimedWork Timed(EWork::Ride);
			Sim.step(Input, Ground, Hill, OwnSeconds);
		}
		if (bOut && !Measure)
		{
			Out->slow(Sim.s, StepSeconds);
		}
		if (bFree)
		{
			Photos->sun = board::photoSun(Course->GetScenery()->GetDaylight());
			if (const board::Life* Animals = Course->GetLife()->GetLife())
			{
				Animals->wild(Photos->wild);
			}
			Photos->others.clear();
			for (const board::Other& Each : board::nearby(Course->GetRiders()->GetPeople(), &Together->Session.company))
			{
				Photos->others.push_back(Each.pos);
			}
		}
		if (const board::Photo* Shot = bFree ? Photos->step(Hill, Sim.s, Sim.tune, StepSeconds) : nullptr)
		{
			PhotoDue = *Shot;
			Course->GetRiders()->Took(*Shot);
		}
		if (!Session.sharesSnow()) // else it goes to everybody
		{
			Course->NoteRide(Sim.s);
		}
		board::State Told = Sim.s;
		Told.vel = Told.vel * Slow; // how fast the others see them go
		Session.ride(Told, Input, Ui.settings.goofy, Now - Accumulator);
		Course->GetSnow()->GetSnow().still.of[board::Stillness::Place] = Missions->hush();
		board::State Pressing = Sim.s;
		Pressing.airborne = Pressing.airborne || Missions->afoot(); // no board to press a hollow
		Course->GetSnow()->Step(Pressing, Sim.tune, Ground, Hill, OwnSeconds);
		if (Course->GetRiders()->Step(Sim.s, Sim.tune, Ground, Course->GetSnow()->GetSnow(), StepSeconds) && Slow > 0.9 && Sim.s.fall == board::Fall::None && !Sim.s.walks())
		{
			Sim.s.fall = board::Fall::Collided; // into somebody, who falls too
			Sim.s.vel = Sim.s.vel * 0.5;
		}
		Course->GetRiders()->StepGhost(Sim.s, Input, Ui.settings.goofy, Ui.settings.ghost, StepSeconds);
		if (Session.together())
		{
			Course->GetRiders()->StepFriends(Session.company, Course->GetSnow()->GetSnow(), Now - Accumulator, StepSeconds);
		}
		Sound->Step(Sim.s, Ground.surface, Course->GetSnow()->GetSnow().jolt, StepSeconds);
		Lessons.update(Sim.s, StepSeconds);
		if (Missions->chosen() && Course->GetRiders()->GetPeople())
		{
			Missions->update(Sim.s, *Course->GetRiders()->GetPeople(), Hill, StepSeconds);
			Course->GetScenery()->AskHours(Missions->hours());
		}
		else
		{
			Missions->watch(Sim.s, Hill, StepSeconds, Ui.practicing()); // on a run whose gaps end it
		}
		Coach.record(Sim.s, Input, StepSeconds);
		NoteStep(Input);
		if (!Missions->chosen()) // these start over instead
		{
			Spots->update(GetWholeRide(), Input, Ground, Hill, StepSeconds);
		}
		if (Missions->gone.on() ? Missions->gone.due() : Lost.step(Sim.s, Hill, StepSeconds))
		{
			PutBack();
		}
	}
	if (board::riddenLevel(static_cast<board::CourseId>(CourseNumber - 1)))
	{
		LastStretch.note(Sim.s, *Course->GetCourse(), DeltaSeconds);
	}
	if (Lift->on())
	{
		Pose(DeltaSeconds, Accumulator / StepSeconds); // no clock and no finish up here
		return;
	}
	Timer.step(*Course->GetCourse(), Sim.s, DeltaSeconds, !Missions->chosen()); // getting up costs time
	if (Sim.s.fall != board::Fall::None)
	{
		Coach.goofy = Ui.settings.goofy;
		Coach.level = Helper.level;
		Coach.device = Lessons.device;
		Coach.stick = &LeanAim;
		Coach.think(*Course->GetCourse(), Sim.tune, 2); // a little each frame
	}
	else
	{
		if (Course->GetCourse()->mountain)
		{
			FoundTrail = AMountainStream::LookForTrail(Sim.s);
		}
	}
	Pose(DeltaSeconds, Accumulator / StepSeconds);
}

void ARiderPawn::AgreeOnLift(double Now)
{
	if (!IsTogether())
	{
		WorldClock = 0.0;
		return;
	}
	if (WorldClock == 0.0)
	{
		// Taken once, because it moves in coarse steps. Time of the week is enough, and keeps the numbers small.
		WorldClock = FMath::Fmod(FDateTime::UtcNow().GetTicks() / static_cast<double>(ETimespan::TicksPerSecond), 604800.0) - FPlatformTime::Seconds();
	}
	const double Behind = Now + WorldClock - Lift->clock;
	// Nobody sees chairs jump from under them: a rider who looked at a menu catches up on the way.
	Lift->clock += Lift->on() ? FMath::Clamp(Behind, -0.2 * StepSeconds, 0.4 * StepSeconds) : Behind;
}

bool ARiderPawn::StepLift(double Now)
{
	const bool bWas = Lift->on();
	board::Company& Company = Together->Session.company;
	Lift->friends.clear();
	if (IsTogether())
	{
		Company.seats(Lift->friends);
	}
	const board::Course& Hill = *Course->GetCourse();
	if (Lessons.current() >= 0 || (Missions->chosen() && !Lift->on())) // the campaign begins in a chair
	{
		Lift->clock += StepSeconds;
		return false;
	}
	const bool bTaken = Lift->step(Sim.s, RideInput.ForRide(), Ui.settings.goofy, Sim.tune, Hill, StepSeconds);
	Company.liftClock = Lift->clock;
	if (!bTaken)
	{
		return false;
	}
	if (!bWas)
	{
		Timer.finish = FallTime = 0.0;
		Course->GetRiders()->EndRide();
		Coach.reset();
	}
	Hands = Lift->hands();
	if (Lift->jumped()) // to the top, behind bare paper
	{
		PreviousPosition = ToUnreal(Sim.s.pos);
		Course->GetSnow()->Restart(Sim.s);
		Course->GetLife()->Restored();
		Course->GetRiders()->Moved(Sim.s);
		Watch.restart(Sim.s, Sim.s.vel, Hill);
		Together->Session.placed();
	}
	if (Lift->arrived())
	{
		Timer.reset();
		bPartWay = true; // not from the start line, so no best time
		LeanAim.reset(Sim.s.vel);
		Helper.reset();
		LeanKeys = FeetKeys = TwistKeys = ForeKeys = PressKeys = FKeyAxis();
		Hands = board::Input();
	}
	board::Snow& Snow = Course->GetSnow()->GetSnow();
	const board::Ground Ground = Snow.under(Hill.beneath(Sim.s), Sim.s, Sim.tune, StepSeconds);
	Together->Session.ride(Sim.s, Hands, Ui.settings.goofy, Now);
	Course->GetSnow()->Step(Sim.s, Sim.tune, Ground, Hill, StepSeconds);
	const double LeanRate = Sim.s.leanRate;
	Course->GetRiders()->Step(Sim.s, Sim.tune, Ground, Snow, StepSeconds); // nobody bumps into the player here
	Sim.s.leanRate = LeanRate;
	if (IsTogether())
	{
		Course->GetRiders()->StepFriends(Company, Snow, Now, StepSeconds);
	}
	Sound->Step(Sim.s, Ground.surface, Snow.jolt, StepSeconds);
	return true;
}

void ARiderPawn::ShowLift(double Blend)
{
	Course->GetScenery()->SetLift(Lift->clock - StepSeconds * (1.0 - Blend), Lift->on());
	TArray<int32> Taken;
	for (int32 Index = 0; Index < Lift->alsoCount(); ++Index)
	{
		Taken.Add(Lift->alsoChair(*Course->GetCourse(), Index));
	}
	Course->GetLife()->SetEmptyChair(Lift->companionChair(), MoveTemp(Taken));
}

void ARiderPawn::Pose(double DeltaSeconds, double Blend)
{
	TRACE_CPUPROFILER_EVENT_SCOPE(HeelsidePose);
	const board::State& State = Sim.s;
	const FVector Position = FMath::Lerp(PreviousPosition, ToUnreal(State.pos), Blend) * ToCentimetres;
	Up = FMath::Lerp(Up, ToUnreal(State.up), 1.0 - FMath::Exp(-DeltaSeconds / 0.05)).GetSafeNormal();
	SetActorLocationAndRotation(Position, FRotationMatrix::MakeFromXZ(ToUnreal(State.heading), Up).ToQuat());

	const board::Vec3 Folded = Missions->foldedAt(State); // held where somebody fell off it
	const bool bFalls = Missions->gone.kind == board::Gone::Sky;
	Course->GetScenery()->Bend(Course->GetCourse()->fold, bFalls ? Folded.x : Position.X / ToCentimetres, bFalls ? Folded.y : Position.Y / ToCentimetres);
	Course->KeepInSight(State.fall == board::Fall::None && board::length(State.vel) > 4.0);

	// Everything from edge angle to fall is in the pose. The snow only decides how deep it all sits.
	Figure->SetRelativeLocation(FVector(0.0, 0.0, -Course->GetSnow()->GetSink() * ToCentimetres));
	Course->GetScenery()->ShadeRider(Figure, FVector(Sim.s.pos.x, Sim.s.pos.y, Sim.s.pos.z), GetScarf(), Sim.s.board);
	TOptional<FTimedWork> Timed(InPlace, EWork::Pose);
	Animator.goofy = Ui.settings.goofy;
	const bool bOnes = IsReplay() ? !Shoot->Script.twos : Ui.ones(Missions->view()); // a film says so itself
	Animator.posesPerSecond = bOnes ? 0.0 : 12.0;
	if (Course->GetRiders()->GetPeople())
	{
		Course->GetRiders()->GetPeople()->ones = bOnes;
	}
	Animator.sunk = Course->GetSnow()->GetSink();
	const board::Life* Life = Course->GetLife()->GetLife();
	Animator.wind = Life ? Life->wind() : board::Vec3{};
	Sound->Blow(FMath::Min(1.0, board::length(Animator.wind) / 9.0), Life ? Life->rattled : 0.0);
	if (DeltaSeconds > 0.0) // it stands still in a film that holds a moment
	{
		Animator.afoot = Missions->afoot();
		Animator.manner = Missions->manner();
		Animator.offer = Missions->offer();
		Animator.glances = Missions->glances(Animator.glance);
		if (board::Riders* People = Course->GetRiders()->GetPeople())
		{
			Missions->hold(IsReplay() ? nullptr : Ui.stage(), *People, Animator, State, bOnes); // in a scene they hold their poses
		}
		Animator.update(State, Hands, Sim.tune, DeltaSeconds * Missions->body(), false, Course->GetCourse());
	}
	Sound->Touch(rider::touching(Animator, State, *Course->GetCourse()));
	for (int32 Index = 0; Index < Rest.Num(); ++Index) // parents come before their children
	{
		const rider::BonePose& Bone = Animator.pose[Index];
		const FQuat Turn = FQuat(Bone.turn.x, Bone.turn.y, Bone.turn.z, Bone.turn.w).GetNormalized(); // Unreal closes the game over one that is not
		// A longer or wider board is the same model, stretched. Its bones stand along the axes at rest, whichever way each of them points.
		const board::Vec3 Size = Animator.stretch(Index);
		const FVector Stretch = Rest[Index].UnrotateVector(FVector(Size.x, Size.y, Size.z)).GetAbs();
		Figure->SetBoneTransformByName(rider::bones[Index].name, FTransform(Turn * Rest[Index], ToUnreal(Bone.pos) * ToCentimetres, Size.x == 1.0 && Size.y == 1.0 ? FVector::OneVector : Stretch), EBoneSpaces::ComponentSpace);
	}

	Timed.Reset();
	if (State.fall != board::Fall::None)
	{
		FallTime += DeltaSeconds;
	}
	ShowLift(Blend);
	Course->GetRiders()->PoseBeside(*Lift, Sim.tune, DeltaSeconds);
	if (!Shoot && !Ui.telling() && !Ui.placing())
	{
		SendFeel(DeltaSeconds);
	}
	// The other half of the screen plays its own rider's board already.
	const bool bPair = GetHalf() && Together->Session.people().size() <= 2;
	Sound->Hear(Course->GetRiders()->GetNearby(bPair ? nullptr : GetCompany()));
	Sound->HearEngines(board::engines(Course->GetRiders()->GetGroomer(), State.pos));
	Sound->Play(State, GetMusic(), Ui.paused(), Film->IsOut() || bFilmAhead || Shoot != nullptr, DeltaSeconds);
	Sound->Speak(Course->GetRiders()->GetVoices(), Ui.paused());
	MoveCamera(Position, DeltaSeconds);
	Course->Follow(Camera->GetComponentLocation());
	Course->OpenGates(Sim.s);
	if (!Shoot) // the glow over places to find is for whoever plays
	{
		Course->GetScenery()->DrawEye(*Course->GetCourse(), State, DeltaSeconds);
	}
	if (DeltaSeconds > 0.0)
	{
		Course->GetSnow()->Tumble(Animator, State, *Course->GetCourse(), DeltaSeconds);
		Course->GetSnow()->Cake(Figure, Caked, Animator, State, *Course->GetCourse(), DeltaSeconds);
	}
	if (const board::Riders* People = Course->GetRiders()->GetPeople())
	{
		const board::Course& Hill = *Course->GetCourse();
		Course->GetScenery()->ShowCabin(Hill, board::carried(Hill.gem, Animator, State, Course->GetSnow()->GetSink()), board::turnedBy(Hill.gem, State), board::shadowsBy(Hill.gem, State.pos, *People));
	}
	const board::Vec3 Lay = State.pos;
	Animator.holdBack(Sim.s, DeltaSeconds); // moves the rider for the next pose, so it comes last
	if (board::length(State.pos - Lay) > 0.0) // moved to where they get up, which is not a way to be drawn along
	{
		PreviousPosition = ToUnreal(State.pos);
	}
	Course->GetLife()->SetBank(Missions->gone.at, Missions->gone.falls(), Missions->gone.kind == board::Gone::Sky ? Missions->gone.age : 0.0);
	Course->GetLife()->Update(Animator, State, Course->GetSnow()->GetSnow(), DeltaSeconds, Sound->GetVolume());
	Course->GetRiders()->Draw(Course->GetSnow()->GetSnow(), GetCompany(), Camera->GetComponentLocation(), Camera->GetForwardVector(), DeltaSeconds, IsReplay() ? OthersLate / StepSeconds : Blend);
	Course->GetSnow()->SetGroomer(Course->GetRiders()->GetGroomer(), Camera->GetComponentLocation());
	static const std::vector<board::Grain> Still;
	const std::vector<board::Grain>& Haze = Life ? Life->gusts.haze : Still;
	if (PhotoDue)
	{
		// People and flying snow are drawn for one pair of eyes, so first for the photographer's and then again for the player's.
		const board::Photo Photo = *PhotoDue;
		const FVector Eye = ToUnreal(Photo.eye) * ToCentimetres, Way = (ToUnreal(Photo.target) * ToCentimetres - Eye).GetSafeNormal();
		const double Late = IsReplay() ? OthersLate / StepSeconds : Blend;
		if (board::Riders* People = Course->GetRiders()->GetPeople())
		{
			People->lens = Photo.closeness();
		}
		Course->GetRiders()->Draw(Course->GetSnow()->GetSnow(), GetCompany(), Eye, Way, 0.0, Late);
		Course->GetSnow()->Draw(State, *Course->GetCourse(), Eye, Haze);
		PhotoCamera->Take(Photo, Photo.slot, Camera->PostProcessSettings);
		PhotoDue.reset();
		if (board::Riders* People = Course->GetRiders()->GetPeople())
		{
			People->lens = 1.0;
		}
		Course->GetRiders()->Draw(Course->GetSnow()->GetSnow(), GetCompany(), Camera->GetComponentLocation(), Camera->GetForwardVector(), 0.0, Late);
	}
	else if (!bPhotoTried && Timer.finish <= 0.0 && !Course->GetCourse()->photographers().empty())
	{
		bPhotoTried = true; // at the top of the run, where a stop isn't felt
		PhotoCamera->Take(Photos->frame(*Course->GetCourse(), Course->GetCourse()->photographers().front(), Sim.s, board::Photo::Passing), 0, Camera->PostProcessSettings);
		PhotoCamera->Clear();
	}
	else if (Timer.finish > 0.0)
	{
		PhotoCamera->Develop(); // the player has nothing to do now, and won't feel it
	}
	Course->GetSnow()->Draw(State, *Course->GetCourse(), Camera->GetComponentLocation(), Haze);
}

/** All of it is worked out in BoardSim/core/RideCamera.h, which the browser page shares. */
void ARiderPawn::MoveCamera(const FVector& Position, double DeltaSeconds)
{
	const FTimedWork Timed(EWork::Camera);
	const FVector Body = GetActorQuat().RotateVector(ToUnreal(Animator.pose[rider::Pelvis].pos));
	const FVector At = Position / ToCentimetres;
	Watch.style = Ui.settings.camera;
	Watch.goofy = Ui.settings.goofy;
	Watch.steadyFov = 50.5; // 80 degrees across a 16:9 screen, as the first camera had here
	if (Missions->gone.on())
	{
		Missions->gone.film(Watch, {At.X + Body.X, At.Y + Body.Y, At.Z + Body.Z}, *Course->GetCourse(), DeltaSeconds);
	}
	else if (Lost.on())
	{
		Watch.letGo({At.X, At.Y, At.Z}, DeltaSeconds);
	}
	else
	{
		Watch.update(Sim.s, {At.X, At.Y, At.Z}, {Body.X, Body.Y, Body.Z}, *Course->GetCourse(), DeltaSeconds);
	}
	Lift->look(Watch, {At.X, At.Y, At.Z}, *Course->GetCourse(), DeltaSeconds);

	if (IsReplay())
	{
		const board::FilmScript::View View = Shoot->GetView();
		if (!View.game)
		{
			Watch.eye = View.eye;
			Watch.target = View.target;
			Watch.overhead = View.overhead;
			Watch.fov = View.fov;
			Watch.roll = View.roll;
			Watch.unthin();
		}
	}
	board::ScenePlayer::View Seen{Watch.eye, Watch.target, Watch.overhead, Watch.fov, Watch.roll};
	if (!IsReplay())
	{
		const board::Vec3 Drawn{At.X, At.Y, At.Z};
		Seen = Ui.through(Seen, GetRideView(), &Drawn); // a scene has its own
	}
	const board::Vec3 Shake = Course->GetBlasts().shake();
	const FVector Eye = ToUnreal(Seen.eye + Shake) * ToCentimetres;
	FRotator Facing = FRotationMatrix::MakeFromXZ(ToUnreal(Seen.target + Shake * 1.6) * ToCentimetres - Eye, ToUnreal(Seen.overhead)).Rotator();
	Facing.Roll += Seen.roll;
	Camera->SetWorldLocationAndRotation(Eye, Facing);
	// RideCamera gives the lens from top to bottom, and Unreal wants it from side to side.
	int32 Width = 16, Height = 9;
	if (const APlayerController* Player = Cast<APlayerController>(GetController()))
	{
		Player->GetViewportSize(Width, Height);
	}
	const double Aspect = Width > 0 && Height > 0 ? static_cast<double>(Width) / Height : 16.0 / 9.0;
	Course->GetScenery()->ThinTrees(*Course->GetCourse(), Watch.thinned, !Ui.telling());
	Camera->SetFieldOfView(static_cast<float>(FMath::RadiansToDegrees(2.0 * FMath::Atan(FMath::Tan(FMath::DegreesToRadians(board::RideCamera::lens(Seen.fov, Aspect)) / 2.0) * Aspect))));
}

void ARiderPawn::KeepNewRide(bool bAlone)
{
	if ((FRideFilm::IsOn() && !FRideFilm::IsPlay()) || FRideMeasure::IsOn())
	{
		return;
	}
	if (Shoot && Kept)
	{
		Shoot->SavePlayed(*Kept);
	}
	FRideFilm::Keep(MoveTemp(Kept), false);
	Kept = MakeUnique<board::RideLog>();
	board::RideLog::Start From;
	From.course = CourseNumber - 1;
	From.steepness = Steepness;
	From.goofy = Ui.settings.goofy ? 1.0 : 0.0;
	From.scarf = Together->Session.color();
	From.hours = Course->GetScenery()->GetHours();
	From.liftClock = Lift->clock;
	From.alone = bAlone ? 1.0 : 0.0;
	Kept->begin(From);
}

void ARiderPawn::NoteStep(const board::Input& Input)
{
	if (Kept)
	{
		Kept->note(Sim.s, Input, Course->GetCourse()->height(Sim.s.pos.x, Sim.s.pos.y));
	}
}

bool ARiderPawn::StartFilm()
{
	Shoot = MakeUnique<FRideFilm>();
	if (!Shoot->Open())
	{
		return false;
	}
	if (Shoot->Script.play.on)
	{
		return StartPlay();
	}
	const board::RideLog::Start& From = Shoot->Log.start;
	const int32 Id = static_cast<int32>(From.course);
	if (!board::standing(static_cast<board::CourseId>(Id)))
	{
		UE_LOG(LogTemp, Error, TEXT("Film: this game has no level %d"), Id);
		return false;
	}
	UE_LOG(LogTemp, Display, TEXT("Film: level %s"), UTF8_TO_TCHAR(board::levelOf(static_cast<board::CourseId>(Id)).key));
	// The player's settings, but not in the file.
	Ui.settings.goofy = From.goofy != 0.0;
	Ui.settings.onTwos = Shoot->Script.twos;
	Course->SetLightLevel(Shoot->Script.light);
	Raise(static_cast<board::CourseId>(Id), From.steepness);
	Course->SetLightLevel(Shoot->Script.light); // Raise looks after the light too
	if (Shoot->Script.hours >= 0.0)
	{
		Course->GetScenery()->HoldHours(Shoot->Script.hours);
	}
	else if (From.hours >= 0.0)
	{
		Course->GetScenery()->AskHours(From.hours);
	}
	if (!Shoot->Plan(Course->GetCourse()))
	{
		return false;
	}
	const board::Vec3 Down = board::onPlane({1, 0, 0}, Course->GetCourse()->beneath(Shoot->Log.at(0.0).s.pos).normal);
	const board::RideLog::Now First = Shoot->Script.rideAt(0.0);
	Sim.s = First.s;
	Hands = First.in;
	PreviousPosition = ToUnreal(Sim.s.pos);
	Up = ToUnreal(Sim.s.up);
	Lift->clock = From.liftClock;
	Course->RearmBlasts(false);
	Watch.style = Ui.settings.camera;
	Watch.goofy = Ui.settings.goofy;
	Watch.restart(Sim.s, board::length(Sim.s.vel) > 1.0 ? Sim.s.vel : Down, *Course->GetCourse());
	Course->GetSnow()->Restart(Sim.s);
	Course->GetSnow()->GetSnow().tune.filmed = true;
	Course->GetLife()->Restart(Sim.s);
	if (!Shoot->Script.gusts)
	{
		Course->GetLife()->Calm();
	}
	Course->GetRiders()->Restart(Sim.s, From.alone != 0.0 || !Shoot->Script.others, false);
	Animator.guest = true; // a body that falls keeps close to where it fell on the day
	Animator.reset();
	if (!Shoot->Others.empty())
	{
		Crew = MakeUnique<board::FilmFriends>();
		Crew->company.alike = Shoot->Others.size() == 1;
		CrewView.stage = ui::FriendsView::Hosting;
		CrewView.ready = true;
		CrewView.color = GetScarf();
		for (size_t Index = 0; Index < Shoot->Others.size(); ++Index)
		{
			const board::FilmScript::Friend& Each = Shoot->Script.friends[Index];
			Crew->add(MoveTemp(Shoot->Others[Index]), Each.scarf, Each.late);
			ui::FriendsView::Person Person{static_cast<uint64_t>(Index), Each.name};
			Person.color = Each.scarf;
			CrewView.here.push_back(Person);
		}
	}
	Ui.startRide(CourseNumber);
	Ui.settings.view = FMath::Max(0, Shoot->Script.hud);
	return true;
}

/** Everything is as for somebody who starts the game for the first time, but for what the script says. */
bool ARiderPawn::StartPlay()
{
	const board::FilmScript::Play& Play = Shoot->Script.play;
	int32 Mission = -1, Number = static_cast<int32>(board::CourseId::BunnyHill) + 1;
	for (int32 Index = 0; Index < board::Missions::count(); ++Index)
	{
		Mission = Play.mission == board::missions()[static_cast<size_t>(Index)].key ? Index : Mission;
	}
	bool bCourse = Play.course.empty();
	for (const board::Level& Each : board::levels)
	{
		if (Play.course == Each.key)
		{
			Number = static_cast<int32>(Each.id) + 1;
			bCourse = true;
		}
	}
	if (!bCourse || (Mission < 0 && !Play.mission.empty()) || !Shoot->Plan(nullptr))
	{
		UE_LOG(LogTemp, Error, TEXT("Film: this game can't play %s%s"), UTF8_TO_TCHAR(Play.mission.c_str()), UTF8_TO_TCHAR(Play.course.c_str()));
		return false;
	}
	UE_LOG(LogTemp, Display, TEXT("Film: level played"));
	Ui.settings.level = Play.level;
	Ui.settings.view = Play.view;
	Ui.settings.goofy = Play.goofy;
	Ui.settings.light = Shoot->Script.light + 1;
	if (Shoot->Script.hours >= 0.0)
	{
		Course->GetScenery()->HoldHours(Shoot->Script.hours);
	}
	ChooseCourse(Number);
	if (Mission >= 0)
	{
		ChooseMission(Mission);
		Ui.startMission(Mission);
	}
	else if (!Play.course.empty())
	{
		Ui.startRide(Number);
	}
	if (!Shoot->Script.gusts)
	{
		Course->GetLife()->Calm();
	}
	return true;
}

board::Company* ARiderPawn::GetCompany()
{
	return Crew ? &Crew->company : IsTogether() ? &Together->Session.company : nullptr;
}

int32 ARiderPawn::GetScarf() const
{
	return IsReplay() && Shoot->Script.scarf >= 0 ? Shoot->Script.scarf : Together->Session.color();
}

/** One picture. The rider is wherever the ride was then, and the world round them goes on as it does in a ride. */
void ARiderPawn::TickFilm()
{
	if (!Shoot)
	{
		return; // about to close
	}
	if (!Shoot->Next())
	{
		Shoot.Reset();
		FPlatformMisc::RequestExit(false);
		return;
	}
	const double Seconds = Shoot->GetStep();
	const board::Course& Hill = *Course->GetCourse();
	board::Snow& Snow = Course->GetSnow()->GetSnow();
	// Never longer than a step of the ride, and shorter in slow motion, so that flying snow moves in every picture.
	const int32 Steps = FMath::CeilToInt32(Seconds / StepSeconds - 1e-6);
	for (int32 Index = 1; Index <= Steps; ++Index)
	{
		const double Length = Seconds / Steps;
		const board::Vec3 Was = Sim.s.pos;
		const board::RideLog::Now Now = Shoot->Script.rideAt(Shoot->GetTime() - Length * (Steps - Index));
		const bool bAsked = Now.s.helped && !Sim.s.helped;
		Sim.s = Now.s;
		Hands = Now.in;
		if (bAsked && Course->GetRiders()->GetPeople())
		{
			Course->GetRiders()->GetPeople()->help(Sim.s, Animator); // whoever is near in the film
		}
		Lift->clock += Length;
		if (board::length(Sim.s.pos - Was) > 5.0) // the lift was skipped, or the like
		{
			Course->GetSnow()->Restart(Sim.s);
			Course->GetLife()->Restored();
			Course->GetRiders()->Moved(Sim.s);
			Watch.restart(Sim.s, Sim.s.vel, Hill);
		}
		Course->StepBlasts(Sim.s, Snow, Length);
		const board::Ground Ground = Snow.under(Hill.beneath(Sim.s), Sim.s, Sim.tune, Length);
		Course->GetSnow()->Step(Sim.s, Sim.tune, Ground, Hill, Length);
		// The others think at the pace of whole steps.
		for (OthersLate += Length; OthersLate >= StepSeconds; OthersLate -= StepSeconds)
		{
			board::State Player = Sim.s;
			Course->GetRiders()->Step(Player, Sim.tune, Ground, Snow, StepSeconds);
		}
		if (Crew)
		{
			const double Then = Shoot->GetTime() - Length * (Steps - Index);
			Crew->step(Then, Hill);
			Course->GetRiders()->StepFriends(Crew->company, Snow, Then, Length);
		}
	}
	PreviousPosition = ToUnreal(Sim.s.pos);
	if (Shoot->Script.hud >= 0)
	{
		Timer.time = Shoot->GetTime();
		ui::MenuInput Nothing;
		Nothing.hasPad = true;
		Ui.update(Nothing, GetRideView(), Seconds);
	}
	Pose(Seconds, 1.0);
	const board::RideLog::Now Now = Shoot->Script.rideAt(Shoot->GetTime());
	Sim.s = Now.s; // Pose moves somebody who gets up, and that is in the ride already
	PreviousPosition = ToUnreal(Sim.s.pos);
}

/** What the ground does to the board, on whichever controller is in hand. */
void ARiderPawn::SendFeel(double DeltaSeconds)
{
	const board::State& State = Sim.s;
	const bool bUp = State.fall == board::Fall::None, bHard = bUp && State.catching;
	Feel.pastLean = Ui.trials().on[board::Trials::Triggers];
	Feel.update(State, Hands, Course->GetCourse()->beneath(State).surface, Sim.tune, DeltaSeconds);
	Motors.update(State, Course->GetSnow()->GetSnow().jolt, Sound->GetShaking(), Course->GetBlasts().thump, DeltaSeconds);
	const double Rumble = Motors.light * Ui.settings.rumble;
	board::TriggerForce Left = Feel.left, Right = Feel.right;
	if (!Helper.edges()) // nothing to press, so nothing to feel
	{
		Left = Right = board::TriggerForce();
	}
	Left.strength *= Ui.settings.triggers;
	Right.strength *= Ui.settings.triggers;
	DualSense.Send(Left, Right, Motors.heavy * Ui.settings.rumble, Rumble);

	APlayerController* Player = GetHalf() ? nullptr : Cast<APlayerController>(GetController()); // Unreal would shake somebody else's
	RumbleWait -= DeltaSeconds;
	const float FallRumble = static_cast<float>(Ui.settings.rumble);
	if (Player && !bUp && !bFellBefore && FallRumble > 0.0f)
	{
		Player->PlayDynamicForceFeedback(FallRumble, 0.35f, true, true, true, true, EDynamicForceFeedbackAction::Start);
	}
	bFellBefore = !bUp;
	if (Player && RumbleWait <= 0.0 && Rumble > 0.0)
	{
		RumbleWait = 0.1;
		Player->PlayDynamicForceFeedback(static_cast<float>(Rumble), 0.12f, bHard, true, bHard, true, EDynamicForceFeedbackAction::Start);
	}
}
