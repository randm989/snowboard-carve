#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Tracks.h"
#include "Tasks/Task.h"
#include "MountainStream.generated.h"

class UInstancedStaticMeshComponent;
class UMaterialInterface;
class UProceduralMeshComponent;
class UStaticMesh;

/** Reads BoardSim/data/mountain.bin into board::theMountain() the first time it is called. False if it could not. */
bool LoadMountain();

/** A piece of mountain made away from the game thread, in centimetres from Origin. */
struct FMountainMesh
{
	FVector Origin = FVector::ZeroVector;
	TArray<FVector> Points, Normals;
	TArray<int32> Triangles;
	TArray<FColor> Colors; // red is ice, green marks a shape standing on the hill, blue is packed snow
};
using FMountainTask = UE::Tasks::TTask<TSharedPtr<FMountainMesh>>;

/** A square of ground, or the four smaller ones it is split into. */
struct FGroundTile
{
	int32 Level = 0; // 0 is the finest, and each one after it is twice the size
	FIntPoint At = FIntPoint::ZeroValue;
	TArray<TUniquePtr<FGroundTile>> Inside;
	FMountainTask Building;
	UProceduralMeshComponent* Mesh = nullptr;
	bool bStale = false; // the snow has changed since the mesh was made
};

/** A square of real trees near the rider. */
struct FTreeCell
{
	TArray<TPair<int32, UInstancedStaticMeshComponent*>> Copies; // with the kind of tree
	bool bLeaving = false;										 // waiting for the far forest to take over
};

/** A square of simple trees far from the rider, less the cells that have real ones. */
struct FFarTile
{
	FMountainTask Building;
	UProceduralMeshComponent* Mesh = nullptr;
	uint32 BuildingWithout = 0, Without = 0; // a bit for each cell left out
	int32 BuildingThin = 0, Thin = 0;		 // one tree in this many is drawn; 0 before the first is ready
};

/**
 * Draws the part of the open mountain that can be seen. Ground comes in square tiles that are
 * finer near the eye. Trees near it are the real models, and further off they are cones. Shapes
 * are worked out on other threads and a few are put up each frame, always before what they
 * replace is taken down.
 */
UCLASS()
class AMountainStream : public AActor
{
	GENERATED_BODY()

public:
	AMountainStream();
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

	void Show(const board::Mountain& InMountain, UMaterialInterface* Snow);
	/** Takes everything down. */
	void Hide();
	/** Call once a frame. A jump to somewhere else builds all of it at once. */
	void Follow(const FVector& Eye);
	/** Remembers what a step of a ride on the mountain does to the snow. */
	static void NoteRide(const board::State& State);
	/** The ride is over: presses it into the snow for good, and keeps that in Saved/MountainTracks.bin. */
	void PressRide();
	/** The mountain must not change while pieces of it are being made. */
	void WaitForBuilds();

private:
	void Update(const FVector2D& Eye, int32 Budget);
	void UpdateGround(FGroundTile& Tile, const FVector2D& Eye, int32& Budget);
	void ShowGround(FGroundTile& Tile, bool bShow);
	void DropGround(FGroundTile& Tile);
	void Redo(FGroundTile& Tile, const TSet<FIntPoint>& Touched);
	void UpdateTrees(const FVector2D& Eye, int32 Budget);
	void PlantCell(const FIntPoint& At, FTreeCell& Cell);
	void ClearCell(FTreeCell& Cell);
	void UpdateFar(const FVector2D& Eye, int32& Budget);

	/** Hands the task's mesh to a component once it is ready. False if it is not, or the budget is spent. */
	bool Collect(FMountainTask& Task, UProceduralMeshComponent*& Mesh, UMaterialInterface* Material, bool bShadow, int32& Budget);
	FMountainTask Launch(TFunction<TSharedPtr<FMountainMesh>()> Make);
	void Release(UProceduralMeshComponent*& Mesh);

	const board::Mountain* Mountain = nullptr;
	FVector2D LastEye = FVector2D::ZeroVector;
	bool bPlaced = false;

	TArray<TUniquePtr<FGroundTile>> Ground;
	TMap<FIntPoint, FTreeCell> Cells;
	TMap<FIntPoint, FFarTile> Far;
	TArray<UE::Tasks::FTask> Running;
	TArray<FVector2D> Sizes; // height and radius of each kind of tree, cm

	TArray<UProceduralMeshComponent*> SpareMeshes;
	TArray<TArray<UInstancedStaticMeshComponent*>> SpareTrees; // for each kind

	UPROPERTY() TArray<TObjectPtr<USceneComponent>> Made; // everything above that points at a component
	UPROPERTY() TArray<TObjectPtr<UStaticMesh>> Kinds;
	UPROPERTY() TObjectPtr<UMaterialInterface> SnowMaterial;
	UPROPERTY() TObjectPtr<UMaterialInterface> FarMaterial;
};
