#include "TestCourse.h"

#include "Components/DirectionalLightComponent.h"
#include "Components/HierarchicalInstancedStaticMeshComponent.h"
#include "Components/SkyLightComponent.h"
#include "Engine/TextureCube.h"
#include "Engine/World.h"
#include "MountainStream.h"
#include "ProceduralMeshComponent.h"
#include "SnowCover.h"

namespace
{
	// Metres, like the courses. ToWorld converts to centimetres.
	constexpr double Behind = 25.0, Beyond = 120.0, Side = 90.0, Strip = 6.0;
	// Set with -inkcheck. SkyOnWhite is what a sky of strength 1 makes of a white surface, as measured there.
	constexpr float SunLight = 2.89f, SkyLight = 1.235f, SkyOnWhite = 0.405f;

	FVector ToWorld(double X, double Y, double Z) { return FVector(X, Y, Z) * 100.0; }

	/** A mesh section being put together. */
	struct FSheet
	{
		TArray<FVector> Points, Normals;
		TArray<int32> Triangles;
		TArray<FColor> Colors; // red is ice, green marks a shape standing on the hill

		int32 Add(const FVector& Point, const FVector& Normal, FColor Color = FColor::Black)
		{
			Normals.Add(Normal);
			Colors.Add(Color);
			return Points.Add(Point);
		}
		/** Corners at the start, one step along Y, one step along X, and both. */
		void Quad(int32 A, int32 AlongY, int32 AlongX, int32 Both)
		{
			Triangles.Append({A, AlongY, AlongX, AlongY, Both, AlongX});
		}
		void FlatTriangle(const FVector& A, const FVector& B, const FVector& C)
		{
			const FVector Normal = ((B - C) ^ (A - C)).GetSafeNormal();
			if (!Normal.IsNearlyZero())
			{
				const FColor Shape(0, 255, 0);
				const int32 First = Add(A, Normal, Shape);
				Add(B, Normal, Shape);
				Add(C, Normal, Shape);
				Triangles.Append({First, First + 1, First + 2});
			}
		}
		void Commit(UProceduralMeshComponent* Mesh, UMaterialInterface* Material) const
		{
			const int32 Section = Mesh->GetNumSections();
			Mesh->CreateMeshSection(Section, Points, Triangles, Normals, TArray<FVector2D>(), Colors, TArray<FProcMeshTangent>(), false);
			Mesh->SetMaterial(Section, Material);
		}
	};
}

ATestCourse::ATestCourse()
{
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));

	// A low sun from ahead and to the left, so the rider throws a long shadow. The ink pass only
	// needs light and shade, so sun and sky are white. Together they bring bare snow to 0.8,
	// which it reads as paper; the Check setting of M_Ink shows that number.
	Sun = CreateDefaultSubobject<UDirectionalLightComponent>(TEXT("Sun"));
	Sun->SetupAttachment(RootComponent);
	Sun->SetMobility(EComponentMobility::Movable);
	Sun->SetRelativeRotation(FRotator(-28.0, 128.0, 0.0));
	Sun->SetIntensity(SunLight);
	// Shadow maps, used when virtual ones are off: sharpest near the rider, gone past the last cascade.
	Sun->SetDynamicShadowDistanceMovableLight(8000.0f);
	Sun->SetDynamicShadowCascades(3);
	Sun->SetCascadeDistributionExponent(2.5f);

	Sky = CreateDefaultSubobject<USkyLightComponent>(TEXT("Sky"));
	Sky->SetupAttachment(RootComponent);
	Sky->SetMobility(EComponentMobility::Movable);
	Sky->SourceType = SLS_SpecifiedCubemap;
	Sky->bLowerHemisphereIsBlack = false;
	Sky->SetIntensity(SkyLight);
}

void ATestCourse::BeginPlay()
{
	Super::BeginPlay();
	Sky->SetCubemap(LoadObject<UTextureCube>(nullptr, TEXT("/Engine/EngineResources/GrayTextureCube.GrayTextureCube")));
	Snow = GetWorld()->SpawnActor<ASnowCover>();
	Snow->SetLight(Sun->GetForwardVector() * (-SunLight / UE_PI), SkyLight * SkyOnWhite);
}

void ATestCourse::Build(board::CourseId Id, double Steepness)
{
	for (USceneComponent* Piece : Pieces)
	{
		Piece->DestroyComponent();
	}
	Pieces.Reset();
	Marks = nullptr;
	if (Stream)
	{
		Stream->Hide(); // before anything can change the mountain
	}
	if (Id == board::CourseId::Mountain)
	{
		LoadMountain();
	}
	Course = MakeUnique<board::Course>(Id, Steepness);
	if (Course->mountain)
	{
		if (!Stream)
		{
			Stream = GetWorld()->SpawnActor<AMountainStream>();
		}
		Stream->Show(*Course->mountain, Snow->GetBroadMaterial());
		BuildPoles();
		return;
	}
	BuildHill();
	for (const board::Feature& Feature : Course->features)
	{
		if (Feature.kind != board::Feature::Trunk)
		{
			BuildFeature(Feature);
		}
	}
	BuildTrees();
	BuildPoles();
}

