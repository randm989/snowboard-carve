#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Life.h"
#include "LifeActor.generated.h"

class AScenery;
class UProceduralMeshComponent;
class USoundBase;

/**
 * Birds, snow off the branches, a hare, breath and people on the lift, from BoardSim/core/Life.h. All
 * of it is one small mesh made afresh each frame, with its shadows in it, so nothing here casts any.
 */
UCLASS()
class ALife : public AActor
{
	GENERATED_BODY()

public:
	ALife();

	virtual void Tick(float DeltaSeconds) override;

	/** For a new course, once its scenery stands. Call Clear before either is replaced. */
	void Build(const board::Course& Course, AScenery& InScenery);
	void Clear();
	void Restart(const board::State& State);
	/** The snow was put back as it was at a saved spot. */
	void Restored();

	/** Once a frame, after posing the rider and before drawing the snow. It is drawn once the lift has moved. */
	void Update(const rider::Animator& Animator, const board::State& State, board::Snow& Snow, double DeltaSeconds, float Volume);

private:
	void Show(int32 Count);

	TUniquePtr<board::Life> Life;
	const board::Snow* Under = nullptr; // set by Update, until drawn
	TArray<FVector> Points, Normals;
	TArray<FColor> Colors;

	UPROPERTY() TObjectPtr<AScenery> Scenery;
	UPROPERTY() TObjectPtr<UProceduralMeshComponent> Mesh;
	UPROPERTY() TArray<TObjectPtr<USoundBase>> Sounds; // in the order of Life::Sound
};
