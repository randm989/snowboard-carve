#include "QuickMesh.h"

#include "DynamicMeshBuilder.h"
#include "LocalVertexFactory.h"
#include "MaterialDomain.h"
#include "Materials/Material.h"
#include "Materials/MaterialRenderProxy.h"
#include "PrimitiveSceneProxy.h"
#include "RenderingThread.h"
#include "SceneInterface.h"
#include "SceneManagement.h"
#include "StaticMeshResources.h"

void FQuickCorners::SetNum(int32 Count)
{
	Points.SetNumUninitialized(Count, EAllowShrinking::No);
	Facings.SetNumUninitialized(Count, EAllowShrinking::No);
	Spots.SetNumUninitialized(Count, EAllowShrinking::No);
	Colors.SetNumUninitialized(Count, EAllowShrinking::No);
}

/** What the renderer keeps of a UQuickMesh. */
class FQuickMeshProxy final : public FPrimitiveSceneProxy
{
public:
	explicit FQuickMeshProxy(const UQuickMesh& Component)
		: FPrimitiveSceneProxy(&Component), Factory(GetScene().GetFeatureLevel(), "FQuickMeshProxy"), Shown(Component.Shown), Room(Component.Room), UnitCorners(Component.UnitCorners), UnitJoins(Component.UnitJoins)
	{
		const UMaterialInterface* Picked = Component.GetMaterial(0);
		Material = Picked ? Picked : UMaterial::GetDefaultMaterial(MD_Surface);
		Relevance = Material->GetRelevance_Concurrent(GetScene().GetShaderPlatform());
	}

	virtual ~FQuickMeshProxy() override
	{
		Buffers.PositionVertexBuffer.ReleaseResource();
		Buffers.StaticMeshVertexBuffer.ReleaseResource();
		Buffers.ColorVertexBuffer.ReleaseResource();
		Indices.ReleaseResource();
		Factory.ReleaseResource();
	}

	virtual void CreateRenderThreadResources(FRHICommandListBase& RHICmdList) override
	{
		Buffers.PositionVertexBuffer.Init(Room);
		Buffers.StaticMeshVertexBuffer.SetUseFullPrecisionUVs(true);
		Buffers.StaticMeshVertexBuffer.Init(Room, 1);
		Buffers.ColorVertexBuffer.Init(Room);
		Indices.Indices.Reserve(Room / UnitCorners * UnitJoins.Num());
		for (int32 First = 0; First + UnitCorners <= Room; First += UnitCorners)
		{
			for (const uint32 Join : UnitJoins)
			{
				Indices.Indices.Add(static_cast<uint32>(First) + Join);
			}
		}
		Buffers.PositionVertexBuffer.InitResource(RHICmdList);
		Buffers.StaticMeshVertexBuffer.InitResource(RHICmdList);
		Buffers.ColorVertexBuffer.InitResource(RHICmdList);
		Indices.InitResource(RHICmdList);
		FLocalVertexFactory::FDataType Data;
		Buffers.PositionVertexBuffer.BindPositionVertexBuffer(&Factory, Data);
		Buffers.StaticMeshVertexBuffer.BindTangentVertexBuffer(&Factory, Data);
		Buffers.StaticMeshVertexBuffer.BindPackedTexCoordVertexBuffer(&Factory, Data);
		Buffers.StaticMeshVertexBuffer.BindLightMapVertexBuffer(&Factory, Data, 0);
		Buffers.ColorVertexBuffer.BindColorVertexBuffer(&Factory, Data);
		Factory.SetData(RHICmdList, Data);
		Factory.InitResource(RHICmdList);
		if (Shown)
		{
			Copy(RHICmdList, *Shown);
			Shown.Reset();
		}
	}

	void Copy(FRHICommandListBase& RHICmdList, const FQuickCorners& Corners)
	{
		TRACE_CPUPROFILER_EVENT_SCOPE(HeelsideCopyCorners);
		check(IsInRenderingThread());
		Count = FMath::Min(Corners.Points.Num(), Room);
		if (Count == 0)
		{
			return;
		}
		const auto Put = [&](FRHIBuffer* To, const void* From, uint32 Bytes)
		{
			FMemory::Memcpy(RHICmdList.LockBuffer(To, 0, Bytes, RLM_WriteOnly), From, Bytes);
			RHICmdList.UnlockBuffer(To);
		};
		Put(Buffers.PositionVertexBuffer.VertexBufferRHI, Corners.Points.GetData(), Count * sizeof(FVector3f));
		Put(Buffers.StaticMeshVertexBuffer.TangentsVertexBuffer.VertexBufferRHI, Corners.Facings.GetData(), Count * sizeof(FQuickCorners::FFacing));
		Put(Buffers.StaticMeshVertexBuffer.TexCoordVertexBuffer.VertexBufferRHI, Corners.Spots.GetData(), Count * sizeof(FVector2f));
		Put(Buffers.ColorVertexBuffer.VertexBufferRHI, Corners.Colors.GetData(), Count * sizeof(FColor));
	}

