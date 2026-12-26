#include "SceneryActor.h"

#include "Camera/PlayerCameraManager.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PostProcessComponent.h"
#include "Components/SkyLightComponent.h"
#include "DayClock.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "Engine/TextureCube.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/GameplayStatics.h"
#include "LightLevel.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialParameterCollection.h"
#include "Materials/MaterialParameterCollectionInstance.h"
#include "Misc/CommandLine.h"
#include "Misc/DateTime.h"
#include "Misc/Parse.h"
#include "ProceduralMeshComponent.h"
#include "RideLook.h"
#include "Scarves.h"
#include "ShapeMesh.h"
#include "SnowCover.h"
#include "TreeLights.h"

namespace
{
	// What a sky of strength 1 makes of a white surface, as measured in the Check view of M_Ink.
	constexpr float SkyOnWhite = 0.405f;
	constexpr int32 FlakeCount = 4000;
	constexpr float ChairStep = 1.0f / 12.0f; // the lift moves on twos, like the trailer

	FVector ToWorld(double X, double Y, double Z) { return FVector(X, Y, Z) * 100.0; }

	FTransform ToTransform(const board::Placement& Place)
	{
		return FTransform(FRotator(FMath::RadiansToDegrees(Place.tilt), FMath::RadiansToDegrees(Place.yaw), 0.0), ToWorld(Place.x, Place.y, Place.z), FVector(Place.scale));
	}

	/** Changes one of the engine's own settings. An empty value puts back what it was before the first change, and does nothing if there was none. */
	void Turn(const TCHAR* Name, const FString& Value)
	{
		static TMap<FString, FString> Before;
		const FString* Was = Before.Find(Name);
		if (Value.IsEmpty() && !Was)
		{
			return;
		}
		IConsoleVariable* Variable = IConsoleManager::Get().FindConsoleVariable(Name);
		if (!Variable)
		{
			UE_LOG(LogTemp, Warning, TEXT("This engine has no %s. The light goes without it."), Name);
			return;
		}
		if (!Was)
		{
			Was = &Before.Add(Name, Variable->GetString());
		}
		const FString To = Value.IsEmpty() ? *Was : Value;
		Variable->Set(*To, ECVF_SetByCode); // anything less loses to Config/DefaultEngine.ini
	}
}

AScenery::AScenery()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PostUpdateWork; // after the camera has moved
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));

	// The ink pass only needs light and shade, so sun and sky are white. Together they bring bare
	// snow to 0.8, which it reads as paper; the Check setting of M_Ink shows that number.
	Sun = CreateDefaultSubobject<UDirectionalLightComponent>(TEXT("Sun"));
	Sun->SetupAttachment(RootComponent);
	Sun->SetMobility(EComponentMobility::Movable);
	// Live shadow maps, used when virtual ones are off. Only the rider and features near them need one.
	// These are the first of board::lightLevels; SetLevel changes them.
	Sun->SetDynamicShadowDistanceMovableLight(6000.0f);
	Sun->SetDynamicShadowCascades(2);
	Sun->SetCascadeDistributionExponent(2.5f);

	Sky = CreateDefaultSubobject<USkyLightComponent>(TEXT("Sky"));
	Sky->SetupAttachment(RootComponent);
	Sky->SetMobility(EComponentMobility::Movable);
	Sky->SourceType = SLS_SpecifiedCubemap;
	Sky->bLowerHemisphereIsBlack = false;

	Screen = CreateDefaultSubobject<UPostProcessComponent>(TEXT("Screen"));
	Screen->SetupAttachment(RootComponent);
	Screen->bUnbound = true;

	Flakes = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("Flakes"));
	Flakes->SetupAttachment(RootComponent);
	Flakes->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Flakes->SetCastShadow(false);
	Flakes->ComponentTags.Add(TEXT("flakes")); // these say what is what to RideMeasure.h
}