void ATestCourse::Follow(const FVector& Eye)
{
	if (Stream)
	{
		Stream->Follow(Eye);
	}
}

UProceduralMeshComponent* ATestCourse::AddSurface(bool bShadow)
{
	UProceduralMeshComponent* Mesh = NewObject<UProceduralMeshComponent>(this);
	Mesh->SetupAttachment(RootComponent);
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mesh->SetCastShadow(bShadow);
	Mesh->RegisterComponent();
	Pieces.Add(Mesh);
	return Mesh;
}

/** The snow in strips across the hill, each its own component so that those out of view are skipped. */
void ATestCourse::BuildHill()
{
	const auto Slope = [this](double X, double Y)
	{
		constexpr double E = 0.05;
		return FVector((Course->hill(X - E, Y) - Course->hill(X + E, Y)) / (2 * E), (Course->hill(X, Y - E) - Course->hill(X, Y + E)) / (2 * E), 1.0).GetSafeNormal();
	};
	constexpr int32 Across = static_cast<int32>(2 * Side), Along = static_cast<int32>(Strip);

	for (double Start = -Behind; Start < Course->length + Beyond; Start += Strip)
	{
		UProceduralMeshComponent* Mesh = AddSurface(true);
		FSheet Sheet;
		for (int32 I = 0; I <= Along; ++I)
		{
			for (int32 J = 0; J <= Across; ++J)
			{
				const double X = Start + I, Y = J - Side;
				Sheet.Add(ToWorld(X, Y, Course->hill(X, Y)), Slope(X, Y), FColor(static_cast<uint8>(255.0 * Course->iceAt(X, Y)), 0, 0));
				if (I < Along && J < Across)
				{
					const int32 A = I * (Across + 1) + J;
					Sheet.Quad(A, A + 1, A + Across + 1, A + Across + 2);
				}
			}
		}
		Sheet.Commit(Mesh, Snow->GetBroadMaterial());
	}
}

/** The top of a feature, with a rim that drops to the snow to make its sides. */
void ATestCourse::BuildFeature(const board::Feature& Feature)
{
	const bool bRock = Feature.kind == board::Feature::Rock;
	const double Step = bRock ? 0.15 : 0.4, In = 0.001;
	const double X0 = Feature.x0 + In, X1 = Feature.x1 - In, Y0 = Feature.y0 + In, Y1 = Feature.y1 - In;
	const int32 NX = FMath::Max(2, FMath::CeilToInt32((X1 - X0) / Step)), NY = FMath::Max(2, FMath::CeilToInt32((Y1 - Y0) / Step));
	const auto Corner = [&](int32 I, int32 J)
	{
		const int32 CI = FMath::Clamp(I, 0, NX), CJ = FMath::Clamp(J, 0, NY);
		const double X = FMath::Lerp(X0, X1, double(CI) / NX), Y = FMath::Lerp(Y0, Y1, double(CJ) / NY);
		const double Hill = Course->hill(X, Y), Top = Course->height(X, Y);
		const bool bRim = CI != I || CJ != J || Top < Hill + 1e-6;
		return ToWorld(X, Y, bRim ? Hill - 0.1 : Top + 0.005);
	};
	FSheet Sheet;
	for (int32 I = -1; I <= NX; ++I)
	{
		for (int32 J = -1; J <= NY; ++J)
		{
			const FVector A = Corner(I, J), AlongY = Corner(I, J + 1), AlongX = Corner(I + 1, J), Both = Corner(I + 1, J + 1);
			Sheet.FlatTriangle(A, AlongY, AlongX);
			Sheet.FlatTriangle(AlongY, Both, AlongX);
		}
	}
	UMaterialInterface* Material = bRock ? URideLook::Material(ELook::Rock, this) : Feature.kind == board::Feature::Box ? URideLook::Material(ELook::Metal, this) : Snow->GetBroadMaterial();
	Sheet.Commit(AddSurface(true), Material);
}

UHierarchicalInstancedStaticMeshComponent* ATestCourse::AddInstances(UStaticMesh* Mesh, const TArray<FTransform>& Places)
{
	UHierarchicalInstancedStaticMeshComponent* Copies = NewObject<UHierarchicalInstancedStaticMeshComponent>(this);
	Copies->SetStaticMesh(Mesh);
	Copies->SetupAttachment(RootComponent);
	Copies->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Copies->RegisterComponent();
	Copies->AddInstances(Places, false, true);
	Pieces.Add(Copies);
	return Copies;
}

