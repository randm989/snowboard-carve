#pragma once

#include "BoardSim.h"
#include "CoreMinimal.h"
#include "GameFramework/Pawn.h"
#include "RiderPawn.generated.h"

class UCameraComponent;
class UInstancedStaticMeshComponent;
class UStaticMeshComponent;

/** What the player is asking for, after keyboard and gamepad are combined. */
struct FRideInput
{
	double Lean = 0.0;	// -1..1, left/right in the direction of travel
	double Left = 0.0;	// 0..1, foot weight on the board's left side
	double Right = 0.0; // 0..1, foot weight on the board's right side
};

/** An analog value driven by two keys: a tap moves it a step, holding ramps it, letting go eases it back. */
struct FKeyAxis
{
	double Value = 0.0;
	double Held = 0.0;
	void Update(bool bNegative, bool bPositive, double DeltaSeconds, double TapSize, double Release);

private:
	int32 LastDirection = 0;
};

/** Runs BoardSim at a fixed 120 Hz and shows the result with stand-in art. */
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

	/** Toes on the left. Changes which way the rider faces, not the physics. */
	UPROPERTY(EditAnywhere, Category = "Ride") bool bGoofy = false;
	UPROPERTY(EditAnywhere, Category = "Ride") bool bShowBalancedLean = true;
	/** Sideways imbalance the rider can absorb, in g. */
	UPROPERTY(EditAnywhere, Category = "Ride") double Forgiveness = 0.35;
	/** How hard a leading edge bites, in g. */
	UPROPERTY(EditAnywhere, Category = "Ride") double CatchBite = 2.5;
	/** Smaller turns tighter, in metres. */
	UPROPERTY(EditAnywhere, Category = "Ride") double Sidecut = 9.0;
	UPROPERTY(EditAnywhere, Category = "Ride") double StartSpeed = 2.0;
	UPROPERTY(EditAnywhere, Category = "Keyboard") double TapSize = 0.1;
	UPROPERTY(EditAnywhere, Category = "Keyboard") double KeyRelease = 1.2;

private:
	void ResetRide();
	void ReadInput(double DeltaSeconds);
	bool FindGround(const FVector& Near, const FVector& Up, board::Ground& Out) const;
	void Pose(double DeltaSeconds, double Blend);
	void PoseFall(double Side);
	void LeaveTrack(const FVector& Position, const FQuat& Orientation);
	void MoveCamera(const FVector& Position, double DeltaSeconds);
	void Rumble();
	UStaticMeshComponent* AddShape(const TCHAR* Name, USceneComponent* Parent);

	board::BoardSim Sim;
	board::Ground Ground;
	FRideInput RideInput;
	FKeyAxis LeanKeys, FeetKeys;
	FVector PreviousPosition = FVector::ZeroVector; // metres
	FVector LookDirection = FVector::ForwardVector;
	FVector LastTrack = FVector::ZeroVector;
	double Accumulator = 0.0;
	double FallTime = 0.0;
	double RumbleWait = 0.0;
	int32 TrackIndex = 0;
	bool bStarted = false;

	UPROPERTY() TObjectPtr<USceneComponent> Rider;	 // board and body together
	UPROPERTY() TObjectPtr<USceneComponent> Deck;
	UPROPERTY() TObjectPtr<USceneComponent> Body;	 // rolls about the board
	UPROPERTY() TObjectPtr<USceneComponent> Facing; // turned round for goofy
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Parts;
	UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> Track;
	UPROPERTY() TObjectPtr<UCameraComponent> Camera;
};
