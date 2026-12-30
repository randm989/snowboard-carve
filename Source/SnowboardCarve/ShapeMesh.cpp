#include "ShapeMesh.h"

#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"
#include "MeshDescription.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Models.h"
#include "StaticMeshAttributes.h"
#include "TreeLights.h"

namespace
{
	UStaticMesh* FinishMesh(UObject* Outer, const FMeshDescription& Description, UMaterialInterface* Material)
	{
		UStaticMesh* Mesh = NewObject<UStaticMesh>(Outer);
		FStaticMaterial Slot(Material, TEXT("Ink"));
		Slot.UVChannelData = FMeshUVChannelInfo(1.0f); // a packaged game complains without it
		Mesh->GetStaticMaterials().Add(Slot);
		UStaticMesh::FBuildMeshDescriptionsParams Params;
		Params.bFastBuild = true; // the only way outside the editor
		Params.bBuildSimpleCollision = false;
		Params.bCommitMeshDescription = false;
		Mesh->BuildFromMeshDescriptions({&Description}, Params);
		return Mesh;
	}
}

void GiveModels()
{
	static bool bGiven = false;
	if (bGiven)
	{
		return;
	}
	bGiven = true;
	for (int32 Index = 0; Index < board::Models::count; ++Index)
	{
		const FString File = FPaths::Combine(FPaths::ProjectDir(), TEXT("BoardSim/data/private"), UTF8_TO_TCHAR(board::Models::files[Index]));
		TArray<uint8> Data;
		if (FFileHelper::LoadFileToArray(Data, *File, FILEREAD_Silent) && !board::Models::give(Index, Data.GetData(), static_cast<size_t>(Data.Num())))
		{
			UE_LOG(LogTemp, Warning, TEXT("Could not use %s. The plain one stands in its place."), *File);
		}
	}
}

UStaticMesh* MakeShapeMesh(UObject* Outer, const board::Shape& Shape, UMaterialInterface* Material)
{
	FMeshDescription Description;
	FStaticMeshAttributes Attributes(Description);
	Attributes.Register();
	const FPolygonGroupID Group = Description.CreatePolygonGroup();
	Attributes.GetPolygonGroupMaterialSlotNames()[Group] = TEXT("Ink");
	TArray<FVertexInstanceID> Corners;
	for (const board::Shape::Vertex& Vertex : Shape.vertices)
	{
		const FVertexID Point = Description.CreateVertex();
		Attributes.GetVertexPositions()[Point] = FVector3f(Vertex.x, Vertex.y, Vertex.z) * 100.0f;
		const FVertexInstanceID Corner = Description.CreateVertexInstance(Point);
		Attributes.GetVertexInstanceNormals()[Corner] = FVector3f(Vertex.nx, Vertex.ny, Vertex.nz);
		const uint8 Tone = static_cast<uint8>(FMath::RoundToInt32(255.0f * FMath::Clamp(Vertex.tone, 0.0f, 1.0f)));
		// The build turns colours back into sRGB bytes, so this arrives in the material as Tone.
		Attributes.GetVertexInstanceColors()[Corner] = FVector4f(FLinearColor::FromSRGBColor(FColor(Tone, Tone, Tone)));
		Corners.Add(Corner);
	}
	for (size_t Index = 0; Index + 2 < Shape.indices.size(); Index += 3)
	{
		const FVertexInstanceID Triangle[] = {Corners[Shape.indices[Index]], Corners[Shape.indices[Index + 1]], Corners[Shape.indices[Index + 2]]};
		Description.CreateTriangle(Group, Triangle);
	}
	return FinishMesh(Outer, Description, Material);
}

UStaticMesh* MakeRibbonMesh(UObject* Outer, const std::vector<std::vector<board::Vec3>>& Lines, UMaterialInterface* Material)
{
	FMeshDescription Description;
	FStaticMeshAttributes Attributes(Description);
	Attributes.Register();
	Attributes.GetVertexInstanceUVs().SetNumChannels(2);
	const FPolygonGroupID Group = Description.CreatePolygonGroup();
	Attributes.GetPolygonGroupMaterialSlotNames()[Group] = TEXT("Ink");
	for (const std::vector<board::Vec3>& Line : Lines)
	{
		FVertexInstanceID Before[2];
		bool bFirst = true;
		for (const board::Vec3& Place : Line)
		{
			FVertexInstanceID Now[2];
			for (int32 Side = 0; Side < 2; ++Side)
			{
				const float Across = Side ? 1.0f : -1.0f;
				const FVertexID Point = Description.CreateVertex();
				Attributes.GetVertexPositions()[Point] = FVector3f(FVector(Place.x, Place.y, Place.z) * 100.0 - RibbonFoot) + FVector3f(0.0f, Across, 0.0f); // 2 cm wide, as a strip without a width could be thrown away
				Now[Side] = Description.CreateVertexInstance(Point);
				Attributes.GetVertexInstanceNormals()[Now[Side]] = FVector3f(0.0f, 0.0f, 1.0f);
				Attributes.GetVertexInstanceUVs().Set(Now[Side], 0, FVector2f(Across, 0.0f));
				Attributes.GetVertexInstanceUVs().Set(Now[Side], 1, FVector2f(static_cast<float>(board::TreeLights::ribbonNumber), 0.0f));
			}
			if (!bFirst)
			{
				const FVertexInstanceID First[] = {Before[0], Before[1], Now[0]}, Second[] = {Before[1], Now[1], Now[0]};
				Description.CreateTriangle(Group, First);
				Description.CreateTriangle(Group, Second);
			}
			bFirst = false;
			Before[0] = Now[0];
			Before[1] = Now[1];
		}
	}
	return FinishMesh(Outer, Description, Material);
}

UStaticMesh* MakeBulbMesh(UObject* Outer, int32 TreeKind, UMaterialInterface* Material)
{
	FMeshDescription Description;
	FStaticMeshAttributes Attributes(Description);
	Attributes.Register();
	Attributes.GetVertexInstanceUVs().SetNumChannels(2);
	const FPolygonGroupID Group = Description.CreatePolygonGroup();
	Attributes.GetPolygonGroupMaterialSlotNames()[Group] = TEXT("Ink");
	for (int32 Number = 0; Number < board::TreeLights::count(TreeKind); ++Number)
	{
		const board::BulbSpot& Spot = board::TreeLights::spots(TreeKind)[Number];
		FVertexInstanceID Corners[4];
		for (int32 Index = 0; Index < 4; ++Index)
		{
			const FVector2f Corner(Index & 1 ? 1.0f : -1.0f, Index & 2 ? 1.0f : -1.0f);
			const FVertexID Point = Description.CreateVertex();
			Attributes.GetVertexPositions()[Point] = FVector3f(Spot.x, Spot.y + Corner.X, Spot.z + Corner.Y); // 2 cm wide, as a square without a size could be thrown away
			Corners[Index] = Description.CreateVertexInstance(Point);
			Attributes.GetVertexInstanceNormals()[Corners[Index]] = FVector3f(-1.0f, 0.0f, 0.0f);
			Attributes.GetVertexInstanceUVs().Set(Corners[Index], 0, Corner);
			Attributes.GetVertexInstanceUVs().Set(Corners[Index], 1, FVector2f(Number, 0.0f));
		}
		const FVertexInstanceID First[] = {Corners[0], Corners[1], Corners[2]}, Second[] = {Corners[1], Corners[3], Corners[2]};
		Description.CreateTriangle(Group, First);
		Description.CreateTriangle(Group, Second);
	}
	return FinishMesh(Outer, Description, Material);
}
