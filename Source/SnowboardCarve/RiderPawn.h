#pragma once

#include "BoardSim.h"
#include "CoreMinimal.h"
#include "GameFramework/Pawn.h"
#include "KeyAxis.h"
#include "RideLook.h"
#include "RiderPawn.generated.h"

class ATestCourse;
class UCameraComponent;
class UInstancedStaticMeshComponent;
class UStaticMeshComponent;

/** What the player is asking for, after keyboard and gamepad are combined. */
struct FRideInput
{
	double Lean = 0.0;	// -1..1, left/right in the direction of travel
	double Left = 0.0;	// 0..1, foot weight on the board's left side
	double Right = 0.0; // 0..1, foot weight on the board's right side
	double Twist = 0.0; // -1..1, turning the board under the rider
};

/** Runs BoardSim at a fixed 120 Hz on the current course and shows the result with stand-in art. */
UCLASS()
class ARiderPawn : public APawn
{
	GENERATED_BODY()

public:
	ARiderPawn();
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	const board::State& GetState() const { return Sim.s; }
	const FRideInput& GetRideInput() const { return RideInput; }
	double GetMaxLean() const { return Sim.tune.maxLean; }
	int32 GetCourseNumber() const { return CourseNumber; }
	double GetRideTime() const { return RideTime; }
	double GetFinishTime() const { return FinishTime; }

	/** Toes on the left. Changes which way the rider faces, not the physics. */
	UPROPERTY(EditAnywhere, Category = "Ride") bool bGoofy = false;
	UPROPERTY(EditAnywhere, Category = "Ride") bool bShowBalancedLean = true;
	UPROPERTY(EditAnywhere, Category = "Ride") double StartSpeed = 2.0;

private:
	void ChooseCourse(int32 Number);
	void ResetRide();
	void ReadInput(double DeltaSeconds);
	void Pose(double DeltaSeconds, double Blend);
	void PoseFall(double Side);
	void LeaveTrack(const FVector& Position);
	void MoveSpray(const FVector& Position, double DeltaSeconds);
	void MoveCamera(const FVector& Position, double DeltaSeconds);
	void Rumble();
	UStaticMeshComponent* AddShape(const TCHAR* Shape, USceneComponent* Parent, const FVector& Location, const FRotator& Rotation, const FVector& Size, ELook Look);
	UInstancedStaticMeshComponent* AddLoose(const TCHAR* Name);

	board::BoardSim Sim;
	FRideInput RideInput;
	FKeyAxis LeanKeys, FeetKeys, TwistKeys;
	FVector PreviousPosition = FVector::ZeroVector; // metres
	FVector CameraFrom = FVector::ZeroVector;
	FVector LookDirection = FVector::ForwardVector;
	FVector Up = FVector::UpVector;
	FVector LastTrack = FVector::ZeroVector;
	double Accumulator = 0.0;
	double FallTime = 0.0;
	double RideTime = 0.0;
	double FinishTime = 0.0; // 0 until the finish
	double RumbleWait = 0.0;
	double Hips = 0.0; // how far the body is turned into a twist, rad
	int32 TrackIndex = 0;
	int32 CourseNumber = 0; // 1 to 4 once one is chosen

	struct FFlake
	{
		FVector Position = FVector::ZeroVector, Velocity = FVector::ZeroVector;
		double Life = 0.0;
	};
	TArray<FFlake> Flakes;
	int32 NextFlake = 0;

	UPROPERTY() TObjectPtr<ATestCourse> Course;
	UPROPERTY() TObjectPtr<USceneComponent> Rider;	// board and body together
	UPROPERTY() TObjectPtr<USceneComponent> Deck;
	UPROPERTY() TObjectPtr<USceneComponent> Body;	// rolls about the board
	UPROPERTY() TObjectPtr<USceneComponent> Facing; // turned round for goofy, and by a twist
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Heap;
	UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> Track;
	UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> Spray;
	UPROPERTY() TObjectPtr<UCameraComponent> Camera;
};
