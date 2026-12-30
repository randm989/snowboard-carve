#pragma once

#include "CoreMinimal.h"
#include "Blasts.h"
#include "Courses.h"
#include "GameFramework/Actor.h"
#include "Lessons.h"
#include "RideLook.h"
#include "TestCourse.generated.h"

namespace board
{
class Together;
}
class ALife;
class ARiders;
class AMountainStream;
class AScenery;
class ASnowCover;
class UHierarchicalInstancedStaticMeshComponent;
class UProceduralMeshComponent;
class UStaticMesh;

/** Draws one of the shared test courses. The rider's physics reads the same course directly. */
UCLASS()
class ATestCourse : public AActor
{
	GENERATED_BODY()

public:
	/** m from the eye. The fine ground ends at the first, and the rough one begins at the second. */
	static constexpr double FineTo = 260.0, RoughFrom = 250.0;

	ATestCourse();
	virtual void BeginPlay() override;

	/** Replaces whatever is standing with this course. */
	void Build(board::CourseId Id, double Steepness = 1.0);
	/** Outlines what the lesson points at, and marks the player's saved spot, in place of the last ones. */
	void ShowMarks(const board::Lessons& Lessons, const board::Vec3* Spot = nullptr);

	/** How much work goes into shadows: one of board::lightLevels. A change stops the game for a moment. */
	void SetLightLevel(int32 Number);

	/** Keeps the open mountain built around the eye. Call once a frame. */
	void Follow(const FVector& Eye);
	/** Opens a loop where the rider goes through its own snow. Call once a frame. */
	void OpenGates(const board::State& State);
	/** On land that folds, lets the pieces that lie as they are drawn be left out while they are out of sight. Once a frame, after AScenery::Bend. */
	void KeepInSight(bool bRiding);

	/** Puts back what dynamite has done. For friends all of it has gone off already, so that everybody rides the same ground. */
	void RearmBlasts(bool bSpent) { Blasts.reset(*Course, bSpent); }
	/** Call before each step of the ride. */
	void StepBlasts(const board::State& State, board::Snow& InSnow, double DeltaSeconds) { Blasts.step(*Course, State, InSnow, DeltaSeconds); }
	const board::Blasts& GetBlasts() const { return Blasts; }

	/** On the open mountain, a ride wears its line into the snow. Note every step of it, and press it in once it is over. */
	void NoteRide(const board::State& State);
	void PressRide(bool bTogether);
	/** Friends' finished rides, on the open mountain. */
	void PressTogether(board::Together& Session, const board::Vec3& Player, bool bRiding);

	const board::Course* GetCourse() const { return Course.Get(); }
	ASnowCover* GetSnow() const { return Snow; }
	AScenery* GetScenery() const { return Scenery; }
	ALife* GetLife() const { return Life; }
	ARiders* GetRiders() const { return Riders; }

private:
	void BuildHill();
	void BuildPaths();
	void BuildCharges();
	void BuildModels();
	/** What of the models is there only before a charge goes off, or after. See board::Meshes::there. */
	TArray<TPair<int32, TWeakObjectPtr<UProceduralMeshComponent>>> Passing;
	UProceduralMeshComponent* LayPiece(const board::Paths::Sheet& From, bool bSnow);
	void BuildFeature(const board::Feature& Feature);
	void BuildPoles();
	UHierarchicalInstancedStaticMeshComponent* AddInstances(UStaticMesh* Mesh, const TArray<FTransform>& Places);
	UProceduralMeshComponent* AddSurface(bool bShadow);

	TUniquePtr<board::Course> Course;
	board::Blasts Blasts;
	double ShadowTile = 32.0; // for the mountain, see board::lightLevels

	UPROPERTY() TArray<TObjectPtr<USceneComponent>> Pieces;
	struct FLoose
	{
		TWeakObjectPtr<UPrimitiveComponent> Mesh;
		double From, To; // m down the hill
		bool bBent;
		int32 Ground = 0; // where KeepInSight chooses between them: 1 is the fine ground, 2 the rough
		bool bShown = true;
	};
	TArray<FLoose> Loose; // the pieces of land that folds
	TArray<TPair<int32, TWeakObjectPtr<UProceduralMeshComponent>>> Gates; // see board::Paths::passing
	TArray<TPair<TWeakObjectPtr<UProceduralMeshComponent>, TWeakObjectPtr<UProceduralMeshComponent>>> Charged; // the snow round each charge, before and after
	UPROPERTY() TObjectPtr<UProceduralMeshComponent> Marks;
	UPROPERTY() TObjectPtr<ASnowCover> Snow;
	UPROPERTY() TObjectPtr<AScenery> Scenery; // the light and everything beside the run
	UPROPERTY() TObjectPtr<ALife> Life; // birds, falling snow and the like
	UPROPERTY() TObjectPtr<ARiders> Riders; // the other people
	UPROPERTY() TObjectPtr<AMountainStream> Stream; // made when the open mountain is first chosen
};
