#pragma once

#include "BoardSim.h"
#include "CoreMinimal.h"
#include "DualSensePad.h"
#include "GameFramework/Pawn.h"
#include "GameUi.h"
#include "KeyAxis.h"
#include "RiderPose.h"
#include "RiderPawn.generated.h"

class ATestCourse;
class UCameraComponent;
class UPoseableMeshComponent;
class URideSoundPlayer;

/** What the player is asking for, after keyboard and gamepad are combined. */
struct FRideInput
{
	double Lean = 0.0;	// -1..1, left/right in the direction of travel
	double Left = 0.0;	// 0..1, foot weight on the board's left side
	double Right = 0.0; // 0..1, foot weight on the board's right side
	double Twist = 0.0; // -1..1, turning the board under the rider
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
	/** Triangles for the menus and gauges, in a picture 720 high. Empty until there is a course. */
	const std::vector<ui::Vertex>& DrawUi(double Aspect);

	UPROPERTY(EditAnywhere, Category = "Ride") double StartSpeed = 2.0;

private:
	void ChooseCourse(int32 Number);
	void ResetRide();
	/** Hands the menus this frame's input and does what they ask for. */
	void RunMenus(double DeltaSeconds);
	ui::MenuInput ReadMenuInput();
	ui::RideView GetRideView() const;
	void ShowCursor(bool bShow);
	void StoreSettings() const;
	/** Nothing moves, sounds or pushes back behind a menu. */
	void HoldStill();
	void ReadInput(double DeltaSeconds);
	void Pose(double DeltaSeconds, double Blend);
	void MoveCamera(const FVector& Position, double DeltaSeconds);
	void SendFeel(double DeltaSeconds);

	board::BoardSim Sim;
	rider::Animator Animator;
	board::TriggerFeel Feel;
	FDualSensePad DualSense;
	ui::GameUi Ui; // also holds the player's settings
	TArray<FQuat> Rest; // how each bone is turned in the model
	FRideInput RideInput;
	FKeyAxis LeanKeys, FeetKeys, TwistKeys;
	FVector PreviousPosition = FVector::ZeroVector; // metres
	FVector CameraFrom = FVector::ZeroVector;
	FVector LookDirection = FVector::ForwardVector;
	FVector Up = FVector::UpVector;
	double Accumulator = 0.0;
	double FallTime = 0.0;
	double RideTime = 0.0;
	double FinishTime = 0.0; // 0 until the finish
	double RumbleWait = 0.0;
	bool bCursor = false;
	bool bOtherPad = false; // an Xbox-style controller has been used

	UPROPERTY() TObjectPtr<ATestCourse> Course;
	UPROPERTY() TObjectPtr<UPoseableMeshComponent> Figure; // rider and board
	UPROPERTY() TObjectPtr<UCameraComponent> Camera;
	UPROPERTY() TObjectPtr<URideSoundPlayer> Sound;
};
