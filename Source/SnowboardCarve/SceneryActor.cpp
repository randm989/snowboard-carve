#include "SceneryActor.h"

#include "Camera/PlayerCameraManager.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PostProcessComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "DayClock.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "Engine/TextureCube.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "ImageUtils.h"
#include "Kismet/GameplayStatics.h"
#include "LightLevel.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialParameterCollection.h"
#include "Materials/MaterialParameterCollectionInstance.h"
#include "Misc/CommandLine.h"
#include "Misc/DateTime.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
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

	/** A picture with its smaller sizes, so that fine lines on it do not shimmer. The numbers in it are used as they are. */
	UTexture2D* ReadPicture(const FString& File)
	{
		FImage Read;
		if (!FPaths::FileExists(File) || !FImageUtils::LoadImage(*File, Read))
		{
			return nullptr;
		}
		Read.ChangeFormat(ERawImageFormat::BGRA8, EGammaSpace::sRGB);
		int32 Wide = Read.SizeX, High = Read.SizeY;
		UTexture2D* Made = UTexture2D::CreateTransient(Wide, High, PF_B8G8R8A8);
		Made->SRGB = false;
		Made->Filter = TF_Trilinear;
		Made->AddressX = Made->AddressY = TA_Wrap;
		Made->NeverStream = true;
		TArray<uint8> Level(Read.RawData.GetData(), Wide * High * 4);
		FTexturePlatformData* Data = Made->GetPlatformData();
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
			Half.SetNumUninitialized(W * H * 4);
			for (int32 J = 0; J < H; ++J)
			{
				for (int32 I = 0; I < W; ++I)
				{
					const int32 I0 = FMath::Min(I * 2, Wide - 1), I1 = FMath::Min(I * 2 + 1, Wide - 1), J0 = FMath::Min(J * 2, High - 1) * Wide, J1 = FMath::Min(J * 2 + 1, High - 1) * Wide;
					for (int32 Channel = 0; Channel < 4; ++Channel)
					{
						Half[(J * W + I) * 4 + Channel] = static_cast<uint8>((Level[(J0 + I0) * 4 + Channel] + Level[(J0 + I1) * 4 + Channel] + Level[(J1 + I0) * 4 + Channel] + Level[(J1 + I1) * 4 + Channel] + 2) / 4);
					}
				}
			}
			Level = MoveTemp(Half);
			Wide = W;
			High = H;
			FTexture2DMipMap* Mip = new FTexture2DMipMap(Wide, High, 1);
			Data->Mips.Add(Mip);
			Fill(*Mip);
		}
		Made->UpdateResource();
		return Made;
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
	// How wide the sun looks, in degrees. Shadows are sharp at the feet and softer the further they fall. The real sun is half a degree
	// across, which would not show; r.Shadow.FilterMethod in DefaultEngine.ini makes the plain shadow maps take notice of it.
	Sun->LightSourceAngle = 2.5f;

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
	Snow->GetSnow().stones = Around->stones();
	for (FVector2D& At : ThinnedAt)
	{
		At = FVector2D(UE_BIG_NUMBER, 0.0);
	}
	// Unreal leaves out each copy by where it stands before the material folds it. Whoever rides a ceiling looks up at trees that stand
	// behind them, so where a fold can bring back land from far off, every copy is drawn. Then it no longer picks how detailed each tree
	// is either, which SortTrees does instead.
	if (IConsoleVariable* CullEach = IConsoleManager::Get().FindConsoleVariable(TEXT("r.CullInstances")))
	{
		CullEach->Set(Course.fold.keepsAway() ? 1 : 0, ECVF_SetByCode);
	}
	Sorted.Reset();
	SortedFar.Reset();
	AddShapes(Course);
	if (!Course.mountain) // which brings its own
	{
		AddSurface(Around->landMesh, Snow->GetBroadMaterial());
		AddTrees(Course);
	}
	HangLights(Course);
	AddCabin(Course);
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
	Flakes->SetVisibility(Falling && Day.snowfall > 0.0 && !bIndoors);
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
	Shade = UTexture2D::CreateTransient(Wide, High, PF_R8G8);
	Shade->SRGB = false;
	Shade->Filter = TF_Trilinear;
	Shade->AddressX = Shade->AddressY = TA_Clamp;
	Shade->NeverStream = true;
	TArray<uint8> Level; // red is the sun, green the sky
	Level.SetNumUninitialized(static_cast<int32>(Map.light.size()) * 2);
	for (int32 Cell = 0; Cell < static_cast<int32>(Map.light.size()); ++Cell)
	{
		Level[2 * Cell] = Map.light[static_cast<size_t>(Cell)];
		Level[2 * Cell + 1] = Map.open[static_cast<size_t>(Cell)];
	}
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
		Half.SetNumUninitialized(W * H * 2);
		for (int32 J = 0; J < H; ++J)
		{
			for (int32 I = 0; I < W; ++I)
			{
				const int32 I0 = FMath::Min(I * 2, Wide - 1), I1 = FMath::Min(I * 2 + 1, Wide - 1), J0 = FMath::Min(J * 2, High - 1) * Wide, J1 = FMath::Min(J * 2 + 1, High - 1) * Wide;
				for (int32 C = 0; C < 2; ++C)
				{
					Half[(J * W + I) * 2 + C] = static_cast<uint8>((Level[(J0 + I0) * 2 + C] + Level[(J0 + I1) * 2 + C] + Level[(J1 + I0) * 2 + C] + Level[(J1 + I1) * 2 + C] + 2) / 4);
				}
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

void AScenery::ShadeRider(UMeshComponent* Figure, const FVector& At, int32 Scarf, int32 Deck) const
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
		Coat->SetScalarParameterValue(TEXT("Deck"), static_cast<float>(Deck)); // Look/decks.hlsl paints each board
		const float* Dye = scarf::of(Scarf).worn;
		Coat->SetVectorParameterValue(TEXT("Scarf"), FLinearColor(Dye[0], Dye[1], Dye[2]));
		Coat->SetScalarParameterValue(TEXT("Dyed"), Scarf > 0 ? 1.0f : 0.0f); // the first is as it is painted
	}
}