void AScenery::BeginPlay()
{
	Super::BeginPlay();
	Sky->SetCubemap(LoadObject<UTextureCube>(nullptr, TEXT("/Engine/EngineResources/GrayTextureCube.GrayTextureCube")));

	const URideLook* Look = GetDefault<URideLook>();
	if (UMaterialInterface* Base = Look->PostProcess.LoadSynchronous())
	{
		Ink = UMaterialInstanceDynamic::Create(Base, this);
		// -inkcheck shows the lit picture before it is inked, for setting the light.
		Ink->SetScalarParameterValue(TEXT("Check"), FParse::Param(FCommandLine::Get(), TEXT("inkcheck")) ? 1.0f : 0.0f);
		Screen->Settings.AddBlendable(Ink, 1.0f);
	}
	if (UMaterialInterface* Base = Look->Flakes.LoadSynchronous())
	{
		Falling = UMaterialInstanceDynamic::Create(Base, this);
	}

	// One square a flake. The material moves each to its place from the number in its second UV, so
	// the corners here only give the mesh a size: the box the flakes stay in.
	TArray<FVector> Points, Normals;
	TArray<FVector2D> Corners, Numbers;
	TArray<int32> Triangles;
	for (int32 Index = 0; Index < FlakeCount; ++Index)
	{
		const int32 First = Points.Num();
		for (int32 Corner = 0; Corner < 4; ++Corner)
		{
			const double U = Corner & 1, V = Corner >> 1;
			Points.Add(FVector(U * 2.0 - 1.0, V * 2.0 - 1.0, U * 2.0 - 1.0) * 1500.0);
			Normals.Add(FVector::UpVector);
			Corners.Add(FVector2D(U * 2.0 - 1.0, V * 2.0 - 1.0));
			Numbers.Add(FVector2D(Index, static_cast<double>(Index) / FlakeCount));
		}
		Triangles.Append({First, First + 1, First + 2, First + 1, First + 3, First + 2});
	}
	const TArray<FVector2D> None;
	Flakes->CreateMeshSection(0, Points, Triangles, Normals, Corners, Numbers, None, None, TArray<FColor>(), TArray<FProcMeshTangent>(), false);
	Flakes->SetMaterial(0, Falling);
	Flakes->SetVisibility(false);
}

void AScenery::Build(const board::Course& Course, ASnowCover* InSnow)
{
	Snow = InSnow;
	Chairs = FarChairs = nullptr;
	for (USceneComponent* Piece : Pieces)
	{
		Piece->DestroyComponent();
	}
	Pieces.Reset();
	GiveModels();
	Around = MakeUnique<board::Scenery>(Course);
	ThinnedAt = FVector2D(UE_BIG_NUMBER, 0.0);
	AddShapes(Course.mountain != nullptr); // it has no shade map, so what stands there casts live shadows
	if (!Course.mountain) // which brings its own
	{
		AddSurface(Around->landMesh, Snow->GetBroadMaterial());
		AddTrees(Course);
	}
	HangLights(Course);
	Snow->SetSteps(board::lightLevels[LightLevel].snowSteps);
	int32 Number = board::lightFor(Course.id);
	const bool bAsked = FParse::Value(FCommandLine::Get(), TEXT("light="), Number); // 0 to 3, to look at one everywhere
	SetDaylight(Number);
	bDayGoesBy = Course.mountain != nullptr && !bAsked;
	LightWait = 0.0f;
	PassTime(0.0f);
}

void AScenery::PassTime(float DeltaSeconds)
{
	if (!FParse::Value(FCommandLine::Get(), TEXT("hours="), Hours))
	{
		Hours = AskedHours >= 0.0 ? AskedHours : board::hoursAt((FDateTime::UtcNow() - FDateTime(1970, 1, 1)).GetTotalSeconds());
	}
	LightWait -= DeltaSeconds;
	if (bDayGoesBy && LightWait <= 0.0f)
	{
		LightWait = 0.2f; // in which the sun moves by a few hundredths of a degree
		Shine(board::daylightAt(Hours));
	}
}

void AScenery::HoldHours(double InHours)
{
	AskedHours = InHours;
	bDayGoesBy = true;
	LightWait = 0.0f;
	PassTime(0.0f);
	bShadeOld = true;
}

void AScenery::SetDaylight(int32 Number)
{
	bDayGoesBy = false;
	Shine(board::daylights[FMath::Clamp(Number, 0, board::daylightCount - 1)]);
	SendShade();
}