	virtual void GetDynamicMeshElements(const TArray<const FSceneView*>& Views, const FSceneViewFamily& Family, uint32 Visible, FMeshElementCollector& Collector) const override
	{
		if (Count < UnitCorners)
		{
			return;
		}
		for (int32 View = 0; View < Views.Num(); ++View)
		{
			if (!(Visible & (1u << View)))
			{
				continue;
			}
			FMeshBatch& Batch = Collector.AllocateMesh();
			Batch.VertexFactory = &Factory;
			Batch.MaterialRenderProxy = Material->GetRenderProxy();
			Batch.ReverseCulling = IsLocalToWorldDeterminantNegative();
			Batch.Type = PT_TriangleList;
			Batch.DepthPriorityGroup = SDPG_World;
			Batch.bCanApplyViewModeOverrides = false;
			FMeshBatchElement& Element = Batch.Elements[0];
			Element.IndexBuffer = &Indices;
			Element.FirstIndex = 0;
			Element.NumPrimitives = static_cast<uint32>(Count / UnitCorners * UnitJoins.Num() / 3);
			Element.MinVertexIndex = 0;
			Element.MaxVertexIndex = static_cast<uint32>(Count - 1);
			Collector.AddMesh(View, Batch);
		}
	}

	virtual FPrimitiveViewRelevance GetViewRelevance(const FSceneView* View) const override
	{
		FPrimitiveViewRelevance Result;
		Result.bDrawRelevance = IsShown(View);
		Result.bShadowRelevance = IsShadowCast(View);
		Result.bDynamicRelevance = true;
		Result.bRenderInMainPass = ShouldRenderInMainPass();
		Result.bUsesLightingChannels = GetLightingChannelMask() != GetDefaultLightingChannelMask();
		Result.bRenderCustomDepth = ShouldRenderCustomDepth();
		Relevance.SetPrimitiveViewRelevance(Result);
		Result.bVelocityRelevance = DrawsVelocity() && Result.bOpaque && Result.bRenderInMainPass;
		return Result;
	}

	virtual bool CanBeOccluded() const override { return !Relevance.bDisableDepthTest; }
	virtual uint32 GetMemoryFootprint() const override { return static_cast<uint32>(sizeof(*this) + GetAllocatedSize()); }
	virtual SIZE_T GetTypeHash() const override
	{
		static size_t Unique;
		return reinterpret_cast<size_t>(&Unique);
	}

private:
	const UMaterialInterface* Material = nullptr;
	FMaterialRelevance Relevance;
	FStaticMeshVertexBuffers Buffers;
	FDynamicMeshIndexBuffer32 Indices;
	FLocalVertexFactory Factory;
	TSharedPtr<FQuickCorners> Shown; // to start with
	int32 Room, UnitCorners, Count = 0;
	TArray<uint32> UnitJoins;
};

void UQuickMesh::SetUnit(int32 InCorners, TArray<uint32>&& InJoins)
{
	UnitCorners = InCorners;
	UnitJoins = MoveTemp(InJoins);
	MarkRenderStateDirty();
}

TSharedRef<FQuickCorners> UQuickMesh::Borrow(int32 Count)
{
	for (const TSharedRef<FQuickCorners>& Each : Lent)
	{
		if (Each.IsUnique())
		{
			Each->SetNum(Count);
			return Each;
		}
	}
	const TSharedRef<FQuickCorners>& New = Lent.Add_GetRef(MakeShared<FQuickCorners>());
	New->SetNum(Count);
	return New;
}

void UQuickMesh::Send(const TSharedRef<FQuickCorners>& Corners)
{
	const int32 Count = Corners->Points.Num();
	SetVisibility(Count > 0);
	if (Count == 0)
	{
		return;
	}
	Shown = Corners;
	Box = FBox3f(Corners->Points.GetData(), Count);
	UpdateBounds();
	if (Count > Room)
	{
		Room = FMath::DivideAndRoundUp(Count + Count / 2, UnitCorners * 1024) * UnitCorners * 1024;
		MarkRenderStateDirty(); // its buffers are made anew with what is shown now
		return;
	}
	MarkRenderTransformDirty(); // for the bounds
	if (SceneProxy && !IsRenderStateDirty())
	{
		ENQUEUE_RENDER_COMMAND(HeelsideQuickMesh)([Proxy = static_cast<FQuickMeshProxy*>(SceneProxy), Corners](FRHICommandListImmediate& RHICmdList)
		{
			Proxy->Copy(RHICmdList, *Corners);
		});
	}
}

FPrimitiveSceneProxy* UQuickMesh::CreateSceneProxy()
{
	return Shown && Room > 0 ? new FQuickMeshProxy(*this) : nullptr;
}

FBoxSphereBounds UQuickMesh::CalcBounds(const FTransform& LocalToWorld) const
{
	return (Box.IsValid ? FBoxSphereBounds(FBox(Box)) : FBoxSphereBounds(ForceInit)).TransformBy(LocalToWorld);
}
