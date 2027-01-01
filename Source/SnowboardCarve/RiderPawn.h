#pragma once

#include "BoardSim.h"
#include "Caked.h"
#include "Coach.h"
#include "CoreMinimal.h"
#include "DualSensePad.h"
#include "FilmFriends.h"
#include "Rumble.h"
#include "GameFramework/Pawn.h"
#include "GameUi.h"
#include "Helper.h"
#include "KeyAxis.h"
#include "Lessons.h"
#include "Missions.h"
#include "LiftRide.h"
#include "LevelFolder.h"
#include "Live.h"
#include "LiveEdit.h"
#include "Lost.h"
#include "LightLevel.h"
#include "RideCamera.h"
#include "RideClips.h"
#include "RideClock.h"
#include "GameUpdate.h"
#include "RideFilm.h"
#include "RideMeasure.h"
#include <optional>
#include "Photos.h"
#include "RiderPose.h"
#include "RideTogether.h"
#include "SavedSpot.h"
#include "StandIn.h"
#include "RiderPawn.generated.h"

class ATestCourse;
class SWidget;
class UCameraComponent;
class UOpeningFilm;
class UPoseableMeshComponent;
class URidePhotos;
class URideSoundPlayer;

/** What the player is asking for, after keyboard and gamepad are combined. */
struct FRideInput
{
	double Lean = 0.0;	// -1..1, the lean stick to the right
	double Left = 0.0;	// 0..1, foot weight on the board's left side
	double Right = 0.0; // 0..1, foot weight on the board's right side
	double Twist = 0.0; // -1..1, turning the board under the rider
	double Fore = 0.0;	// -1..1, and up
	double Feet = 0.0;	// -1..1, pressing the front foot and lifting the back one
	bool bJump = false; // getting ready for a jump, which comes when it is let go
	bool bHandLeft = false, bHandRight = false; // held out for the snow, or for the board in the air

	board::Input ForRide() const { return {Lean, Left, Right, Twist, Fore, bJump, Feet, bHandLeft, bHandRight}; }
};

/** Runs BoardSim at a fixed 120 Hz on the current course and poses the rider from the result. */
UCLASS()
class ARiderPawn : public APawn
{
	GENERATED_BODY()

public:
	ARiderPawn();
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	virtual void Tick(float DeltaSeconds) override;

	const board::State& GetState() const { return Sim.s; }
	const FRideInput& GetRideInput() const { return RideInput; }
	double GetMaxLean() const { return Sim.tune.maxLean; }
	int32 GetCourseNumber() const { return CourseNumber; }
	double GetRideTime() const { return Timer.time; }
	bool HasDualSense() const { return DualSense.IsPlayStation(); }
	double GetFinishTime() const { return Timer.finish; }
	const board::LessonView& GetLesson() const { return Lessons.view(); }
	/** After a fall: what would have saved it, once worked out. The line is empty when nothing would. */
	const board::Coach& GetCoach() const { return Coach; }

	/** Free riding on a course, counted from 1. Ends any lesson. */
	void ChooseCourse(int32 Number);
	void ReadScenes();
	/** Players' own levels: one that was saved again while its hill is ridden is built anew. Whoever rides alone keeps their place. */
	void TendLevels(double DeltaSeconds);
	/** The same hill from its new file, with the rider where they were. After a fall they are put a few seconds ahead of it. */
	void RebuildHere();
	/** With -live, while the game is paused: tells the other end where the rider is and that they are talking. */
	void TendTalk(double DeltaSeconds);
	/** One of board::missions(), by its place there. */
	void ChooseMission(int32 Index);
	void ShareMission();
	/** Counted from 0, like board::Lessons::Id. */
	void ChooseLesson(int32 Index);
	void NextLesson();
	/** From the top of the course, or the start of the lesson. Forgets every saved spot. */
	void ResetRide();
	/** Onto the run again after a fall over the edge. The clock runs on. */
	void PutBack();
	/** Just behind a friend, going their way. Does nothing if they are not to be seen. */
	void GoToFriend(int32 Who);
	/** Keeps this moment to go back to. Does nothing if the rider is off balance. */
	void SaveSpot();
	/** Back to the saved spot, or one the ride kept by itself. From the top if there is none. */
	void ReturnToSpot();
	/** Placing the start of a practice and riding from it: one of ui::Commands::Practice. See core/Practice.h. */
	void PracticeSpot(int32 Wanted);
	/** What to say about saved spots, and how strongly. */
	const board::SavedSpots& GetSpots() const { return *Spots; }
	const UOpeningFilm& GetFilm() const { return *Film; }
	const URidePhotos& GetPhotos() const { return *PhotoCamera; }
	/** How much of the opening film's picture still covers the hill, 0 to 1. */
	double GetFilmCover() const { return Ui.film(); }
	/** Triangles for the menus and gauges, in a picture 720 high. Empty until there is a course. */
	const std::vector<ui::Vertex>& DrawUi(double Aspect);
	const std::vector<ui::Hung>& GetHung() const { return Ui.hung(); }

