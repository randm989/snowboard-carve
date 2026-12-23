#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Riders.h"
#include "RidersActor.generated.h"

class AScenery;
class UProceduralMeshComponent;

/**
 * The other people on the hill, from BoardSim/core/Riders.h: one mesh made afresh each frame with their
 * shadows in it, and another with everybody's tracks, which changes only now and then.
 */
UCLASS()
class ARiders : public AActor
{
	GENERATED_BODY()

public:
	ARiders();

	/** For a new course, once its scenery stands. Call Clear before either is replaced. */
	void Build(const board::Course& Course, const AScenery& Scenery);
	void Clear();
	/** With bAlone nobody else is about, as in a lesson. */
	void Restart(const board::State& State, bool bAlone);
	/** The snow was put back as it was at a saved spot. */
	void Restored(const board::State& State);

	/** The player's best ride down this course, drawn with the others. Null until there is a course. */
	board::Ghost* GetGhost() { return Riders ? &Riders->ghost : nullptr; }

	/** After each step of the ride. True when the player has just ridden into somebody. */
	bool Step(const board::State& State, const board::Tuning& Tuning, const board::Ground& Ground, board::Snow& Snow, double StepSeconds);
	/** Once a frame, with the camera in its place and before the snow is drawn. Blend is how far the frame is between the last two steps. */
	void Draw(board::Snow& Snow, const FVector& Eye, const FVector& Way, double DeltaSeconds, double Blend);

private:
	TUniquePtr<board::Riders> Riders;
	int32 TrackVersion = -1;
	TArray<FVector> Points, Normals; // kept only to save making them again
	TArray<FColor> Colors;

	void Show(UProceduralMeshComponent* Mesh, const board::Shape& Shape, int32& Room);

	int32 PeopleRoom = 0, TrackRoom = 0; // corners each mesh has room for
	UPROPERTY() TObjectPtr<UProceduralMeshComponent> People;
	UPROPERTY() TObjectPtr<UProceduralMeshComponent> Tracks;
};
