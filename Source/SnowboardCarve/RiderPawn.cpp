#include "RiderPawn.h"

#include "AnimationRuntime.h"
#include "Camera/CameraComponent.h"
#include "Components/PoseableMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerInput.h"
#include "InputCoreTypes.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "RideLook.h"
#include "RideSound.h"
#include "SceneryActor.h"
#include "SnowCover.h"
#include "TestCourse.h"

namespace
{
	constexpr double StepSeconds = 1.0 / 120.0;
	constexpr double ToCentimetres = 100.0;
	// Twist lets go quickly, so the board stays where it was turned.
	constexpr double KeyRelease = 1.2, TwistRelease = 10.0;

	FVector ToUnreal(const board::Vec3& V) { return FVector(V.x, V.y, V.z); }
}

ARiderPawn::ARiderPawn()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	Figure = CreateDefaultSubobject<UPoseableMeshComponent>(TEXT("Figure"));
	Figure->SetupAttachment(RootComponent);
	Figure->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Figure->SetBoundsScale(3.0f); // a fall carries the rider well outside the standing pose

	Sound = CreateDefaultSubobject<URideSoundPlayer>(TEXT("Sound"));

	Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
	Camera->SetupAttachment(RootComponent);
	Camera->SetFieldOfView(80.0f);
	// The light is set for the ink pass, so exposure is fixed.
	Camera->PostProcessSettings.bOverride_AutoExposureMethod = true;
	Camera->PostProcessSettings.AutoExposureMethod = AEM_Manual;
	Camera->PostProcessSettings.bOverride_AutoExposureApplyPhysicalCameraExposure = true;
	Camera->PostProcessSettings.AutoExposureApplyPhysicalCameraExposure = false;
	Camera->PostProcessSettings.bOverride_AutoExposureBias = true;
	Camera->PostProcessSettings.AutoExposureBias = 0.0f;
}

void ARiderPawn::BeginPlay()
{
	Super::BeginPlay();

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
	DualSense.Close();
	Super::EndPlay(Reason);
}

void ARiderPawn::ChooseCourse(int32 Number)
{
	Lessons.leave();
	Raise(static_cast<board::CourseId>(Number - 1), 1.0);
	ResetRide();
}

void ARiderPawn::ChooseLesson(int32 Index)
{
	Lessons.choose(Index);
	ResetRide();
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
		CourseNumber = Number;
		Steepness = NewSteepness;
		Course->Build(Id, Steepness);
	}
}

void ARiderPawn::ResetRide()
{
	board::LessonStart From;
	From.x = 0.0;
	From.y = Course->GetCourse()->startY;
	From.speed = StartSpeed;
	if (Lessons.current() >= 0)
	{
		Lessons.goofy = bGoofy;
		Lessons.retry();
		From = Lessons.start();
		Raise(From.course, From.steepness);
	}
	Course->PressRide(); // before anything reads the ground
	Course->ShowMarks(Lessons);
	const board::Ground Start = Course->GetCourse()->sample(From.x, From.y);
	Sim.reset(Start.point, board::onPlane(From.heading, Start.normal), From.speed);
	PreviousPosition = CameraFrom = ToUnreal(Sim.s.pos);
	LookDirection = ToUnreal(board::onPlane({1, 0, 0}, Start.normal)).GetSafeNormal(); // downhill, also when starting sideways
	CameraTime = 0.0;
	Up = ToUnreal(Start.normal);
	LeanKeys = FeetKeys = TwistKeys = FKeyAxis();
	Course->GetSnow()->Restart(Sim.s);
	Animator.reset();
	Coach.reset();
	Feel.reset();
	Sound->Reset();
	Spots->clear();
	Accumulator = FallTime = RideTime = FinishTime = 0.0;
}

board::WholeRide ARiderPawn::GetWholeRide()
{
	return {Sim.s, Course->GetSnow()->GetSnow(), Lessons, Animator, RideTime};
}

void ARiderPawn::SaveSpot()
{
	if (Spots->save(GetWholeRide(), {RideInput.Lean, RideInput.Left, RideInput.Right, RideInput.Twist}))
	{
		const board::Vec3 Place = Spots->place();
		Course->ShowMarks(Lessons, &Place);
	}
}

