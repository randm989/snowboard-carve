#include "ShapeMesh.h"

#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"
#include "MeshDescription.h"
#include "StaticMeshAttributes.h"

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