void AScenery::AddCabin(const board::Course& Course)
{
	CabinParts.Reset();
	Stand = nullptr;
	bIndoors = false;
	const URideLook* Look = GetDefault<URideLook>();
	UMaterialInterface* Prop = Look->Prop.LoadSynchronous();
	if (UMaterialInterface* Base = GemPaint ? nullptr : Look->Gem.LoadSynchronous())
	{
		GemPaint = UMaterialInstanceDynamic::Create(Base, this);
	}
	CabinShapes.SetNum(4);
	const board::Shape& (*const Makers[])() = {&board::cabinRoom, &board::cabinOutside, &board::boardsWaiting, &board::gemMesh};
	// The stone can turn up on any run, and all the rest only where the cabin is.
	const FTransform Place(FRotator(0.0, FMath::RadiansToDegrees(Course.cabin.yaw), 0.0), ToWorld(Course.cabin.at.x, Course.cabin.at.y, Course.cabin.at.z));
	for (int32 Index = 0; Index < CabinShapes.Num(); ++Index)
	{
		if (Index < 3 && !Course.cabin.there)
		{
			CabinParts.Add(nullptr);
			continue;
		}
		if (!CabinShapes[Index])
		{
			CabinShapes[Index] = MakeShapeMesh(this, Makers[Index](), Index == 3 && GemPaint ? GemPaint.Get() : Prop);
		}
		UStaticMeshComponent* Part = NewObject<UStaticMeshComponent>(this);
		Part->SetStaticMesh(CabinShapes[Index]);
		Part->SetupAttachment(RootComponent);
		Part->SetMobility(EComponentMobility::Movable);
		Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Part->SetCastShadow(Index != 0);
		Part->ComponentTags.Add(TEXT("props"));
		Part->SetWorldTransform(Place);
		Part->SetVisibility(Index == 1);
		if (Index == 3)
		{
			Part->SetRenderCustomDepth(true); // this is how M_Ink knows it, and the stand by a 2
			Part->SetCustomDepthStencilValue(1);
		}
		Part->RegisterComponent();
		Pieces.Add(Part);
		CabinParts.Add(Part);
	}
	if (Course.cabin.there)
	{
		AddStand(FTransform(Place.GetRotation(), ToWorld(Course.cabin.top().x, Course.cabin.top().y, Course.cabin.at.z)));
	}
}

