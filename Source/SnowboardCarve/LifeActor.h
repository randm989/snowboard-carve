#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Life.h"
#include "LifeActor.generated.h"

class ASnowCover;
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

	/** For a new course. Both must stay until the next Build. */
	void Build(const board::Course& Course, const board::Scenery& Around);
	void SetLight(const board::Daylight& Day, const board::ShadeMap& Shade);
	void Restart(const board::State& State);

	/** Once a frame, after posing the rider and before drawing the snow. */
	void Update(const rider::Animator& Animator, const board::State& State, board::Snow& Snow, double DeltaSeconds, float Volume);

private:
	void Show();

	TUniquePtr<board::Life> Life;

	UPROPERTY() TObjectPtr<UProceduralMeshComponent> Mesh;
	UPROPERTY() TArray<TObjectPtr<USoundBase>> Sounds; // in the order of Life::Sound
};
