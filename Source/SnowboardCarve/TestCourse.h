#pragma once

#include "CoreMinimal.h"
#include "Courses.h"
#include "GameFramework/Actor.h"
#include "RideLook.h"
#include "TestCourse.generated.h"

class UDirectionalLightComponent;
class UExponentialHeightFogComponent;
class UProceduralMeshComponent;
class USkyAtmosphereComponent;
class USkyLightComponent;
class UStaticMeshComponent;

/** Draws one of the shared test courses and lights it. The rider's physics reads the same course directly. */
UCLASS()
class ATestCourse : public AActor
{
	GENERATED_BODY()

public:
	ATestCourse();

	/** Replaces whatever is standing with this course. */
	void Build(board::CourseId Id);

	const board::Course* GetCourse() const { return Course.Get(); }

private:
	void BuildHill();
	void BuildFeature(const board::Feature& Feature);
	void BuildTrees();
	void BuildPoles();
	void AddInstances(const TCHAR* Shape, ELook Look, const TArray<FTransform>& Places, bool bShadow = true);
	UProceduralMeshComponent* AddSurface(bool bShadow);

	TUniquePtr<board::Course> Course;

	UPROPERTY() TArray<TObjectPtr<USceneComponent>> Pieces;
	UPROPERTY() TObjectPtr<UDirectionalLightComponent> Sun;
	UPROPERTY() TObjectPtr<USkyLightComponent> Sky;
	UPROPERTY() TObjectPtr<USkyAtmosphereComponent> Atmosphere;
	UPROPERTY() TObjectPtr<UExponentialHeightFogComponent> Haze;
};
