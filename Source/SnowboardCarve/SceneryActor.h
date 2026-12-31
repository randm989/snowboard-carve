#pragma once

#include "CoreMinimal.h"
#include "Beckon.h"
#include "Cabin.h"
#include "GameFramework/Actor.h"
#include "Gusts.h"
#include "RideCamera.h"
#include "Scenery.h"
#include "Snaps.h"
#include "SceneryActor.generated.h"

class ASnowCover;
class UDirectionalLightComponent;
class UMeshComponent;
class UInstancedStaticMeshComponent;
class UMaterialInstanceDynamic;
class UPostProcessComponent;
class UProceduralMeshComponent;
class USkyLightComponent;
class UStaticMesh;
class UStaticMeshComponent;
class UTexture2D;

/**
 * The light, the ink pass and everything around a run: land, trees, rocks, fences and the lift, from
 * the lists in BoardSim/core/Scenery.h. Shadows that never move are worked out once per course and
 * light, so only the rider and the course's own features need live ones.
 */
UCLASS()
class AScenery : public AActor
{
	GENERATED_BODY()

public:
	AScenery();
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	/** The course must outlive this, or be followed by another call. Uses the light that suits it. */
	void Build(const board::Course& Course, ASnowCover* InSnow);
	/** One of board::daylights, and it stays. */
	void SetDaylight(int32 Number);
	/** How much work goes into shadows: one of board::lightLevels. A change stops the game for a moment. */
	void SetLevel(int32 Number);
	/** Darkens a rider standing in a shadow from the shade map. At is in metres. */
	void ShadeRider(UMeshComponent* Figure, const FVector& At, int32 Scarf, int32 Deck = 0) const;
	/** Lets an unfound place on the open mountain draw the eye. Call once a frame. */
	void DrawEye(const board::Course& Course, const board::State& State, double DeltaSeconds);

	/** Leans the trees that a gust has hit. */
	void Sway(const std::array<board::Gusts::Shaken, board::Gusts::shakes>& Trees);
	/** Trees that fold at the trunk: board::Blasts::snaps, once a frame. */
	void FoldTrees(const std::array<board::Snaps::Bent, board::Snaps::most>& Trees);
	/** Folds the land round a rider at X, in metres. Call once a frame, also on courses that lie still. See BoardSim/core/Fold.h. */
	void Bend(const board::Folding& Fold, double X, double Y);
	/** Draws the trees that hide the rider in broken strokes: RideCamera::thinned, once a frame. */
	void ThinTrees(const board::Course& Course, const std::array<board::RideCamera::Thinned, board::RideCamera::thinMost>& Trees, bool bShow);
	/** The light now. It changes all the time on the open mountain, where the day goes by. */
	const board::Daylight& GetDaylight() const { return Day; }
	/** The time of board::hoursAt, on every course. -hours=17.5 holds it. */
	double GetHours() const { return Hours; }
	/** A mission can have a time of day of its own. Below 0 gives it back to the clock. */
	void AskHours(double InHours) { AskedHours = InHours; }
	/** For filming: this time of day and no other, on a course whose light never changes too. */
	void HoldHours(double InHours);
	/** The cabin of the course, its stone at At with whoever stands in its light, and whether the picture is in the room. Call once a frame. */
	void ShowCabin(const board::Course& Course, const board::Vec3& At, double Turned, const std::vector<board::Vec4>& Near);
	/** For RideMeasure.h: the picture without live shadows, or without ink. */
	void ShowForMeasure(bool bShadows, bool bInk);
	const board::Scenery& GetAround() const { return *Around; }
	const board::ShadeMap& GetShadeMap() const { return Map; }
	/** The clock of the chairs, once a frame. While the player sits in one they move every frame, else on twos. */
	void SetLift(double Seconds, bool bRiding) { LiftClock = Seconds; bLiftRide = bRiding; }
	/** The time the lift was last moved to, for whoever sits on it. */
	double GetLiftSeconds() const { return LiftSeconds; }

private:
	void AddShapes(const board::Course& Course);
	void AddTrees(const board::Course& Course);
	/** Picks how detailed each tree is where Unreal can't: on courses whose land folds over. Once a frame. */
	void SortTrees();
	/** Christmas lights, in December by this PC's clock. -lights shows them all year and -nolights never. */
	void HangLights(const board::Course& Course);
	void MoveChairs();
	void SendShade();
	/** Everything the light changes but the standing shadows. */
	void Shine(const board::Daylight& To);
	void PassTime(float DeltaSeconds);
	UInstancedStaticMeshComponent* AddCopies(UStaticMesh* Mesh, const TArray<FTransform>& Places);
	void AddCabin(const board::Course& Course);
	void AddStand(const FTransform& Place);
	UProceduralMeshComponent* AddSurface(const board::Shape& Shape, UMaterialInterface* Material);

