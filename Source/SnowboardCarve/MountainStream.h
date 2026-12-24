#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "GroomedBeds.h"
#include "Together.h"
#include "Tracks.h"
#include "Tasks/Task.h"

#include <string>
#include "MountainStream.generated.h"

class UInstancedStaticMeshComponent;
class UMaterialInterface;
class UProceduralMeshComponent;
class UStaticMesh;

/** Starts reading BoardSim/data/mountain.bin away from the game thread, so the mountain is there by the time somebody picks it. */
void PrepareMountain();
/** Has BoardSim/data/mountain.bin in board::theMountain(), waiting for it if need be. False if it could not be read. */
bool LoadMountain();

/** A piece of mountain made away from the game thread, in centimetres from Origin. */
struct FMountainMesh
{
	FVector Origin = FVector::ZeroVector;
	TArray<FVector> Points, Normals;
	TArray<int32> Triangles;
	TArray<FColor> Colors; // red is ice, green marks a shape standing on the hill, blue is packed snow
	FGroomedBeds Beds;	   // empty where no groomed run lies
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

/** The trees of a cell by kind, in centimetres from Origin. */
struct FTreePlaces
{
	FVector Origin = FVector::ZeroVector;
	TArray<TArray<FTransform>> Kinds;
};

using FTreeTask = UE::Tasks::TTask<TSharedPtr<FTreePlaces>>;

/** What may still be put up this frame. Only one piece may go over it, so a large one never waits for ever. */
struct FStreamBudget
{
	bool bAll = false; // no limit, after a jump
	int32 Left = 0;	   // roughly in corners of mesh

	bool Take(int32 Cost)
	{
		if (!bAll && Left <= 0)
		{
			return false;
		}
		Left -= bAll ? 0 : Cost;
		return true;
	}
};

/** A square of real trees near the rider. */
struct FTreeCell
{
	FTreeTask Placing;
	TSharedPtr<FTreePlaces> Places;								 // until every kind stands
	int32 NextKind = 0;
	bool bPlanted = false;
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
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

	void Show(const board::Mountain& InMountain, UMaterialInterface* Snow);
	/** The widest square of ground that casts a shadow, in metres. Those that stand follow at once. */
	void SetShadowTile(double Size);
	/** Takes everything down. */
	void Hide();
	/** Call once a frame. A jump to somewhere else builds all of it at once. */
	void Follow(const FVector& Eye);
	/** Remembers what a step of a ride on the mountain does to the snow. */
	static void NoteRide(const board::State& State);
	/** The name of the worn line the rider last came upon for the first time, and how many are found. Kept in Saved/TrailsFound.txt. */
	static const std::string& LookForTrail(const board::State& State);
	/**
	 * The ride is over: presses it into the snow for good, and keeps that in Saved/MountainTracks.bin.
	 * With bTogether the ride goes through the session instead, and only what it pressed is kept. After riding
	 * on a friend's snow it puts the player's own back.
	 */
	void PressRide(bool bTogether);
	/** Presses the friends' finished rides that are due, in the order the host gave them. */
	void PressTogether(board::Together& Session, const board::Vec3& Player, bool bRiding);
	/** The mountain must not change while pieces of it are being made. */
	void WaitForBuilds();

private:
	void Update(const FVector2D& Eye, FStreamBudget Budget);
	void UpdateGround(FGroundTile& Tile, const FVector2D& Eye, FStreamBudget& Budget);
	void ShowGround(FGroundTile& Tile, bool bShow);
	void DropGround(FGroundTile& Tile);
	void ShadeGround(FGroundTile& Tile);
	void Redo(FGroundTile& Tile, const TSet<FIntPoint>& Touched);
	void RedoTouched();
	void KeepTracks();
	void GiveBack();
	void UpdateTrees(const FVector2D& Eye, FStreamBudget& Budget);
	/** Puts up as much of a cell as the budget allows, one kind of tree at a time. */
	void PlantCell(FTreeCell& Cell, FStreamBudget& Budget);
	void PlantKind(const FTreePlaces& Places, int32 Kind, FTreeCell& Cell);
	UInstancedStaticMeshComponent* NewTrees(int32 Kind);
	UProceduralMeshComponent* NewMesh();
	/** Makes components ahead of need, so that none has to be made while riding. */
	void FillSpares();
	void TopUpSpares(FStreamBudget& Budget);
	void ClearCell(FTreeCell& Cell);
	void UpdateFar(const FVector2D& Eye, FStreamBudget& Budget);

	/** Hands the task's mesh to a component once it is ready. False if it is not, or the budget is spent. */
	bool Collect(FMountainTask& Task, UProceduralMeshComponent*& Mesh, UMaterialInterface* Material, bool bShadow, FStreamBudget& Budget);
	FMountainTask Launch(TFunction<TSharedPtr<FMountainMesh>()> Make);
	void Release(UProceduralMeshComponent*& Mesh);

	const board::Mountain* Mountain = nullptr;
	FVector2D LastEye = FVector2D::ZeroVector;
	bool bPlaced = false;
	double ShadowTile = 32.0; // of the first of board::lightLevels

	/** What was done in the last frame, for the log. */
	struct FWork
	{
		double Seconds = 0.0;
		int32 Corners = 0, Planted = 0, Cleared = 0, Components = 0;
	};
	FWork Did;
	double Tidied = 0.0, TidyBegan = 0.0; // when unused objects were last thrown away
	FDelegateHandle BeforeTidy, AfterTidy;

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