	UPROPERTY(EditAnywhere, Category = "Ride") double StartSpeed = 2.0 * board::ridePace;

private:
	board::WholeRide GetWholeRide();
	void StartFrom(const board::LessonStart& From);
	/** Friends' news, and a new hill if the host has picked one. */
	void MeetFriends();
	void DoWithFriends(const ui::Commands& Wanted);
	/** Keeps the last seconds for a clip while there is something to see. */
	void TendClips(double DeltaSeconds);
	bool IsTogether() const;
	/** 0 with the whole screen, else which half of a split one this is. */
	int32 GetHalf() const { return Together ? Together->Split.GetHalf() : 0; }
	/** The hill is shared with the other half of the screen from here on. */
	void ShareHill();
	/** Hands this half the controller it is to have. */
	void TendControls();
	/** What an Xbox controller sends through Unreal. Nothing in a split screen, where DualSense has the one that is this half's. */
	double ReadOtherPad(const FKey& Key) const;
	double GetMusic() const { return GetHalf() == 2 ? 0.0 : Ui.settings.music; } // it plays in the other half
	/** Friends ride on while this player looks at a menu. */
	void WatchFriends(double DeltaSeconds);
	void Raise(board::CourseId Id, double Steepness);
	/** Hands the menus this frame's input and does what they ask for. */
	void RunMenus(double DeltaSeconds);
	ui::MenuInput ReadMenuInput();
	ui::RideView GetRideView() const;
	void ShowCursor(bool bShow);
	void StoreSettings() const;
	/** Moves to the light level that the player or the measured time asks for. A change stops the game for a moment, so never while riding. */
	void TendLight();
	/** Sets the film's sound against the mountain's, and puts it away once it has faded. */
	void MixFilm();
	/** Nothing moves or pushes back behind a menu, and only the wind and any music are heard. */
	void HoldStill(double DeltaSeconds);
	/** Paper over the picture until the game is lit and, for a guest, the host's hill is there. */
	void CoverStart(double DeltaSeconds);
	void ReadInput(double DeltaSeconds);
	/** The rest of a step while the lift has the rider. False when it hasn't. */
	bool StepLift(double Now);
	/** Hands the chairs' clock to whatever draws or hears them. Blend is as for Pose. */
	void ShowLift(double Blend);
	/** Everybody who rides together sees the same chairs. */
	void AgreeOnLift(double Now);
	void Pose(double DeltaSeconds, double Blend);
	/** From here on every step is kept, for filming. What was kept before is written away. */
	void KeepNewRide(bool bAlone);
	void NoteStep(const board::Input& Input);
	/** The ride that is to be filmed, in place of the player's. False if it can't be. */
	bool StartFilm();
	/** The same when the script plays the game. */
	bool StartPlay();
	/** A kept ride is being filmed, and nobody plays. */
	bool IsReplay() const { return Shoot && !Shoot->Script.play.on; }
	/** Whoever rides along, or null. */
	board::Company* GetCompany();
	int32 GetScarf() const;
	void TickFilm();
	void MoveCamera(const FVector& Position, double DeltaSeconds);
	void SendFeel(double DeltaSeconds);

