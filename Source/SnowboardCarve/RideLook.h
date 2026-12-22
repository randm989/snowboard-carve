#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "RideLook.generated.h"

class UMaterialInterface;
class UMeshComponent;

enum class ELook : uint8 { Snow, Ice, GroomLine, Metal, Rock, Trunk, Leaves, Board, Clothes, Jacket, Helmet, Lens, Track, Spray, RedPole, BluePole, DarkPole };

/**
 * Every material in the game, in Project Settings > Game > Ride Look. Anything left empty
 * is drawn in a plain stand-in colour. The art style is swapped here and nowhere else.
 */
UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "Ride Look"))
class URideLook : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	/** Drawn over the finished picture, such as ink outlines and paper grain. */
	UPROPERTY(Config, EditAnywhere, Category = "Screen") TSoftObjectPtr<UMaterialInterface> PostProcess;

	UPROPERTY(Config, EditAnywhere, Category = "World") TSoftObjectPtr<UMaterialInterface> Snow;
	UPROPERTY(Config, EditAnywhere, Category = "World") TSoftObjectPtr<UMaterialInterface> Ice;
	UPROPERTY(Config, EditAnywhere, Category = "World") TSoftObjectPtr<UMaterialInterface> GroomLine;
	UPROPERTY(Config, EditAnywhere, Category = "World") TSoftObjectPtr<UMaterialInterface> Metal;
	UPROPERTY(Config, EditAnywhere, Category = "World") TSoftObjectPtr<UMaterialInterface> Rock;
	UPROPERTY(Config, EditAnywhere, Category = "World") TSoftObjectPtr<UMaterialInterface> Trunk;
	UPROPERTY(Config, EditAnywhere, Category = "World") TSoftObjectPtr<UMaterialInterface> Leaves;
	UPROPERTY(Config, EditAnywhere, Category = "World") TSoftObjectPtr<UMaterialInterface> Track;
	UPROPERTY(Config, EditAnywhere, Category = "World") TSoftObjectPtr<UMaterialInterface> Spray;

	UPROPERTY(Config, EditAnywhere, Category = "Rider") TSoftObjectPtr<UMaterialInterface> Board;
	UPROPERTY(Config, EditAnywhere, Category = "Rider") TSoftObjectPtr<UMaterialInterface> Clothes;
	UPROPERTY(Config, EditAnywhere, Category = "Rider") TSoftObjectPtr<UMaterialInterface> Jacket;
	UPROPERTY(Config, EditAnywhere, Category = "Rider") TSoftObjectPtr<UMaterialInterface> Helmet;
	UPROPERTY(Config, EditAnywhere, Category = "Rider") TSoftObjectPtr<UMaterialInterface> Lens;

	/** The material for a part. Amount blends the stand-in colour from snow toward it. */
	static UMaterialInterface* Material(ELook Look, UObject* Outer, float Amount = 1.0f);
	static void Paint(UMeshComponent* Mesh, ELook Look);

	/** One of the engine's basic shapes, each 100 cm across at scale 1. */
	static class UStaticMesh* Shape(const TCHAR* Name);
};