void AScenery::Shine(const board::Daylight& To)
{
	Day = To;
	const board::Vec3 Way = Day.toSun(), Seen = Day.paintedSun();
	const FVector ToSun(Way.x, Way.y, Way.z);
	Sun->SetWorldRotation((-ToSun).Rotation());
	Sun->SetIntensity(static_cast<float>(Day.facing() * UE_DOUBLE_PI)); // a matte surface gives back a pi-th
	Sun->SetCastShadows(Day.sun > 0.05); // by night they can't be seen, and they cost the most
	Sky->SetIntensity(static_cast<float>(Day.sky() / SkyOnWhite));
	if (Snow)
	{
		Snow->SetLight(ToSun * Day.facing(), static_cast<float>(Day.sky()));
	}
	if (Ink)
	{
		Ink->SetVectorParameterValue(TEXT("ToSun"), FLinearColor(FVector(Seen.x, Seen.y, Seen.z)));
		Ink->SetScalarParameterValue(TEXT("Night"), static_cast<float>(Day.night));
		Ink->SetScalarParameterValue(TEXT("Mist"), static_cast<float>(Around ? Around->mist(Day.mist) : Day.mist));
		Ink->SetScalarParameterValue(TEXT("Turned"), static_cast<float>(Around ? Around->turned() : 0.0));
		Ink->SetScalarParameterValue(TEXT("Fall"), static_cast<float>(Around ? Around->fall() : 0.15));
		Ink->SetScalarParameterValue(TEXT("Wash"), static_cast<float>(Day.wash));
	}
	if (Bulbs)
	{
		Bulbs->SetScalarParameterValue(TEXT("Wash"), static_cast<float>(Day.wash));
		Bulbs->SetScalarParameterValue(TEXT("Night"), static_cast<float>(Day.night));
	}
	if (Falling)
	{
		Falling->SetScalarParameterValue(TEXT("Snowfall"), static_cast<float>(Day.snowfall));
	}
	Flakes->SetVisibility(Falling && Day.snowfall > 0.0);
}

void AScenery::SetLevel(int32 Number)
{
	Number = FMath::Clamp(Number, 0, board::lightLevelCount - 1);
	if (Number == LightLevel)
	{
		return; // on a laptop always, so nothing below is touched there
	}
	LightLevel = Number;
	const board::LightLevel& To = board::lightLevels[Number];
	const board::LightLevel& First = board::lightLevels[0];
	Sun->SetDynamicShadowDistanceMovableLight(static_cast<float>(To.shadowReach * 100.0));
	Sun->SetDynamicShadowCascades(To.cascades);
	Turn(TEXT("r.Shadow.MaxCSMResolution"), To.shadowTexels > 0 ? FString::FromInt(To.shadowTexels) : FString());
	Turn(TEXT("r.ScreenPercentage"), To.screenPercentage != First.screenPercentage ? FString::SanitizeFloat(To.screenPercentage) : FString());
	Turn(TEXT("r.Shadow.Virtual.Enable"), To.virtualShadows ? FString(TEXT("1")) : FString());
	if (Snow)
	{
		Snow->SetSteps(To.snowSteps);
	}
	bShadeOld = true; // made again in Tick, unless a new course does it first
}

/** The standing shadows, as a texture with its smaller sizes, so that far ones do not shimmer. */
void AScenery::SendShade()
{
	if (!Around || !Snow)
	{
		return;
	}
	bShadeOld = false;
	Map = Around->shadows(Day, 110.0, board::lightLevels[LightLevel].shadeCell);
	int32 Wide = Map.columns, High = Map.rows;
	Shade = UTexture2D::CreateTransient(Wide, High, PF_G8);
	Shade->SRGB = false;
	Shade->Filter = TF_Trilinear;
	Shade->AddressX = Shade->AddressY = TA_Clamp;
	Shade->NeverStream = true;
	TArray<uint8> Level(Map.light.data(), static_cast<int32>(Map.light.size()));
	FTexturePlatformData* Data = Shade->GetPlatformData();
	const auto Fill = [&Level](FTexture2DMipMap& Mip)
	{
		Mip.BulkData.Lock(LOCK_READ_WRITE);
		FMemory::Memcpy(Mip.BulkData.Realloc(Level.Num()), Level.GetData(), Level.Num());
		Mip.BulkData.Unlock();
	};
	Fill(Data->Mips[0]);
	while (Wide > 1 || High > 1)
	{
		const int32 W = FMath::Max(1, Wide / 2), H = FMath::Max(1, High / 2);
		TArray<uint8> Half;
		Half.SetNumUninitialized(W * H);
		for (int32 J = 0; J < H; ++J)
		{
			for (int32 I = 0; I < W; ++I)
			{
				const int32 I0 = FMath::Min(I * 2, Wide - 1), I1 = FMath::Min(I * 2 + 1, Wide - 1), J0 = FMath::Min(J * 2, High - 1) * Wide, J1 = FMath::Min(J * 2 + 1, High - 1) * Wide;
				Half[J * W + I] = static_cast<uint8>((Level[J0 + I0] + Level[J0 + I1] + Level[J1 + I0] + Level[J1 + I1] + 2) / 4);
			}
		}
		Level = MoveTemp(Half);
		Wide = W;
		High = H;
		FTexture2DMipMap* Mip = new FTexture2DMipMap(Wide, High, 1);
		Data->Mips.Add(Mip);
		Fill(*Mip);
	}
	Shade->UpdateResource();
	Snow->SetShade(Shade, FVector2D(Map.x0, Map.y0), FVector2D(1.0 / (Map.columns * Map.cell), 1.0 / (Map.rows * Map.cell)));
}

