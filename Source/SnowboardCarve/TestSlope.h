#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "TestSlope.generated.h"

class UDirectionalLightComponent;
class UExponentialHeightFogComponent;
class UInstancedStaticMeshComponent;
class USkyAtmosphereComponent;
class USkyLightComponent;
class UStaticMeshComponent;

/** A long, even slope through the world origin, falling toward +X, with a low sun and sky. */
UCLASS()
class ATestSlope : public AActor
{
	GENERATED_BODY()

public:
	ATestSlope();
	virtual void BeginPlay() override;

	/** Steepness in degrees. */
	UPROPERTY(EditAnywhere, Category = "Slope")
	double Angle = 8.0;

private:
	UPROPERTY() TObjectPtr<USceneComponent> Hill;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Snow;
	UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> Grooves;
	UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> Trees;
	UPROPERTY() TObjectPtr<UDirectionalLightComponent> Sun;
	UPROPERTY() TObjectPtr<USkyLightComponent> Sky;
	UPROPERTY() TObjectPtr<USkyAtmosphereComponent> Atmosphere;
	UPROPERTY() TObjectPtr<UExponentialHeightFogComponent> Haze;
};
