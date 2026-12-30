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
 * of it is one small mesh made afresh each frame. It casts live shadows, as the rider does.
 */
UCLASS()
class ALife : public AActor
{
	GENERATED_BODY()

public:
	ALife();

	virtual void Tick(float DeltaSeconds) override;

	/** For a new course, once its scenery stands. Call Clear before either is replaced. */
	void Build(const board::Course& Course, AScenery& InScenery, board::Blasts& Blasts);
	void Clear();
	void Restart(const board::State& State);
	/** The snow was put back as it was at a saved spot. */
	void Restored();

	/** The chair that somebody else draws the riders of, or -1, and those that the rest of the party sit in. See board::Life::emptyChair. */
	void SetEmptyChair(int32 Chair, TArray<int32>&& Taken) { EmptyChair = Chair; TakenChairs = MoveTemp(Taken); }
	/** Clouds in the way of somebody who falls off the land. See board::Life::bank. */
	void SetBank(const board::Vec3& From, const board::Vec3& Way, double Age);
	/** Once a frame, after posing the rider and before drawing the snow. It is drawn once the lift has moved. */
	void Update(const rider::Animator& Animator, const board::State& State, board::Snow& Snow, double DeltaSeconds, float Volume);

	/** No gusts of wind until the next Build. For films. */
	void Calm();

	/** The gusts of wind on the hill, or none before Build. */
	const board::Life* GetLife() const { return Life.Get(); }

private:
	void Show(int32 Count);

	TUniquePtr<board::Life> Life;
	int32 EmptyChair = -1;
	TArray<int32> TakenChairs;
	const board::Snow* Under = nullptr; // set by Update, until drawn
	TArray<FVector> Points, Normals;
	TArray<FColor> Colors;
	int32 Idle = 0; // frames that most of them have not been needed

	UPROPERTY() TObjectPtr<AScenery> Scenery;
	UPROPERTY() TObjectPtr<UProceduralMeshComponent> Mesh;
	UPROPERTY() TArray<TObjectPtr<USoundBase>> Sounds; // in the order of Life::Sound
};