void AScenery::ShadeRider(UMeshComponent* Figure, const FVector& At, int32 Scarf) const
{
	UMaterialInstanceDynamic* Coat = Cast<UMaterialInstanceDynamic>(Figure->GetMaterial(0));
	if (!Coat && Figure->GetMaterial(0))
	{
		Coat = Figure->CreateDynamicMaterialInstance(0);
	}
	if (Coat)
	{
		// The board, the clothes, the scarf and the rest are separate slots of the same paint.
		for (int32 Slot = 1; Slot < Figure->GetNumMaterials(); ++Slot)
		{
			if (Figure->GetMaterial(Slot) != Coat)
			{
				Figure->SetMaterial(Slot, Coat);
			}
		}
		Coat->SetScalarParameterValue(TEXT("Sunlit"), static_cast<float>(Day.onRider(Map.at(At.X, At.Y))));
		const float* Dye = scarf::of(Scarf).worn;
		Coat->SetVectorParameterValue(TEXT("Scarf"), FLinearColor(Dye[0], Dye[1], Dye[2]));
		Coat->SetScalarParameterValue(TEXT("Dyed"), Scarf > 0 ? 1.0f : 0.0f); // the first is as it is painted
	}
}

void AScenery::ShowForMeasure(bool bShadows, bool bInk)
{
	Sun->SetCastShadows(bShadows && Day.sun > 0.05); // as in Shine
	Screen->bEnabled = bInk;
}

void AScenery::DrawEye(const board::Course& Course, const board::State& State, double DeltaSeconds)
{
	static const std::vector<board::Place> None;
	Beckon.update(Course.mountain ? Course.mountain->places : None, State.pos, State.vel, DeltaSeconds);
	if (Ink)
	{
		Ink->SetScalarParameterValue(TEXT("Beckon"), static_cast<float>(Beckon.strength));
		Ink->SetScalarParameterValue(TEXT("PlaceSize"), static_cast<float>(Beckon.radius));
	}
}

UInstancedStaticMeshComponent* AScenery::AddCopies(UStaticMesh* Mesh, const TArray<FTransform>& Places)
{
	// Not the hierarchical kind: that one changes the shape of a whole group of trees at once, whatever their distances.
	UInstancedStaticMeshComponent* Copies = NewObject<UInstancedStaticMeshComponent>(this);
	Copies->SetStaticMesh(Mesh);
	Copies->SetupAttachment(RootComponent);
	Copies->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Copies->SetCastShadow(false); // the shade map has it
	Copies->RegisterComponent();
	Copies->AddInstances(Places, false, true);
	Pieces.Add(Copies);
	return Copies;
}

