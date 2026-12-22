#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "RideLook.generated.h"

class UMaterialInterface;
class UMeshComponent;
class UStaticMesh;

enum class ELook : uint8 { Metal, Rock, Trunk, Leaves, Board, Clothes, Jacket, Helmet, Lens, Scarf, Boots, Gloves, Pole };

/**
 * Every material in the game, in Project Settings > Game > Ride Look. Parts left empty are
 * drawn with Flat in a plain grey, which the ink pass turns to ink. The art style is swapped
 * here and nowhere else.
 */
UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "Ride Look"))
class URideLook : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	/** Turns the finished picture into ink on paper. */
	UPROPERTY(Config, EditAnywhere, Category = "Screen") TSoftObjectPtr<UMaterialInterface> PostProcess;

	/** Given the track in the snow as Track, Centre, Hole and Fine. See Look/make_look.py. */
	UPROPERTY(Config, EditAnywhere, Category = "World") TSoftObjectPtr<UMaterialInterface> Snow;
	UPROPERTY(Config, EditAnywhere, Category = "World") TSoftObjectPtr<UMaterialInterface> Spray;
	/** Takes a Color. */
	UPROPERTY(Config, EditAnywhere, Category = "World") TSoftObjectPtr<UMaterialInterface> Flat;
	UPROPERTY(Config, EditAnywhere, Category = "World") TSoftObjectPtr<UMaterialInterface> Metal;
	UPROPERTY(Config, EditAnywhere, Category = "World") TSoftObjectPtr<UMaterialInterface> Rock;
	UPROPERTY(Config, EditAnywhere, Category = "World") TSoftObjectPtr<UMaterialInterface> Trunk;
	UPROPERTY(Config, EditAnywhere, Category = "World") TSoftObjectPtr<UMaterialInterface> Leaves;
	UPROPERTY(Config, EditAnywhere, Category = "World") TSoftObjectPtr<UMaterialInterface> Pole;

	UPROPERTY(Config, EditAnywhere, Category = "Rider") TSoftObjectPtr<UMaterialInterface> Board;
	UPROPERTY(Config, EditAnywhere, Category = "Rider") TSoftObjectPtr<UMaterialInterface> Clothes;
	UPROPERTY(Config, EditAnywhere, Category = "Rider") TSoftObjectPtr<UMaterialInterface> Jacket;
	UPROPERTY(Config, EditAnywhere, Category = "Rider") TSoftObjectPtr<UMaterialInterface> Helmet;
	UPROPERTY(Config, EditAnywhere, Category = "Rider") TSoftObjectPtr<UMaterialInterface> Lens;
	UPROPERTY(Config, EditAnywhere, Category = "Rider") TSoftObjectPtr<UMaterialInterface> Scarf;
	UPROPERTY(Config, EditAnywhere, Category = "Rider") TSoftObjectPtr<UMaterialInterface> Boots;
	UPROPERTY(Config, EditAnywhere, Category = "Rider") TSoftObjectPtr<UMaterialInterface> Gloves;

	static UMaterialInterface* Material(ELook Look, UObject* Outer);
	static void Paint(UMeshComponent* Mesh, ELook Look);

	/** One of the engine's basic shapes, each 100 cm across at scale 1. */
	static UStaticMesh* Shape(const TCHAR* Name);
};