/** Its files are made by BoardSim/tools/pack_stand.py and kept out of the repository. Without them the stone hangs in the air. */
void AScenery::AddStand(const FTransform& Place)
{
	const FString From = FPaths::Combine(FPaths::ProjectDir(), TEXT("BoardSim/data/private"));
	UMaterialInterface* Base = GetDefault<URideLook>()->Stand.LoadSynchronous();
	TArray<uint8> Data;
	if (!Base || !FFileHelper::LoadFileToArray(Data, *(From / TEXT("stand.shape")), FILEREAD_Silent))
	{
		return;
	}
	uint32 Head[3] = {};
	if (Data.Num() >= static_cast<int32>(sizeof(Head)))
	{
		FMemory::Memcpy(Head, Data.GetData(), sizeof(Head));
	}
	if (FMemory::Memcmp(Head, "SHP2", 4) != 0 || Head[1] > 200000 || Head[2] > 1200000 || static_cast<uint64>(Data.Num()) != sizeof(Head) + Head[1] * 32ull + Head[2] * 4ull)
	{
		UE_LOG(LogTemp, Warning, TEXT("Could not use stand.shape."));
		return;
	}
	if (!StandPaint)
	{
		StandPaint = UMaterialInstanceDynamic::Create(Base, this);
		const TCHAR* const Names[][2] = {{TEXT("Color"), TEXT("stand-color.jpg")}, {TEXT("Bumps"), TEXT("stand-normal.jpg")}, {TEXT("Rough"), TEXT("stand-rough.jpg")}};
		for (const auto& Name : Names)
		{
			UTexture2D* Picture = ReadPicture(From / Name[1]);
			StandPictures.Add(Picture); // which keeps it
			if (Picture)
			{
				StandPaint->SetTextureParameterValue(Name[0], Picture);
			}
			else
			{
				UE_LOG(LogTemp, Warning, TEXT("Could not read %s."), Name[1]);
			}
		}
	}
	const float* Number = reinterpret_cast<const float*>(Data.GetData() + sizeof(Head));
	TArray<FVector> Points, Normals;
	TArray<FVector2D> Spots;
	for (uint32 Index = 0; Index < Head[1]; ++Index, Number += 8)
	{
		Points.Add(FVector(Number[0], Number[1], Number[2]) * 100.0);
		Normals.Add(FVector(Number[3], Number[4], Number[5]));
		Spots.Add(FVector2D(Number[6], Number[7]));
	}
	TArray<int32> Triangles;
	Triangles.SetNumUninitialized(static_cast<int32>(Head[2]));
	FMemory::Memcpy(Triangles.GetData(), Number, Head[2] * 4ull);
	for (const int32 Index : Triangles)
	{
		if (!Points.IsValidIndex(Index))
		{
			return;
		}
	}
	Stand = NewObject<UProceduralMeshComponent>(this);
	Stand->SetupAttachment(RootComponent);
	Stand->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Stand->SetCastShadow(false);
	Stand->SetRenderCustomDepth(true);
	Stand->SetCustomDepthStencilValue(2);
	Stand->SetVisibility(false);
	Stand->RegisterComponent();
	Stand->CreateMeshSection(0, Points, Triangles, Normals, Spots, TArray<FColor>(), TArray<FProcMeshTangent>(), false);
	Stand->SetMaterial(0, StandPaint);
	Stand->SetWorldTransform(Place);
	Pieces.Add(Stand);
}