UProceduralMeshComponent* AScenery::AddSurface(const board::Shape& Shape, UMaterialInterface* Material)
{
	TArray<FVector> Points, Normals;
	TArray<FColor> Colors;
	TArray<int32> Triangles;
	const bool bSnow = &Shape == &Around->landMesh;
	for (const board::Shape::Vertex& Vertex : Shape.vertices)
	{
		Points.Add(ToWorld(Vertex.x, Vertex.y, Vertex.z));
		Normals.Add(FVector(Vertex.nx, Vertex.ny, Vertex.nz));
		const uint8 Tone = static_cast<uint8>(255.0f * Vertex.tone);
		Colors.Add(bSnow ? FColor::Black : FColor(Tone, Tone, Tone)); // the snow material reads ice in red
	}
	Triangles.Reserve(static_cast<int32>(Shape.indices.size()));
	for (const unsigned Index : Shape.indices)
	{
		Triangles.Add(static_cast<int32>(Index));
	}
	UProceduralMeshComponent* Mesh = NewObject<UProceduralMeshComponent>(this);
	Mesh->SetupAttachment(RootComponent);
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mesh->SetCastShadow(false);
	Mesh->RegisterComponent();
	Mesh->CreateMeshSection(0, Points, Triangles, Normals, TArray<FVector2D>(), Colors, TArray<FProcMeshTangent>(), false);
	Mesh->SetMaterial(0, Material);
	Mesh->ComponentTags.Add(bSnow ? TEXT("land") : TEXT("props"));
	Pieces.Add(Mesh);
	return Mesh;
}

void AScenery::AddShapes(bool bLive)
{
	UMaterialInterface* Material = GetDefault<URideLook>()->Prop.LoadSynchronous();
	if (Shapes.IsEmpty())
	{
		for (const board::Shape& Shape : Around->shapes) // the same for every course
		{
			Shapes.Add(MakeShapeMesh(this, Shape, Material));
		}
	}
	for (int32 Kind = 0; Kind < board::Scenery::KindCount; ++Kind)
	{
		TArray<FTransform> Places;
		if (Kind == board::Scenery::Chair)
		{
			continue;
		}
		for (const board::Placement& Place : Around->placements[Kind])
		{
			Places.Add(ToTransform(Place));
		}
		if (!Places.IsEmpty())
		{
			UInstancedStaticMeshComponent* Copies = AddCopies(Shapes[Kind], Places);
			Copies->SetCastShadow(bLive);
			Copies->ComponentTags.Add(Kind == board::Scenery::WhiteTree ? TEXT("birches") : TEXT("props"));
			if (Kind == board::Scenery::WhiteTree)
			{
				Copies->SetCullDistances(30000, 32000); // the haze has nearly taken a birch there, and a long run has 1500
			}
		}
	}
	if (!Around->cable.vertices.empty())
	{
		AddSurface(Around->cable, Material);
	}
	if (Around->chairCount() == 0) // no lift
	{
		return;
	}

	if (!FarChair)
	{
		FarChair = MakeShapeMesh(this, board::Scenery::farChair(), Material);
	}
	const auto Hang = [this](UStaticMesh* Mesh)
	{
		UInstancedStaticMeshComponent* Group = NewObject<UInstancedStaticMeshComponent>(this);
		Group->SetStaticMesh(Mesh);
		Group->SetupAttachment(RootComponent);
		Group->SetMobility(EComponentMobility::Movable);
		Group->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Group->SetCastShadow(false);
		Group->ComponentTags.Add(TEXT("props"));
		Group->RegisterComponent();
		Pieces.Add(Group);
		return Group;
	};
	Chairs = Hang(Shapes[board::Scenery::Chair]);
	FarChairs = Hang(FarChair);
	MoveChairs();
}

void AScenery::MoveChairs()
{
	// The mountain has over 600 chairs, so only those near the camera are the good ones, and those out of sight are left out.
	constexpr double Near = 80.0, Seen = 900.0; // metres
	const APlayerCameraManager* Viewer = UGameplayStatics::GetPlayerCameraManager(this, 0);
	const FVector From = Viewer ? Viewer->GetCameraLocation() / 100.0 : FVector::ZeroVector;
	TArray<FTransform> Close, Away;
	LiftSeconds = LiftClock;
	for (int32 Index = 0; Index < Around->chairCount(); ++Index)
	{
		const board::Placement Place = Around->chairAt(Index, LiftSeconds);
		const double Distance = FMath::Sqrt(FMath::Square(Place.x - From.X) + FMath::Square(Place.y - From.Y));
		if (Distance < Seen)
		{
			(Distance < Near ? Close : Away).Add(ToTransform(Place));
		}
	}
	const auto Put = [](UInstancedStaticMeshComponent* Group, const TArray<FTransform>& Places)
	{
		if (Group->GetInstanceCount() != Places.Num())
		{
			Group->ClearInstances();
			Group->AddInstances(Places, false, true);
		}
		else if (!Places.IsEmpty())
		{
			Group->BatchUpdateInstancesTransforms(0, Places, true, true, true);
		}
	};
	Put(Chairs, Close);
	Put(FarChairs, Away);
}