	board::BoardSim Sim;
	rider::Animator Animator;
	rider::Caked Caked; // the snow stuck to the clothes
	board::TriggerFeel Feel;
	board::Rumble Motors;
	board::Lessons Lessons;
	TUniquePtr<board::Missions> Missions = MakeUnique<board::Missions>();
	board::Coach Coach;
	TUniquePtr<board::SavedSpots> Spots = MakeUnique<board::SavedSpots>(); // too big to be part of the pawn
	FDualSensePad DualSense;
	TUniquePtr<board::LightChooser> LightPick = MakeUnique<board::LightChooser>(); // too big as well
	ui::GameUi Ui; // also holds the player's settings
	TArray<FQuat> Rest; // how each bone is turned in the model
	FRideInput RideInput;
	board::StickLean LeanAim;	// turns the stick into a lean for the rider
	board::Helper Helper;		// does the part of the riding that the player has left to it
	board::Input Hands;			// what the rider was last asked for
	FKeyAxis LeanKeys, FeetKeys, TwistKeys, ForeKeys, PressKeys;
	FVector PreviousPosition = FVector::ZeroVector; // metres
	board::RideCamera Watch;
	board::Lost Lost; // over a cliff, and back on the run
	FVector Up = FVector::UpVector;
	double Accumulator = 0.0;
	TUniquePtr<board::RideLog> Kept; // this ride, step by step
	TUniquePtr<FRideFilm> Shoot;	 // only with -film=
	TUniquePtr<FRideClips> Clips;	 // not while filming
	TUniquePtr<board::FilmFriends> Crew; // who rides along in a filmed ride
	mutable ui::FriendsView CrewView;
	TUniquePtr<board::StandIn> Stand; // plays, when a film says so
	TUniquePtr<FRideMeasure> Measure; // only with -measure
	TUniquePtr<board::Photos> Photos = MakeUnique<board::Photos>(); // what the photographers beside the run have taken
	TUniquePtr<board::RunOut> Out = MakeUnique<board::RunOut>();	// rides once the finish is behind them
	std::optional<board::Photo> PhotoDue; // to be taken with the next picture of the ride
	bool bPhotoTried = false;		 // one that nobody sees, as the very first holds up the game while the ink for it is prepared
	double OthersLate = 0.0;		 // s of the filmed ride that the other people have not had yet
	double FallTime = 0.0;
	board::RideClock Timer;
	std::string FoundTrail; // what to say about the worn line last found
	double RumbleWait = 0.0;
	bool bFellBefore = false;
	TUniquePtr<FLevelFolder> OwnLevels = MakeUnique<FLevelFolder>();
	std::string LevelNote; // what became of a file that was just saved
	double LevelNoteLeft = 0.0;
	bool bLevelWaits = false; // its new file has been read, and the hill is built once the ride stands still
	board::LiveRide LastStretch; // of the ride, see core/Live.h
	TUniquePtr<FLiveEdit> Live; // only with -live
	bool bToldWhere = false;
	TUniquePtr<FRideTogether> Together;
	TUniquePtr<FGameUpdate> Newer;
	TUniquePtr<board::LiftRide> Lift = MakeUnique<board::LiftRide>();
	double WorldClock = 0.0;	// s from the clock that rides are timed by to the one that all computers share
	bool bAllReady = false;		// everybody has been asked, and now the hill changes
	uint32 HillTurn = 0;		// the last pick of the host that was followed
	bool bFilmAhead = false;	// the picture shown while loading is still playing the opening film over this window
	int32 FramesDrawn = 0;		// counts to 300 at most, until the picture shown while loading is told to go
	double CoverLeft = 0.0;		// s of blank paper left over a start that goes straight to friends
	double CoveredFor = 0.0;
	TSharedPtr<SWidget> Cover;
	double WatchTime = 0.0;		// left over from the last frame behind a menu
	bool bPartWay = false;		// this ride began beside a friend, so it sets no best time
	bool bToldFinished = false;	// the menus know which runs the best rides got to the end of
	double Steepness = 0.0; // of the course that stands
	int32 CourseNumber = 0; // one more than its CourseId, once one is chosen
	bool bCursor = false;
	bool bOtherPad = false; // an Xbox-style controller has been used

	UPROPERTY() TObjectPtr<ATestCourse> Course;
	UPROPERTY() TObjectPtr<UPoseableMeshComponent> Figure; // rider and board
	UPROPERTY() TObjectPtr<UCameraComponent> Camera;
	UPROPERTY() TObjectPtr<URideSoundPlayer> Sound;
	UPROPERTY() TObjectPtr<UOpeningFilm> Film;
	UPROPERTY() TObjectPtr<URidePhotos> PhotoCamera;
};
