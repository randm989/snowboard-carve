#pragma once

#include "Components/MeshComponent.h"
#include "CoreMinimal.h"
#include "PackedNormal.h"
#include "QuickMesh.generated.h"

/** The corners of a UQuickMesh, laid out as the graphics card reads them, so that they only have to be copied. */
struct FQuickCorners
{
	struct FFacing
	{
		FPackedNormal Along, Out;
	};
	TArray<FVector3f> Points; // centimetres
	TArray<FFacing> Facings;
	TArray<FVector2f> Spots;
	TArray<FColor> Colors;

	void SetNum(int32 Count);
	void Set(int32 Index, const FVector3f& Point, const FVector3f& Normal, FColor Color, const FVector2f& Spot = FVector2f::ZeroVector)
	{
		Points[Index] = Point;
		Facings[Index] = {FPackedNormal(FVector3f(1.0f, 0.0f, 0.0f)), FPackedNormal(FVector4f(Normal, 1.0f))};
		Spots[Index] = Spot;
		Colors[Index] = Color;
	}
};

/**
 * A mesh that is made afresh in every picture, as the other riders, their tracks and flying snow are. Unreal's own
 * UProceduralMeshComponent goes through such a mesh corner by corner on the thread that draws, which took more than half of a
 * picture's time there. This one copies it in one go.
 *
 * It consists of units that all join their corners the same way: triangles, squares or strips. It is drawn in one piece
 * with the material in slot 0.
 */
UCLASS()
class UQuickMesh : public UMeshComponent
{
	GENERATED_BODY()

public:
	/** How many corners a unit has, and the triangles between them. Call it before the first Send. */
	void SetUnit(int32 InCorners, TArray<uint32>&& InJoins);

	/** An empty set to fill, one that the renderer has finished with if there is any. */
	TSharedRef<FQuickCorners> Borrow(int32 Count);
	/** Shows these from now on, and nothing if there are none. Don't change them afterwards. */
	void Send(const TSharedRef<FQuickCorners>& Corners);

	virtual FPrimitiveSceneProxy* CreateSceneProxy() override;
	virtual int32 GetNumMaterials() const override { return 1; }
	virtual FBoxSphereBounds CalcBounds(const FTransform& LocalToWorld) const override;

private:
	friend class FQuickMeshProxy;

	int32 UnitCorners = 3;
	TArray<uint32> UnitJoins = {0, 1, 2};
	int32 Room = 0; // corners that the buffers on the graphics card can hold
	TSharedPtr<FQuickCorners> Shown;
	TArray<TSharedRef<FQuickCorners>> Lent;
	FBox3f Box{ForceInit};
};