void AScenery::AddTrees(const board::Course& Course)
{
	const TArray<TSoftObjectPtr<UStaticMesh>>& Kinds = GetDefault<URideLook>()->Trees;
	// Most trees in sight are hundreds of metres off, and even the simplest shape of a model has some 300 triangles. So each stands
	// there twice, as the model and as a few plain cones, and the graphics chip picks one by the tree's own distance. (A draw distance
	// for a whole group would count from the edge of the group, and both would show for hundreds of metres.) On land that folds a tree
	// can come close from any side, so there it is always the model.
	constexpr int32 Swap = 30000, Never = 1000000; // cm
	const bool bPlain = Course.fold.still() && !FParse::Param(FCommandLine::Get(), TEXT("fulltrees"));
	TArray<TArray<FTransform>> Places;
	Places.SetNum(Kinds.Num());
	for (const board::TreePlace& Tree : Around->trees)
	{
		if (Places.IsValidIndex(Tree.kind))
		{
			Places[Tree.kind].Emplace(FRotator(0.0, FMath::RadiansToDegrees(Tree.yaw), 0.0), ToWorld(Tree.x, Tree.y, Tree.z), FVector(Tree.scale));
		}
	}
	if (bPlain && FarTrees.IsEmpty())
	{
		for (int32 Kind = 0; Kind < board::Scenery::treeKinds; ++Kind)
		{
			FarTrees.Add(MakeShapeMesh(this, board::Scenery::farTree(Kind), GetDefault<URideLook>()->Prop.LoadSynchronous()));
		}
	}
	for (int32 Kind = 0; Kind < Kinds.Num(); ++Kind)
	{
		UStaticMesh* Mesh = Kinds[Kind].LoadSynchronous();
		if (!Mesh || Places[Kind].IsEmpty())
		{
			continue;
		}
		UInstancedStaticMeshComponent* Models = AddCopies(Mesh, Places[Kind]);
		Models->ComponentTags.Add(TEXT("trees"));
		if (bPlain && FarTrees.IsValidIndex(Kind))
		{
			Models->SetCullDistances(Swap + 200, Swap + 200); // the two have their middles at slightly different heights
			UInstancedStaticMeshComponent* Plain = AddCopies(FarTrees[Kind], Places[Kind]);
			Plain->ComponentTags.Add(TEXT("trees"));
			Plain->InstanceMinDrawDistance = Swap;
			Plain->SetCullDistances(Never, Never); // without an end, Unreal passes over the beginning too
			Plain->MarkRenderStateDirty();
		}
	}
}

void AScenery::HangLights(const board::Course& Course)
{
	const bool bUp = board::TreeLights::season(FDateTime::Now().GetMonth()) || FParse::Param(FCommandLine::Get(), TEXT("lights"));
	UMaterialInterface* Base = GetDefault<URideLook>()->Bulbs.LoadSynchronous();
	if (!bUp || !Base || FParse::Param(FCommandLine::Get(), TEXT("nolights")))
	{
		return;
	}
	if (!Bulbs)
	{
		Bulbs = UMaterialInstanceDynamic::Create(Base, this);
		Strings.SetNum(board::TreeLights::kinds);
	}
	TArray<TArray<FTransform>> Places;
	Places.SetNum(Strings.Num());
	for (const board::TreePlace& Tree : board::TreeLights::hang(Course, *Around))
	{
		Places[Tree.kind].Emplace(FRotator(0.0, FMath::RadiansToDegrees(Tree.yaw), 0.0), ToWorld(Tree.x, Tree.y, Tree.z), FVector(Tree.scale));
	}
	for (int32 Kind = 0; Kind < Strings.Num(); ++Kind)
	{
		if (Places[Kind].IsEmpty())
		{
			continue;
		}
		if (!Strings[Kind])
		{
			Strings[Kind] = MakeBulbMesh(this, Kind, Bulbs);
		}
		UInstancedStaticMeshComponent* Copies = AddCopies(Strings[Kind], Places[Kind]);
		Copies->SetCullDistances(30000, 38000); // the material has shrunk them to nothing by then
		Copies->ComponentTags.Add(TEXT("lights"));
	}
}