void ARiderPawn::ReturnToSpot()
{
	if (!Spots->goBack(GetWholeRide()))
	{
		ResetRide();
		return;
	}
	const board::Ground Ground = Course->GetCourse()->sample(Sim.s.pos.x, Sim.s.pos.y);
	const FVector Along = ToUnreal(board::onPlane(Sim.s.vel, Ground.normal));
	PreviousPosition = CameraFrom = ToUnreal(Sim.s.pos);
	LookDirection = (Along.Size() > 1.0 ? Along : ToUnreal(board::onPlane({1, 0, 0}, Ground.normal))).GetSafeNormal();
	CameraTime = 0.0;
	Up = ToUnreal(Sim.s.up);
	LeanKeys = FeetKeys = TwistKeys = FKeyAxis();
	Course->GetSnow()->Restored();
	Coach.reset();
	Feel.reset();
	Sound->Reset();
	Accumulator = FallTime = 0.0;
	if (Sim.s.pos.x <= Course->GetCourse()->length)
	{
		FinishTime = 0.0;
	}
}

void ARiderPawn::ReadInput(double DeltaSeconds)
{
	DualSense.Read(DeltaSeconds);
	const APlayerController* Player = Cast<APlayerController>(GetController());
	if (!Player || !Player->PlayerInput)
	{
		return;
	}
	const FKey Numbers[] = {EKeys::One, EKeys::Two, EKeys::Three, EKeys::Four, EKeys::Five, EKeys::Six, EKeys::Seven, EKeys::Eight, EKeys::Nine, EKeys::Zero, EKeys::Hyphen, EKeys::Equals};
	for (int32 Index = 0; Index < FMath::Min<int32>(UE_ARRAY_COUNT(Numbers), board::levelCount); ++Index)
	{
		if (Player->WasInputKeyJustPressed(Numbers[Index]))
		{
			ChooseCourse(Index + 1);
		}
	}
	if (Player->WasInputKeyJustPressed(EKeys::R) || Player->WasInputKeyJustPressed(EKeys::Gamepad_DPad_Up) || DualSense.WasJustPressed(dualsense::Up))
	{
		ResetRide();
	}
	if (Player->WasInputKeyJustPressed(EKeys::SpaceBar) || Player->WasInputKeyJustPressed(EKeys::Gamepad_FaceButton_Bottom) || DualSense.WasJustPressed(dualsense::Cross))
	{
		ReturnToSpot();
	}
	if (Player->WasInputKeyJustPressed(EKeys::F) || Player->WasInputKeyJustPressed(EKeys::Gamepad_FaceButton_Left) || DualSense.WasJustPressed(dualsense::Square))
	{
		SaveSpot();
	}
	if (Player->WasInputKeyJustPressed(EKeys::G) || Player->WasInputKeyJustPressed(EKeys::Gamepad_FaceButton_Top) || DualSense.WasJustPressed(dualsense::Triangle))
	{
		bGoofy = !bGoofy;
		if (Lessons.current() >= 0)
		{
			ResetRide(); // the lesson's edges change sides
		}
	}
	if (Player->WasInputKeyJustPressed(EKeys::T))
	{
		bOnTwos = !bOnTwos;
	}
	if (Player->WasInputKeyJustPressed(EKeys::M))
	{
		Sound->bMuted = !Sound->bMuted;
	}
	if (Player->WasInputKeyJustPressed(EKeys::H))
	{
		bShowBalancedLean = !bShowBalancedLean;
	}

	const auto Keys = [&](FKeyAxis& Axis, const FKey& Negative, const FKey& Positive, double Release)
	{
		if (Player->WasInputKeyJustPressed(Negative))
		{
			Axis.Press(-1);
		}
		if (Player->WasInputKeyJustPressed(Positive))
		{
			Axis.Press(1);
		}
		Axis.Update(Player->IsInputKeyDown(Negative), Player->IsInputKeyDown(Positive), DeltaSeconds, Release);
	};
	Keys(LeanKeys, EKeys::A, EKeys::D, KeyRelease);
	Keys(FeetKeys, EKeys::J, EKeys::L, KeyRelease);
	Keys(TwistKeys, EKeys::Q, EKeys::E, TwistRelease);

	// Raw values, because the engine's default dead zone would swallow small movements.
	const auto Stick = [&](const FKey& Key, double Pad, double Otherwise)
	{
		constexpr double DeadZone = 0.08;
		const double Other = Player->PlayerInput->GetRawKeyValue(Key);
		const double Raw = FMath::Abs(Pad) > FMath::Abs(Other) ? Pad : Other; // whichever controller is in use
		return FMath::Abs(Raw) > DeadZone ? FMath::Sign(Raw) * (FMath::Abs(Raw) - DeadZone) / (1.0 - DeadZone) : Otherwise;
	};
	const auto Trigger = [&](const FKey& Key, double Pad, double Otherwise)
	{
		return FMath::Clamp(FMath::Max3<double>(Otherwise, Pad, Player->PlayerInput->GetRawKeyValue(Key)), 0.0, 1.0);
	};
	RideInput.Lean = Stick(EKeys::Gamepad_LeftX, DualSense.Get().leftX, LeanKeys.Value);
	RideInput.Twist = Stick(EKeys::Gamepad_RightX, DualSense.Get().rightX, TwistKeys.Value);
	RideInput.Left = Trigger(EKeys::Gamepad_LeftTriggerAxis, DualSense.Get().l2, -FeetKeys.Value);
	RideInput.Right = Trigger(EKeys::Gamepad_RightTriggerAxis, DualSense.Get().r2, FeetKeys.Value);

	// Lessons name the controls of whatever was used last.
	const auto Used = [&](const FKey& Key, double Pad) { return FMath::Abs(DualSense.IsConnected() ? Pad : Player->PlayerInput->GetRawKeyValue(Key)) > 0.2; };
	const dualsense::Pad& Pad = DualSense.Get();
	if (Used(EKeys::Gamepad_LeftX, Pad.leftX) || Used(EKeys::Gamepad_RightX, Pad.rightX) || Used(EKeys::Gamepad_LeftTriggerAxis, Pad.l2) || Used(EKeys::Gamepad_RightTriggerAxis, Pad.r2))
	{
		Lessons.device = DualSense.IsConnected() ? board::Device::PlayStation : board::Device::Xbox;
	}
	else if (LeanKeys.Value != 0.0 || FeetKeys.Value != 0.0 || TwistKeys.Value != 0.0)
	{
		Lessons.device = board::Device::Keyboard;
	}
}