void ATestCourse::BuildTrees()
{
	const TArray<TSoftObjectPtr<UStaticMesh>>& Kinds = GetDefault<URideLook>()->Trees;
	if (Kinds.Num() < 3)
	{
		return;
	}
	TArray<TArray<FTransform>> Places;
	Places.SetNum(Kinds.Num());
	FRandomStream Random(7);
	const auto Plant = [&](double X, double Y)
	{
		const float Luck = Random.FRand();
		const int32 Kind = Luck > 0.955f ? Kinds.Num() - 1 : Luck > 0.8f ? Kinds.Num() - 2 : Random.RandHelper(Kinds.Num() - 2);
		Places[Kind].Emplace(FRotator(0.0, Random.FRandRange(0.0f, 360.0f), 0.0), ToWorld(X, Y, Course->hill(X, Y)), FVector(Random.FRandRange(0.85f, 1.2f)));
	};
	for (const board::Feature& Feature : Course->features)
	{
		if (Feature.kind == board::Feature::Trunk)
		{
			Plant((Feature.x0 + Feature.x1) / 2, (Feature.y0 + Feature.y1) / 2);
		}
	}
	for (int32 Index = 0; Index < FMath::RoundToInt32(Course->length); ++Index) // lining the sides, outside the course
	{
		const double Out = board::Course::halfWidth + 2.0 + Random.FRandRange(0.0f, 40.0f);
		Plant(Random.FRand() * (Course->length + Beyond) - 10.0, Index % 2 ? Out : -Out);
	}
	for (int32 Kind = 0; Kind < Kinds.Num(); ++Kind)
	{
		AddInstances(Kinds[Kind].LoadSynchronous(), Places[Kind]);
	}
}

void ATestCourse::ShowMarks(const board::Lessons& Lessons)
{
	if (Marks)
	{
		Marks->ClearAllMeshSections();
	}
	if (Lessons.markCount() == 0)
	{
		return;
	}
	FSheet Sheet;
	// A painted band that follows the snow, just above it.
	const auto Band = [&](double X0, double Y0, double X1, double Y1)
	{
		constexpr double Step = 0.5, Above = 0.04;
		const auto On = [&](double X, double Y) { return ToWorld(X, Y, Course->hill(X, Y) + Above); };
		const int32 NX = FMath::Max(1, FMath::CeilToInt32((X1 - X0) / Step)), NY = FMath::Max(1, FMath::CeilToInt32((Y1 - Y0) / Step));
		for (int32 I = 0; I < NX; ++I)
		{
			for (int32 J = 0; J < NY; ++J)
			{
				const double XA = FMath::Lerp(X0, X1, double(I) / NX), XB = FMath::Lerp(X0, X1, double(I + 1) / NX);
				const double YA = FMath::Lerp(Y0, Y1, double(J) / NY), YB = FMath::Lerp(Y0, Y1, double(J + 1) / NY);
				Sheet.FlatTriangle(On(XA, YA), On(XA, YB), On(XB, YA));
				Sheet.FlatTriangle(On(XA, YB), On(XB, YB), On(XB, YA));
			}
		}
	};
	for (int32 Index = 0; Index < Lessons.markCount(); ++Index)
	{
		const board::LessonMark Mark = Lessons.mark(Index);
		constexpr double Thick = 0.25, Across = 1.2; // lines across the hill are seen almost edge on, and thin ones flicker
		const double X0 = Mark.x - Mark.length / 2, X1 = Mark.x + Mark.length / 2, Y0 = Mark.y - Mark.width / 2, Y1 = Mark.y + Mark.width / 2;
		Band(X0, Y0, X0 + Across, Y1);
		Band(X1 - Across, Y0, X1, Y1);
		Band(X0, Y0, X1, Y0 + Thick);
		Band(X0, Y1 - Thick, X1, Y1);
	}
	if (!Marks)
	{
		Marks = AddSurface(false);
	}
	Sheet.Commit(Marks, URideLook::Material(ELook::Pole, this));
}

void ATestCourse::BuildPoles()
{
	TArray<FTransform> Poles;
	const auto Pole = [&](double X, double Y)
	{
		Poles.Emplace(FQuat::Identity, ToWorld(X, Y, Course->hill(X, Y) + 0.9), FVector(0.1, 0.1, 1.8));
	};
	for (const board::Pole& Marker : Course->poles)
	{
		Pole(Marker.x, Marker.y);
	}
	URideLook::Paint(AddInstances(URideLook::Shape(TEXT("Cylinder")), Poles), ELook::Pole);
}
