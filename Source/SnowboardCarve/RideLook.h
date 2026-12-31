#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "RideLook.generated.h"

class UMaterialInterface;
class UMaterialParameterCollection;
class UMeshComponent;
class USkeletalMesh;
class UStaticMesh;
class UTexture2D;

enum class ELook : uint8 { Metal, Rock, Pole, Mark };

/**
 * Every material and model in the game, in Project Settings > Game > Ride Look. Metal, Rock and
 * Pole are drawn with Flat in a plain grey if left empty, which the ink pass turns to ink. The
 * models carry their own materials.
 */
UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "Ride Look"))
class URideLook : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	/** Turns the finished picture into ink on paper. */
	UPROPERTY(Config, EditAnywhere, Category = "Screen") TSoftObjectPtr<UMaterialInterface> PostProcess;
	/** Every letter and brush mark of the menus and gauges, laid out as in UiAtlas.h. */
	UPROPERTY(Config, EditAnywhere, Category = "Screen") TSoftObjectPtr<UTexture2D> Ui;

	/** Given the track in the snow as Track, Centre, Hole and Fine. See Look/make_look.py. */
	UPROPERTY(Config, EditAnywhere, Category = "World") TSoftObjectPtr<UMaterialInterface> Snow;
	UPROPERTY(Config, EditAnywhere, Category = "World") TSoftObjectPtr<UMaterialInterface> Spray;
	/** Falling snow: a square a flake, moved to its place by the material. */
	UPROPERTY(Config, EditAnywhere, Category = "World") TSoftObjectPtr<UMaterialInterface> Flakes;
	/** Rocks, fences and the lift. Takes its tone from the vertex colour. */
	UPROPERTY(Config, EditAnywhere, Category = "World") TSoftObjectPtr<UMaterialInterface> Prop;
	/** The stone in the cabin and what it stands on, the one place that is not ink. See Look/real.hlsl. */
	UPROPERTY(Config, EditAnywhere, Category = "World") TSoftObjectPtr<UMaterialInterface> Gem;
	UPROPERTY(Config, EditAnywhere, Category = "World") TSoftObjectPtr<UMaterialInterface> Stand;
	/** Christmas lights: a dab a bulb, turned to the eye by the material. */
	UPROPERTY(Config, EditAnywhere, Category = "World") TSoftObjectPtr<UMaterialInterface> Bulbs;
	/** The tree between the camera and the rider, in broken brush strokes. */
	UPROPERTY(Config, EditAnywhere, Category = "World") TSoftObjectPtr<UMaterialInterface> ThinTree;
	/** What several materials share. DrawnIn, DrawnIn1 and so on: the x and y in cm of each tree that hides the rider, 1, and how thin it is drawn. Rimed: 1 where the trees near the summit are frosted. */
	UPROPERTY(Config, EditAnywhere, Category = "World") TSoftObjectPtr<UMaterialParameterCollection> Shared;
	/** Takes a Color. */
	UPROPERTY(Config, EditAnywhere, Category = "World") TSoftObjectPtr<UMaterialInterface> Flat;
	UPROPERTY(Config, EditAnywhere, Category = "World") TSoftObjectPtr<UMaterialInterface> Metal;
	UPROPERTY(Config, EditAnywhere, Category = "World") TSoftObjectPtr<UMaterialInterface> Rock;
	UPROPERTY(Config, EditAnywhere, Category = "World") TSoftObjectPtr<UMaterialInterface> Pole;

	/** Rider and board on one skeleton, with the bones listed in RiderPose.h. */
	UPROPERTY(Config, EditAnywhere, Category = "Models") TSoftObjectPtr<USkeletalMesh> Rider;
	/** The common trees first, then one small one and one rare one. */
	UPROPERTY(Config, EditAnywhere, Category = "Models") TArray<TSoftObjectPtr<UStaticMesh>> Trees;

	static UMaterialInterface* Material(ELook Look, UObject* Outer);
	static void Paint(UMeshComponent* Mesh, ELook Look);

	/**
	 * Finishes every shader of the materials before anything is drawn with them. Played from the project files, Unreal
	 * makes one only when a picture first needs it, and then builds again every mesh with that material: on a long
	 * hill two pictures of 50 to 80 ms in the middle of a ride. A packaged game has them all already.
	 */
	static void Prepare();

	/** One of the engine's basic shapes, each 100 cm across at scale 1. */
	static UStaticMesh* Shape(const TCHAR* Name);
};