void ARiderPawn::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!Course)
	{
		TActorIterator<ATestCourse> Found(GetWorld());
		if (!Found || !Found->GetSnow())
		{
			return;
		}
		Course = *Found;
		int32 First = 1;
		FParse::Value(FCommandLine::Get(), TEXT("course="), First);
		ChooseCourse(FMath::Clamp(First, 1, board::levelCount));
		int32 Lesson = 0; // counted from 1 here, like the courses
		if (FParse::Value(FCommandLine::Get(), TEXT("lesson="), Lesson))
		{
			ChooseLesson(Lesson - 1);
		}
	}
	DeltaSeconds = FMath::Min(DeltaSeconds, 0.05f); // after a long frame everything falls behind together, the clock and the keys included
	ReadInput(DeltaSeconds);

	Accumulator += DeltaSeconds;
	while (Accumulator >= StepSeconds)
	{
		Accumulator -= StepSeconds;
		PreviousPosition = ToUnreal(Sim.s.pos);
		const board::Course& Hill = *Course->GetCourse();
		const board::Ground Ground = Hill.sample(Sim.s.pos.x, Sim.s.pos.y);
		const board::Input Input = Spots->ease({RideInput.Lean, RideInput.Left, RideInput.Right, RideInput.Twist}, StepSeconds);
		Sim.step(Input, Ground, StepSeconds);
		Course->NoteRide(Sim.s);
		Course->GetSnow()->Step(Sim.s, Sim.tune, Ground, Hill, StepSeconds);
		Sound->Step(Sim.s, Ground.surface, StepSeconds);
		Lessons.update(Sim.s, StepSeconds);
		Coach.record(Sim.s, Input, StepSeconds);
		Spots->update(GetWholeRide(), Input, Ground, Hill, StepSeconds);
	}
	if (Sim.s.fall != board::Fall::None)
	{
		Coach.goofy = bGoofy;
		Coach.device = Lessons.device;
		Coach.think(*Course->GetCourse(), Sim.tune, 2); // a little each frame
	}
	else
	{
		RideTime += DeltaSeconds;
		if (FinishTime == 0.0 && Sim.s.pos.x > Course->GetCourse()->length)
		{
			FinishTime = RideTime;
		}
	}
	Pose(DeltaSeconds, Accumulator / StepSeconds);
}