void AScenery::ThinTree(const board::Course& Course, double X, double Y, double Share)
{
	const URideLook* Look = GetDefault<URideLook>();
	UMaterialInterface* Strokes = Look->ThinTree.LoadSynchronous();
	const bool bThin = Share > 0.01 && Strokes != nullptr;
	if (bThin && !ThinnedAt.Equals(FVector2D(X, Y), 0.05))
	{
		ThinnedAt = FVector2D(X, Y);
		int32 Kind = INDEX_NONE;
		FTransform Place;
		const auto Found = [&](double TreeX, double TreeY) { return FMath::Square(TreeX - X) + FMath::Square(TreeY - Y) < 0.01; };
		if (Course.mountain)
		{
			for (const board::Tree& Tree : Course.mountain->treesIn(board::Mountain::treeSquare(X), board::Mountain::treeSquare(Y)))
			{
				if (Found(Tree.x, Tree.y))
				{
					Kind = Tree.kind;
					Place = FTransform(FRotator(0.0, Tree.turn * 360.0, 0.0), ToWorld(Tree.x, Tree.y, Course.mountain->hill(Tree.x, Tree.y)), FVector(Tree.size));
				}
			}
		}
		else
		{
			for (const board::TreePlace& Tree : Around->trees)
			{
				if (Found(Tree.x, Tree.y))
				{
					Kind = Tree.kind;
					Place = FTransform(FRotator(0.0, FMath::RadiansToDegrees(Tree.yaw), 0.0), ToWorld(Tree.x, Tree.y, Tree.z), FVector(Tree.scale));
				}
			}
		}
		if (!Thinned)
		{
			Thinned = NewObject<UInstancedStaticMeshComponent>(this); // the same kind as the real ones, so that its material finds its place the same way
			Thinned->SetupAttachment(RootComponent);
			Thinned->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Thinned->SetCastShadow(false); // the real one still does
			Thinned->RegisterComponent();
		}
		Thinned->ClearInstances();
		UStaticMesh* Mesh = Look->Trees.IsValidIndex(Kind) ? Look->Trees[Kind].LoadSynchronous() : nullptr; // bare trees hide too little to matter
		if (Mesh)
		{
			Thinned->SetStaticMesh(Mesh);
			for (int32 Slot = 0; Slot < Mesh->GetStaticMaterials().Num(); ++Slot)
			{
				Thinned->SetMaterial(Slot, Strokes);
			}
			Thinned->AddInstance(Place, true);
		}
	}
	const bool bShown = bThin && Thinned && Thinned->GetInstanceCount() > 0;
	if (Thinned)
	{
		Thinned->SetVisibility(bShown);
	}
	if (UMaterialParameterCollection* Shared = Look->Shared.LoadSynchronous())
	{
		UMaterialParameterCollectionInstance* Values = GetWorld()->GetParameterCollectionInstance(Shared);
		Values->SetVectorParameterValue(TEXT("DrawnIn"), FLinearColor(static_cast<float>(X * 100.0), static_cast<float>(Y * 100.0), 1.0f, bShown ? static_cast<float>(Share) : 0.0f)); // hides the real one
		Values->SetVectorParameterValue(TEXT("Rimed"), FLinearColor(Course.mountain ? 1.0f : 0.0f, 0.0f, 0.0f, 0.0f));
	}
}

void AScenery::Sway(const std::array<board::Gusts::Shaken, board::Gusts::shakes>& Trees)
{
	UMaterialParameterCollection* Shared = GetDefault<URideLook>()->Shared.LoadSynchronous();
	if (!Shared)
	{
		return;
	}
	static const FName Names[] = {TEXT("Shaken0"), TEXT("Shaken1"), TEXT("Shaken2"), TEXT("Shaken3"), TEXT("Shaken4"), TEXT("Shaken5"), TEXT("Shaken6"), TEXT("Shaken7")};
	static_assert(UE_ARRAY_COUNT(Names) == board::Gusts::shakes);
	UMaterialParameterCollectionInstance* Values = GetWorld()->GetParameterCollectionInstance(Shared);
	for (int32 Index = 0; Index < board::Gusts::shakes; ++Index)
	{
		const board::Gusts::Shaken& Tree = Trees[Index];
		Values->SetVectorParameterValue(Names[Index], FLinearColor(static_cast<float>(Tree.x * 100.0), static_cast<float>(Tree.y * 100.0), static_cast<float>(Tree.leanX), static_cast<float>(Tree.leanY)));
	}
}

