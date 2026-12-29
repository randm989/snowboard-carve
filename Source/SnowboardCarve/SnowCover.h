#pragma once

#include "Caked.h"
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Gusts.h"
#include "GroomedBeds.h"
#include "RiderSnow.h"
#include "SnowCover.generated.h"

class UMaterialInstanceDynamic;
class UMeshComponent;
class UProceduralMeshComponent;
class UTexture2D;

/**
 * Shows board::Snow. The heights go to the snow material as a texture. A fine patch under the
 * rider bends to them, the broad snow beyond it is only shaded by them, and flying snow is
 * drawn as painted clumps facing the camera.
 */
UCLASS()
class ASnowCover : public AActor
{
	GENERATED_BODY()

public:
	ASnowCover();
	virtual void BeginPlay() override;

	/** For the course's own snow. */
	UMaterialInterface* GetBroadMaterial() const;
	/** The same snow without tracks, for what doesn't lie on the hill: they are kept by x and y, and would show on a loop overhead. */
	UMaterialInterface* GetPlainMaterial() const;

	/** Sun points at the sun and is as long as the light it gives a white surface facing it. Shade is the sky's share. */
	void SetLight(const FVector& Sun, float Shade);

	/** The standing shadows. From is the map's corner in metres, and Scale one over its size. */
	void SetShade(UTexture2D* Map, const FVector2D& From, const FVector2D& Scale);

	/** How many spots the snow looks at on the way to the sun for its long shadows, as in LightLevel.h. 0 leaves them out. */
	void SetSteps(int32 Count);

	/** The faint lines of other riders. Off on the open mountain, where every line is a real one. */
	void ShowOldTracks(bool bShow);

	/** Above the trees, where the ribs of the mountain are drawn by their dark and their bright side. */
	void SetHigh(bool bHigh);

	/** How far the snowcats have got, and their lamps. Null where there are none. Once a frame, after ARiders::Draw. */
	void SetGroomer(const board::Groomer* Groomer, const FVector& Eye);

	void Restart(const board::State& State);
	void Step(const board::State& State, const board::Tuning& Ride, const board::Ground& Ground, const board::Course& Course, double DeltaSeconds);
	/** Lets the snow give way to a fallen rider's body. Call once a frame, after posing it. */
	void Tumble(const rider::Animator& Animator, const board::State& State, const board::Course& Course, double DeltaSeconds);
	/** Snow sticks to a rider who lay in it and shakes off again. Call once a frame after Tumble. */
	void Cake(UMeshComponent* Figure, rider::Caked& Caked, const rider::Animator& Animator, const board::State& State, const board::Course& Course, double DeltaSeconds);
	void Draw(const board::State& State, const board::Course& Course, const FVector& Eye, const std::vector<board::Grain>& Haze);

	/** For saving the snow and bringing it back. Call Restored after changing it. */
	board::Snow& GetSnow() { return Snow; }
	void Restored() { PatchAt = FIntPoint(MAX_int32, 0); }

	/** How deep the board is, in metres. */
	double GetSink() const { return Snow.sink; }

private:
	void SendTrack();
	/** Was is where it lay before. */
	void LayPatch(const board::Course& Course, const FIntPoint& Was);
	void LiftPatch(const board::Course& Course);
	void DrawSwell(const board::Course& Course);
	void PaintSpray(const FVector& Eye, const std::vector<board::Grain>& Haze, const board::Course* Above);
	void FillSpray(int32 First, const FVector& Eye, const std::vector<board::Grain>& Haze, const board::Course* Above, TArray<FVector>& Points, TArray<FVector2D>& UVs, TArray<FColor>& Colors) const;

	board::Snow Snow;
	FIntPoint PatchAt = FIntPoint(MAX_int32, 0);
	int32 Steps = 0; // as in the material
	TArray<FVector> Laid; // the patch as it lies when nothing heaves
	bool bHoled = false; // the patch leaves out what was dug away for a model
	TArray<FColor> LaidColors;
	FGroomedBeds LaidBeds;
	const board::Course* LaidOn = nullptr; // only to tell whether it is the same one
	int32 LaidAfter = 0; // blasts
	bool bHeaved = false;

	UPROPERTY() TObjectPtr<UProceduralMeshComponent> Patch;
	UPROPERTY() TObjectPtr<UProceduralMeshComponent> Swell;
	UPROPERTY() TObjectPtr<UProceduralMeshComponent> Spray;
	UPROPERTY() TObjectPtr<UTexture2D> Track;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> Broad;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> Fine;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> Plain;
	UPROPERTY() TObjectPtr<UTexture2D> NoTrack;
};
