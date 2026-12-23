#pragma once

#include "CoreMinimal.h"
#include "Courses.h"
#include "GameFramework/Actor.h"
#include "Lessons.h"
#include "RideLook.h"
#include "TestCourse.generated.h"

class AMountainStream;
class ASnowCover;
class UDirectionalLightComponent;
class UHierarchicalInstancedStaticMeshComponent;
class UProceduralMeshComponent;
class USkyLightComponent;
class UStaticMesh;

/** Draws one of the shared test courses and lights it. The rider's physics reads the same course directly. */
UCLASS()
class ATestCourse : public AActor
{
	GENERATED_BODY()

public:
	ATestCourse();
	virtual void BeginPlay() override;

	/** Replaces whatever is standing with this course. */
	void Build(board::CourseId Id, double Steepness = 1.0);
	/** Outlines what the lesson points at, in place of the last outlines. */
	void ShowMarks(const board::Lessons& Lessons);

	/** Keeps the open mountain built around the eye. Call once a frame. */
	void Follow(const FVector& Eye);

	const board::Course* GetCourse() const { return Course.Get(); }
	ASnowCover* GetSnow() const { return Snow; }

private:
	void BuildHill();
	void BuildFeature(const board::Feature& Feature);
	void BuildTrees();
	void BuildPoles();
	UHierarchicalInstancedStaticMeshComponent* AddInstances(UStaticMesh* Mesh, const TArray<FTransform>& Places);
	UProceduralMeshComponent* AddSurface(bool bShadow);

	TUniquePtr<board::Course> Course;

	UPROPERTY() TArray<TObjectPtr<USceneComponent>> Pieces;
	UPROPERTY() TObjectPtr<UProceduralMeshComponent> Marks;
	UPROPERTY() TObjectPtr<UDirectionalLightComponent> Sun;
	UPROPERTY() TObjectPtr<USkyLightComponent> Sky;
	UPROPERTY() TObjectPtr<ASnowCover> Snow;
	UPROPERTY() TObjectPtr<AMountainStream> Stream; // made when the open mountain is first chosen
};