void ARiderPawn::Pose(double DeltaSeconds, double Blend)
{
	const board::State& State = Sim.s;
	const FVector Position = FMath::Lerp(PreviousPosition, ToUnreal(State.pos), Blend) * ToCentimetres;
	Up = FMath::Lerp(Up, ToUnreal(State.up), 1.0 - FMath::Exp(-DeltaSeconds / 0.05)).GetSafeNormal();
	SetActorLocationAndRotation(Position, FRotationMatrix::MakeFromXZ(ToUnreal(State.heading), Up).ToQuat());

	// Everything from edge angle to fall is in the pose. The snow only decides how deep it all sits.
	Figure->SetRelativeLocation(FVector(0.0, 0.0, -Course->GetSnow()->GetSink() * ToCentimetres));
	Course->GetScenery()->ShadeRider(Figure, FVector(Sim.s.pos.x, Sim.s.pos.y, Sim.s.pos.z));
	Animator.goofy = bGoofy;
	Animator.posesPerSecond = bOnTwos ? 12.0 : 0.0;
	Animator.update(State, {RideInput.Lean, RideInput.Left, RideInput.Right, RideInput.Twist}, Sim.tune, DeltaSeconds, false, Course->GetCourse());
	for (int32 Index = 0; Index < Rest.Num(); ++Index) // parents come before their children
	{
		const rider::BonePose& Bone = Animator.pose[Index];
		const FQuat Turn(Bone.turn.x, Bone.turn.y, Bone.turn.z, Bone.turn.w);
		Figure->SetBoneTransformByName(rider::bones[Index].name, FTransform(Turn * Rest[Index], ToUnreal(Bone.pos) * ToCentimetres), EBoneSpaces::ComponentSpace);
	}

	if (State.fall != board::Fall::None)
	{
		FallTime += DeltaSeconds;
	}
	SendFeel(DeltaSeconds);
	Sound->Play();
	MoveCamera(Position, DeltaSeconds);
	Course->Follow(Camera->GetComponentLocation());
	Course->GetSnow()->Tumble(Animator, State, *Course->GetCourse(), DeltaSeconds);
	Course->GetSnow()->Draw(State, *Course->GetCourse(), Camera->GetComponentLocation());
}

/** Follows where the rider is going, not where the board points, so a stop keeps the hill in view. */
void ARiderPawn::MoveCamera(const FVector& Position, double DeltaSeconds)
{
	const FVector Moved = ToUnreal(Sim.s.pos) - CameraFrom;
	CameraFrom = ToUnreal(Sim.s.pos);
	CameraTime += DeltaSeconds; // a fast screen draws frames in which the ride has not moved
	if (Sim.s.fall == board::Fall::None && board::length(Sim.s.vel) > 1.0 && !Moved.IsNearlyZero(1e-4))
	{
		LookDirection = FMath::Lerp(LookDirection, Moved.GetSafeNormal(), 1.0 - FMath::Exp(-CameraTime / 0.45)).GetSafeNormal();
		CameraTime = 0.0;
	}
	CameraTime = FMath::Min(CameraTime, 0.05);
	FVector Eye = Position - LookDirection * 460.0 + FVector::UpVector * 220.0;
	Eye.Z = FMath::Max(Eye.Z, (Course->GetCourse()->hill(Eye.X / ToCentimetres, Eye.Y / ToCentimetres) + 0.9) * ToCentimetres); // stay out of the banks
	if (Sim.s.fall == board::Fall::CaughtEdge)
	{
		Eye.Z += 22.0 * FMath::Exp(-FallTime * 7.0) * FMath::Sin(FallTime * 60.0);
	}
	const FVector Target = Position + LookDirection * 100.0 + FVector::UpVector * 10.0;
	Camera->SetWorldLocationAndRotation(Eye, FRotationMatrix::MakeFromXZ(Target - Eye, FVector::UpVector).ToQuat());
}

/** What the ground does to the board, on whichever controller is in hand. */
void ARiderPawn::SendFeel(double DeltaSeconds)
{
	const board::State& State = Sim.s;
	const bool bUp = State.fall == board::Fall::None, bHard = bUp && State.catching;
	const double Strength = bHard ? 1.0 : bUp && State.strain > 0.6 ? FMath::Min(1.0, State.strain - 0.4) : 0.0;
	Feel.update(State, DeltaSeconds);
	DualSense.Send(Feel.left, Feel.right, bHard ? 1.0 : 0.0, Strength);

	APlayerController* Player = Cast<APlayerController>(GetController());
	RumbleWait -= DeltaSeconds;
	if (Player && !bUp && !bFellBefore)
	{
		Player->PlayDynamicForceFeedback(1.0f, 0.35f, true, true, true, true, EDynamicForceFeedbackAction::Start);
	}
	bFellBefore = !bUp;
	if (Player && RumbleWait <= 0.0 && Strength > 0.0)
	{
		RumbleWait = 0.1;
		Player->PlayDynamicForceFeedback(static_cast<float>(Strength), 0.12f, bHard, true, bHard, true, EDynamicForceFeedbackAction::Start);
	}
}