	/** The trees of one model on a course whose land folds over, in a group for each of its shapes, from the finest to the plainest. */
	struct FSorted
	{
		static constexpr int32 Levels = 4; // three of the model, and the plain cones for far off
		int32 Last = Levels - 2; // the plainest in use here. The cones are only used where far land stays far
		TWeakObjectPtr<UInstancedStaticMeshComponent> Groups[Levels]; // Pieces keeps them
		TArray<FTransform> Places;
		TArray<uint8> Level; // of each place
		double Size = 0.0; // of the model, from its middle, cm
	};
	TArray<FSorted> Sorted;
	TArray<FVector> SortedFar; // where each camera was when it was last seen to which trees are far off
	TUniquePtr<board::Scenery> Around;
	board::ShadeMap Map;
	board::Beckon Beckon;
	board::Daylight Day = board::daylights[0];
	double Hours = 0.0;
	double AskedHours = -1.0; // by a mission
	float LightWait = 0.0f;
	bool bDayGoesBy = false;
	int32 LightLevel = 0;	// the constructor sets the sun up for the first one
	bool bShadeOld = false; // the shade map was made for another level
	FVector EyeWas = FVector::ZeroVector, EyeSpeed = FVector::ZeroVector; // metres
	float ChairWait = 0.0f;
	bool bIndoors = false;
	double SnowClock = 0.0; // of the falling snow, which stands still where time does
	double LiftSeconds = 0.0, LiftClock = 0.0;
	bool bLiftRide = false;

	UPROPERTY() TArray<TObjectPtr<USceneComponent>> Pieces;
	UPROPERTY() TArray<TObjectPtr<UStaticMesh>> Shapes; // made once, in the order of board::Scenery::Kind
	UPROPERTY() TObjectPtr<ASnowCover> Snow;
	UPROPERTY() TObjectPtr<UDirectionalLightComponent> Sun;
	UPROPERTY() TObjectPtr<USkyLightComponent> Sky;
	UPROPERTY() TObjectPtr<UPostProcessComponent> Screen;
	UPROPERTY() TObjectPtr<UProceduralMeshComponent> Flakes;
	bool bBent = false;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> Ink;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> Falling;
	UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> Chairs;
	UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> FarChairs; // the same lift, further off
	UPROPERTY() TObjectPtr<UStaticMesh> FarChair;
	UPROPERTY() TArray<TObjectPtr<UStaticMesh>> FarTrees; // by TreePlace::kind
	UPROPERTY() TArray<TObjectPtr<UStaticMesh>> FarSights; // by Sight::Kind. None where the near shape does for both
	UPROPERTY() TArray<TObjectPtr<UStaticMesh>> CabinShapes; // the room, the outside, the boards beside the door and the stone, made when first needed
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> CabinParts; // of this course, in the same order, or none
	UPROPERTY() TObjectPtr<UProceduralMeshComponent> Stand;
	UPROPERTY() TArray<TObjectPtr<UTexture2D>> StandPictures;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> GemPaint;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> StandPaint;
	UPROPERTY() TArray<TObjectPtr<UStaticMesh>> Strings; // of lights, one for each kind of tree, made when first needed
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> Bulbs;
	UPROPERTY() TObjectPtr<UTexture2D> Shade;
	/** Puts the stand-in of this number where the tree at X, Y (metres) is. False if that is no tree with branches. */
	bool PlaceThinned(const board::Course& Course, int32 Index, double X, double Y);
	UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> Thinned[4]; // stand in for the trees that hide the rider
	FVector2D ThinnedAt[4] = {};						 // metres
};