void AScenery::ShowCabin(const board::Course& Course, const board::Vec3& At, double Turned, const std::vector<board::Vec4>& Near)
{
	const board::Cabin& Cabin = Course.cabin;
	const board::Gem& Gem = Course.gem;
	const auto Four = [](const board::Vec3& Place, double Last) { return FLinearColor(static_cast<float>(Place.x), static_cast<float>(Place.y), static_cast<float>(Place.z), static_cast<float>(Last)); };
	const bool bInside = Cabin.there && Cabin.inside, bGem = Gem.shown;
	if (bInside != bIndoors)
	{
		bIndoors = bInside;
		Flakes->SetVisibility(Falling && Day.snowfall > 0.0 && !bIndoors);
	}
	if (CabinParts.Num() == 4)
	{
		const bool Seen[] = {bInside, !bInside, Cabin.boards && !bInside, bGem};
		for (int32 Index = 0; Index < 4; ++Index)
		{
			if (CabinParts[Index])
			{
				CabinParts[Index]->SetVisibility(Seen[Index]);
			}
		}
		CabinParts[3]->SetWorldLocationAndRotation(ToWorld(At.x, At.y, At.z), FRotator(0.0, FMath::RadiansToDegrees(Turned), 0.0));
	}
	if (Stand)
	{
		Stand->SetVisibility(bInside);
	}
	const FLinearColor Stone = Four(At, Gem.glow), Middle = Four(Cabin.top(), bInside ? Cabin.real : 0.0);
	for (UMaterialInstanceDynamic* Paint : {GemPaint.Get(), StandPaint.Get(), Ink.Get()})
	{
		if (Paint)
		{
			Paint->SetVectorParameterValue(TEXT("Stone"), Stone);
			Paint->SetVectorParameterValue(TEXT("Stand"), Middle);
		}
	}
	if (GemPaint)
	{
		GemPaint->SetScalarParameterValue(TEXT("Outside"), bInside ? 0.0f : 1.0f);
		GemPaint->SetScalarParameterValue(TEXT("Turned"), static_cast<float>(Turned));
	}
	if (Ink)
	{
		Ink->SetVectorParameterValue(TEXT("Room"), FLinearColor(bInside ? 0.42f : 0.0f, Cabin.there ? static_cast<float>(FMath::Cos(Cabin.yaw)) : 0.0f, Cabin.there ? static_cast<float>(FMath::Sin(Cabin.yaw)) : 0.0f, bGem ? 1.0f : 0.0f));
		static const FName Names[] = {TEXT("Near0"), TEXT("Near1"), TEXT("Near2"), TEXT("Near3"), TEXT("Near4"), TEXT("Near5")};
		for (int32 Index = 0; Stone.A > 0.0f && Index < 6; ++Index)
		{
			const board::Vec4 Who = Index < static_cast<int32>(Near.size()) ? Near[static_cast<size_t>(Index)] : board::Vec4{};
			Ink->SetVectorParameterValue(Names[Index], Four({Who.x, Who.y, Who.z}, Who.w));
		}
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
		Colors.Add(bSnow ? FColor(0, 0, 0, 0) : FColor(Tone, Tone, Tone)); // the snow material reads ice in red, and in alpha how firm it is: nobody has packed this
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

void AScenery::AddShapes(const board::Course& Course)
{
	UMaterialInterface* Material = GetDefault<URideLook>()->Prop.LoadSynchronous();
	if (Shapes.IsEmpty())
	{
		for (const board::Shape& Shape : Around->shapes) // the same for every course
		{
			Shapes.Add(MakeShapeMesh(this, Shape, Material));
		}
		for (const board::Shape& Shape : board::Scenery::farSights())
		{
			FarSights.Add(Shape.indices.empty() ? nullptr : MakeShapeMesh(this, Shape, Material));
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
			Copies->SetCastShadow(Course.mountain != nullptr); // it has no shade map, so what stands there casts live shadows
			Copies->ComponentTags.Add(Kind == board::Scenery::WhiteTree ? TEXT("birches") : TEXT("props"));
			if (Kind == board::Scenery::WhiteTree && Course.fold.keepsAway())
			{
				Copies->SetCullDistances(30000, 32000); // the haze has nearly taken a birch there, and a long run has 1500
			}
			const int32 Sight = Kind - board::Scenery::Seen;
			UStaticMesh* FarShape = FarSights.IsValidIndex(Sight) ? FarSights[Sight].Get() : nullptr;
			double FarFrom = board::Scenery::farSight;
			if (Course.mountain && Kind <= board::Scenery::RockSplit) // 2000 rocks, nine tenths of all the triangles here
			{
				FarShape = Shapes[board::Scenery::PlainRock + Kind - board::Scenery::RockLow];
				FarFrom = 100.0;
			}
			if (FarShape && Course.fold.keepsAway()) // as with trees: it stands there twice, and the graphics chip picks one
			{
				constexpr int32 Never = 1000000; // cm
				const int32 Swap = static_cast<int32>(FarFrom * 100.0);
				Copies->SetCullDistances(Swap + 200, Swap + 200);
				UInstancedStaticMeshComponent* Plain = AddCopies(FarShape, Places);
				Plain->SetCastShadow(Course.mountain != nullptr);
				Plain->ComponentTags.Add(TEXT("props"));
				Plain->InstanceMinDrawDistance = Swap;
				Plain->SetCullDistances(Never, Never); // without an end, Unreal passes over the beginning too
				Plain->MarkRenderStateDirty();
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
	// for a whole group would count from the edge of the group, and both would show for hundreds of metres.) Where a fold can bring
	// far land close by, it is always the model.
	constexpr int32 Swap = 30000, Never = 1000000; // cm
	const bool bPlain = Course.fold.onlyCurls() && !FParse::Param(FCommandLine::Get(), TEXT("fulltrees"));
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
		if (!Course.fold.keepsAway())
		{
			FSorted& Each = Sorted.AddDefaulted_GetRef();
			Each.Places = Places[Kind];
			Each.Size = Mesh->GetBounds().SphereRadius;
			Each.Last = bPlain && FarTrees.IsValidIndex(Kind) ? FSorted::Levels - 1 : FSorted::Levels - 2;
			Each.Level.Init(static_cast<uint8>(Each.Last), Each.Places.Num());
			for (int32 Level = 0; Level <= Each.Last; ++Level)
			{
				const bool bCones = Level == FSorted::Levels - 1;
				Each.Groups[Level] = AddCopies(bCones ? FarTrees[Kind].Get() : Mesh, Level == Each.Last ? Each.Places : TArray<FTransform>());
				if (!bCones)
				{
					Each.Groups[Level]->SetForcedLodModel(FMath::Min(Level + 1, Mesh->GetNumLODs())); // counts from 1
				}
				Each.Groups[Level]->ComponentTags.Add(TEXT("trees"));
			}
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

void AScenery::SortTrees()
{
	if (Sorted.IsEmpty())
	{
		return;
	}
	TArray<TPair<FVector, double>, TInlineAllocator<2>> Eyes; // where each camera is, and the larger scale of its picture
	for (FConstPlayerControllerIterator Each = GetWorld()->GetPlayerControllerIterator(); Each; ++Each)
	{
		const APlayerController* Player = Each->Get();
		if (Player && Player->PlayerCameraManager)
		{
			int32 Width = 0, Height = 0;
			Player->GetViewportSize(Width, Height);
			const double Aspect = Width > 0 && Height > 0 ? static_cast<double>(Width) / Height : 16.0 / 9.0;
			Eyes.Emplace(Player->PlayerCameraManager->GetCameraLocation(), FMath::Max(1.0, Aspect) / FMath::Tan(FMath::DegreesToRadians(Player->PlayerCameraManager->GetFOVAngle() / 2.0)));
		}
	}
	// Which trees are far off is only looked at again every few metres, as each time the copies of the nearer ones are laid out anew.
	constexpr double Swap = 30000.0; // cm, as in AddTrees
	bool bFar = SortedFar.Num() != Eyes.Num();
	for (int32 Index = 0; !bFar && Index < Eyes.Num(); ++Index)
	{
		bFar = FVector::Dist(SortedFar[Index], Eyes[Index].Key) > 1500.0;
	}
	if (bFar)
	{
		SortedFar.Reset();
		for (const TPair<FVector, double>& Eye : Eyes)
		{
			SortedFar.Add(Eye.Key);
		}
	}
	for (FSorted& Each : Sorted)
	{
		// The material draws the needles in by where a tree stands at rest, down to the next simpler shape. Each tree is swapped just
		// after that, a little above the shares of the picture in Look/grow.hlsl, so nothing is seen to change.
		bool bChanged[FSorted::Levels] = {};
		const uint8 Last = static_cast<uint8>(Each.Last);
		UInstancedStaticMeshComponent* Plainest = Each.Groups[Last].Get();
		if (!Plainest)
		{
			continue;
		}
		for (int32 Index = 0; Index < Each.Places.Num(); ++Index)
		{
			const FTransform& Place = Each.Places[Index];
			const double Radius = Each.Size * Place.GetScale3D().X;
			double Share = 0.0, Away = UE_BIG_NUMBER;
			for (const TPair<FVector, double>& Eye : Eyes)
			{
				const double Dist = FVector::Dist(Eye.Key, Place.GetLocation() + FVector(0.0, 0.0, 0.85 * Radius));
				Share = FMath::Max(Share, Eye.Value * Radius / FMath::Max(10.0, Dist));
				Away = FMath::Min(Away, Dist);
			}
			const uint8 Was = Each.Level[Index];
			uint8 Level = Share > 0.31 ? 0 : Share > 0.125 ? 1 : 2;
			if (Level == 2 && Last == 3 && (bFar ? Away > Swap : Was == 3))
			{
				Level = 3;
			}
			if (Level == Was)
			{
				continue;
			}
			Each.Level[Index] = Level;
			bChanged[Level] = bChanged[Was] = true;
			if ((Level == Last) != (Was == Last)) // the plainest group holds them all, those that are drawn finer too small to see
			{
				FTransform Put = Place;
				if (Level != Last)
				{
					Put.SetScale3D(FVector(0.0001));
				}
				Plainest->UpdateInstanceTransform(Index, Put, true, true, true);
			}
		}
		for (int32 Level = 0; Level < Each.Last; ++Level)
		{
			if (!bChanged[Level])
			{
				continue;
			}
			TArray<FTransform> Here;
			for (int32 Index = 0; Index < Each.Places.Num(); ++Index)
			{
				if (Each.Level[Index] == Level)
				{
					Here.Add(Each.Places[Index]);
				}
			}
			if (UInstancedStaticMeshComponent* Group = Each.Groups[Level].Get())
			{
				Group->ClearInstances();
				Group->AddInstances(Here, false, true);
			}
		}
	}
}

void AScenery::HangLights(const board::Course& Course)
{
	const bool bUp = (board::TreeLights::season(FDateTime::Now().GetMonth()) || FParse::Param(FCommandLine::Get(), TEXT("lights"))) && !FParse::Param(FCommandLine::Get(), TEXT("nolights"));
	const std::vector<std::vector<board::Vec3>> Ribbons = board::TreeLights::ribbons(Course); // tracks that glow, in any month
	UMaterialInterface* Base = GetDefault<URideLook>()->Bulbs.LoadSynchronous();
	if ((!bUp && Ribbons.empty()) || !Base)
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
	for (const board::TreePlace& Tree : bUp ? board::TreeLights::hang(Course, *Around) : std::vector<board::TreePlace>())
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
	if (!Ribbons.empty())
	{
		UInstancedStaticMeshComponent* Glow = AddCopies(MakeRibbonMesh(this, Ribbons, Bulbs), {FTransform(RibbonFoot)});
		Glow->ComponentTags.Add(TEXT("lights"));
	}
}

void AScenery::ThinTrees(const board::Course& Course, const std::array<board::RideCamera::Thinned, board::RideCamera::thinMost>& Trees, bool bShow)
{
	const URideLook* Look = GetDefault<URideLook>();
	UMaterialParameterCollection* Shared = Look->Shared.LoadSynchronous();
	UMaterialParameterCollectionInstance* Values = Shared ? GetWorld()->GetParameterCollectionInstance(Shared) : nullptr;
	if (!Values)
	{
		return;
	}
	static const FName Names[] = {TEXT("DrawnIn"), TEXT("DrawnIn1"), TEXT("DrawnIn2"), TEXT("DrawnIn3")};
	static_assert(UE_ARRAY_COUNT(Names) == board::RideCamera::thinMost && UE_ARRAY_COUNT(Thinned) == board::RideCamera::thinMost && UE_ARRAY_COUNT(ThinnedAt) == board::RideCamera::thinMost);
	for (int32 Index = 0; Index < board::RideCamera::thinMost; ++Index)
	{
		const board::RideCamera::Thinned& Tree = Trees[Index];
		const double Share = bShow && Tree.share > 0.01 && PlaceThinned(Course, Index, Tree.x, Tree.y) ? Tree.share : 0.0;
		// Hides the real one. A look made before there were several has only the first name, and there the others stay as they are.
		const bool bKnown = Values->SetVectorParameterValue(Names[Index], FLinearColor(static_cast<float>(Tree.x * 100.0), static_cast<float>(Tree.y * 100.0), 1.0f, static_cast<float>(Share)));
		if (Thinned[Index])
		{
			Thinned[Index]->SetVisibility(bKnown && Share > 0.0);
		}
	}
	Values->SetVectorParameterValue(TEXT("Rimed"), FLinearColor(static_cast<float>(Course.frosted()), 0.0f, 0.0f, 0.0f));
}

bool AScenery::PlaceThinned(const board::Course& Course, int32 Index, double X, double Y)
{
	TObjectPtr<UInstancedStaticMeshComponent>& Copy = Thinned[Index];
	if (ThinnedAt[Index].Equals(FVector2D(X, Y), 0.05))
	{
		return Copy && Copy->GetInstanceCount() > 0;
	}
	const URideLook* Look = GetDefault<URideLook>();
	UMaterialInterface* Strokes = Look->ThinTree.LoadSynchronous();
	if (!Strokes)
	{
		return false;
	}
	ThinnedAt[Index] = FVector2D(X, Y);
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
	if (!Copy)
	{
		Copy = NewObject<UInstancedStaticMeshComponent>(this); // the same kind as the real ones, so that its material finds its place the same way
		Copy->SetupAttachment(RootComponent);
		Copy->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Copy->SetCastShadow(false); // the real one still does
		Copy->SetForcedLodModel(1); // it is always close
		Copy->RegisterComponent();
	}
	Copy->ClearInstances();
	UStaticMesh* Mesh = Look->Trees.IsValidIndex(Kind) ? Look->Trees[Kind].LoadSynchronous() : nullptr; // bare trees hide too little to matter
	if (!Mesh)
	{
		return false;
	}
	Copy->SetStaticMesh(Mesh);
	for (int32 Slot = 0; Slot < Mesh->GetStaticMaterials().Num(); ++Slot)
	{
		Copy->SetMaterial(Slot, Strokes);
	}
	Copy->AddInstance(Place, true);
	return true;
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
	Values->SetVectorParameterValue(TEXT("Folds"), FLinearColor(bBent ? 1.0f + static_cast<float>(Fold.seaWash) : 0.0f, static_cast<float>(Fold.half()), static_cast<float>(Fold.seaFrom), static_cast<float>(Fold.seaTo)));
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
	SortTrees();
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
	const double Pace = Snow ? Snow->GetSnow().still.flow({Eye.X, Eye.Y, Eye.Z}, false, true) : 1.0;
	SnowClock += DeltaSeconds * Pace;
	Falling->SetScalarParameterValue(TEXT("Clock"), static_cast<float>(SnowClock));
	Falling->SetScalarParameterValue(TEXT("Pace"), static_cast<float>(Pace));
	Flakes->SetWorldLocation(Eye * 100.0);
	Falling->SetVectorParameterValue(TEXT("Eye"), FLinearColor(Eye));
	Falling->SetVectorParameterValue(TEXT("EyeSpeed"), FLinearColor(EyeSpeed));
}