void AScenery::FoldTrees(const std::array<board::Snaps::Bent, board::Snaps::most>& Trees)
{
	UMaterialParameterCollection* Shared = GetDefault<URideLook>()->Shared.LoadSynchronous();
	if (!Shared)
	{
		return;
	}
	static const FName Names[] = {TEXT("Bent0"), TEXT("Bent1"), TEXT("Bent2"), TEXT("Bent3"), TEXT("Bent4"), TEXT("Bent5"), TEXT("Bent6"), TEXT("Bent7")};
	static_assert(UE_ARRAY_COUNT(Names) == board::Snaps::most);
	UMaterialParameterCollectionInstance* Values = GetWorld()->GetParameterCollectionInstance(Shared);
	for (int32 Index = 0; Index < board::Snaps::most; ++Index)
	{
		const board::Snaps::Bent& Tree = Trees[Index];
		Values->SetVectorParameterValue(Names[Index], FLinearColor(static_cast<float>(Tree.x * 100.0), static_cast<float>(Tree.y * 100.0), static_cast<float>(Tree.angle), static_cast<float>(Tree.high)));
	}
}

void AScenery::Bend(const board::Folding& Fold, double X, double Y)
{
	UMaterialParameterCollection* Shared = GetDefault<URideLook>()->Shared.LoadSynchronous();
	if (!Shared || (Fold.still() && !bBent))
	{
		return;
	}
	bBent = !Fold.still();
	UMaterialParameterCollectionInstance* Values = GetWorld()->GetParameterCollectionInstance(Shared);
	Values->SetVectorParameterValue(TEXT("Folds"), FLinearColor(bBent ? 1.0f : 0.0f, static_cast<float>(Fold.half()), 0.0f, 0.0f));
	if (bBent)
	{
		static TArray<FName> Names;
		for (int32 Index = Names.Num(); Index < board::Folding::count * board::Folding::numbers / 4; ++Index)
		{
			Names.Add(FName(*FString::Printf(TEXT("Fold%d"), Index)));
		}
		const float* Row = Fold.rows(X, Y);
		for (int32 Index = 0; Index < Names.Num(); ++Index, Row += 4)
		{
			Values->SetVectorParameterValue(Names[Index], FLinearColor(Row[0], Row[1], Row[2], Row[3]));
		}
	}
	if (Ink)
	{
		const board::Turned Lies = Fold.empty() ? board::Turned{} : Fold.felt(X, Y).lies;
		Ink->SetVectorParameterValue(TEXT("Lies"), bBent ? FLinearColor(static_cast<float>(Lies.v.x), static_cast<float>(Lies.v.y), static_cast<float>(Lies.v.z), static_cast<float>(Lies.w)) : FLinearColor(0.0f, 0.0f, 0.0f, 0.0f));
	}
}

void AScenery::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (bShadeOld)
	{
		SendShade();
	}
	PassTime(DeltaSeconds);
	ChairWait -= DeltaSeconds;
	if (Around && Chairs && (bLiftRide || ChairWait <= 0.0f))
	{
		ChairWait = ChairStep;
		MoveChairs();
	}
	const APlayerCameraManager* Camera = UGameplayStatics::GetPlayerCameraManager(this, 0);
	if (Camera && Ink && Beckon.strength > 0.0)
	{
		Ink->SetVectorParameterValue(TEXT("Place"), FLinearColor(FVector(Beckon.at.x, Beckon.at.y, Beckon.at.z) - Camera->GetCameraLocation() / 100.0));
	}
	if (!Camera || !Flakes->IsVisible() || DeltaSeconds <= 0.0f)
	{
		return;
	}
	const FVector Eye = Camera->GetCameraLocation() / 100.0, Speed = (Eye - EyeWas) / DeltaSeconds;
	EyeWas = Eye;
	if (Speed.Size() < 60.0) // not a restart
	{
		EyeSpeed = FMath::Lerp(EyeSpeed, Speed, 1.0 - FMath::Exp(-DeltaSeconds / 0.1));
	}
	Flakes->SetWorldLocation(Eye * 100.0);
	Falling->SetVectorParameterValue(TEXT("Eye"), FLinearColor(Eye));
	Falling->SetVectorParameterValue(TEXT("EyeSpeed"), FLinearColor(EyeSpeed));
}
