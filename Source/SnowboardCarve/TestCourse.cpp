#include "TestCourse.h"

#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/HierarchicalInstancedStaticMeshComponent.h"
#include "Components/SkyAtmosphereComponent.h"
#include "Components/SkyLightComponent.h"
#include "ProceduralMeshComponent.h"

namespace
{
	// Metres, like the courses. ToWorld converts to centimetres.
	constexpr double Behind = 25.0, Beyond = 120.0, Side = 90.0, Strip = 6.0;

	FVector ToWorld(double X, double Y, double Z) { return FVector(X, Y, Z) * 100.0; }

	/** A mesh section being put together. */
	struct FSheet
	{
		TArray<FVector> Points, Normals;
		TArray<int32> Triangles;
		TArray<FVector2D> UVs;

		int32 Add(const FVector& Point, const FVector& Normal)
		{
			Normals.Add(Normal);
			UVs.Add(FVector2D(Point.Y, Point.X) / 300.0);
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
				const int32 First = Add(A, Normal);
				Add(B, Normal);
				Add(C, Normal);
				Triangles.Append({First, First + 1, First + 2});
			}
		}
		void Commit(UProceduralMeshComponent* Mesh, UMaterialInterface* Material) const
		{
			const int32 Section = Mesh->GetNumSections();
			Mesh->CreateMeshSection(Section, Points, Triangles, Normals, UVs, TArray<FColor>(), TArray<FProcMeshTangent>(), false);
			Mesh->SetMaterial(Section, Material);
		}
	};
}

ATestCourse::ATestCourse()
{
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));

	// A low, warm sun from ahead and to the left, so every bump and track throws a shadow.
	Sun = CreateDefaultSubobject<UDirectionalLightComponent>(TEXT("Sun"));
	Sun->SetupAttachment(RootComponent);
	Sun->SetMobility(EComponentMobility::Movable);
	Sun->SetRelativeRotation(FRotator(-24.0, 128.0, 0.0));
	Sun->SetIntensity(8.0f);
	Sun->SetAtmosphereSunLight(true);
	Sun->SetLightColor(FLinearColor(1.0f, 0.96f, 0.95f)); // the air warms it further on the way down
	// Shadow maps, used when virtual ones are off: sharpest near the rider, gone past the last cascade.
	Sun->SetDynamicShadowDistanceMovableLight(8000.0f);
	Sun->SetDynamicShadowCascades(3);
	Sun->SetCascadeDistributionExponent(2.5f);

	Atmosphere = CreateDefaultSubobject<USkyAtmosphereComponent>(TEXT("Atmosphere"));
	Atmosphere->SetupAttachment(RootComponent);
	Atmosphere->SetSkyLuminanceFactor(FLinearColor(2.6f, 2.8f, 3.0f)); // a bright winter sky beside sunlit snow

	Sky = CreateDefaultSubobject<USkyLightComponent>(TEXT("Sky"));
	Sky->SetupAttachment(RootComponent);
	Sky->SetMobility(EComponentMobility::Movable);
	Sky->bRealTimeCapture = true;

	Haze = CreateDefaultSubobject<UExponentialHeightFogComponent>(TEXT("Haze"));
	Haze->SetupAttachment(RootComponent);
	Haze->SetFogDensity(0.01f);
}

void ATestCourse::Build(board::CourseId Id)
{
	for (USceneComponent* Piece : Pieces)
	{
		Piece->DestroyComponent();
	}
	Pieces.Reset();
	Course = MakeUnique<board::Course>(Id);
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
	// The haze is thickest low down, so it has to sit near the finish.
	Haze->SetWorldLocation(ToWorld(0.0, 0.0, Course->hill(Course->length, 0.0)));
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
	const bool bGroomed = Course->id != board::CourseId::TreeRun;
	const auto Slope = [this](double X, double Y)
	{
		constexpr double E = 0.05;
		return FVector((Course->hill(X - E, Y) - Course->hill(X + E, Y)) / (2 * E), (Course->hill(X, Y - E) - Course->hill(X, Y + E)) / (2 * E), 1.0).GetSafeNormal();
	};
	// Height of the drawn snow, which is flat between points a metre apart. The hill itself curves between them.
	const auto Drawn = [this](double X, double Y)
	{
		const double X0 = FMath::FloorToDouble(X), Y0 = FMath::FloorToDouble(Y), U = X - X0, V = Y - Y0;
		const double AlongY = Course->hill(X0, Y0 + 1.0), AlongX = Course->hill(X0 + 1.0, Y0);
		if (U + V <= 1.0)
		{
			const double Near = Course->hill(X0, Y0);
			return Near + U * (AlongX - Near) + V * (AlongY - Near);
		}
		const double Far = Course->hill(X0 + 1.0, Y0 + 1.0);
		return Far + (1.0 - U) * (AlongY - Far) + (1.0 - V) * (AlongX - Far);
	};
	constexpr int32 Across = static_cast<int32>(2 * Side), Along = static_cast<int32>(Strip);
	UMaterialInterface* Snow = URideLook::Material(ELook::Snow, this);
	UMaterialInterface* Lines = URideLook::Material(ELook::GroomLine, this);

	for (double Start = -Behind; Start < Course->length + Beyond; Start += Strip)
	{
		UProceduralMeshComponent* Mesh = AddSurface(true);
		FSheet Sheet;
		for (int32 I = 0; I <= Along; ++I)
		{
			for (int32 J = 0; J <= Across; ++J)
			{
				const double X = Start + I, Y = J - Side;
				Sheet.Add(ToWorld(X, Y, Course->hill(X, Y)), Slope(X, Y));
				if (I < Along && J < Across)
				{
					const int32 A = I * (Across + 1) + J;
					Sheet.Quad(A, A + 1, A + Across + 1, A + Across + 2);
				}
			}
		}
		const double Ice = Course->iceAt(Start + Strip / 2, 0.0);
		Sheet.Commit(Mesh, Ice > 0.0 ? URideLook::Material(ELook::Ice, this, static_cast<float>(Ice)) : Snow);
		if (!bGroomed)
		{
			continue;
		}

		// Thin groomer lines down the hill, lying just on the snow.
		FSheet Ribbons;
		const double Edge = board::Course::halfWidth;
		for (double Y = -Edge; Y <= Edge; Y += 0.5)
		{
			for (int32 I = 0; I <= 2 * Along; ++I) // half a metre at a time, to follow the creases in the snow
			{
				const double X = Start + I / 2.0;
				for (const double At : {Y, Y + 0.1})
				{
					Ribbons.Add(ToWorld(X, At, Drawn(X, At) + 0.008), Slope(X, At));
				}
				if (I < 2 * Along)
				{
					const int32 A = Ribbons.Points.Num() - 2;
					Ribbons.Quad(A, A + 1, A + 2, A + 3);
				}
			}
		}
		Ribbons.Commit(AddSurface(false), Lines); // no shadow, or each line gets a dark rim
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
	const ELook Look = bRock ? ELook::Rock : Feature.kind == board::Feature::Box ? ELook::Metal : ELook::GroomLine;
	Sheet.Commit(AddSurface(true), URideLook::Material(Look, this));
}

void ATestCourse::AddInstances(const TCHAR* Shape, ELook Look, const TArray<FTransform>& Places, bool bShadow)
{
	if (Places.IsEmpty())
	{
		return;
	}
	UHierarchicalInstancedStaticMeshComponent* Mesh = NewObject<UHierarchicalInstancedStaticMeshComponent>(this);
	Mesh->SetStaticMesh(URideLook::Shape(Shape));
	Mesh->SetupAttachment(RootComponent);
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mesh->SetCastShadow(bShadow);
	URideLook::Paint(Mesh, Look);
	Mesh->RegisterComponent();
	Mesh->AddInstances(Places, false, true);
	Pieces.Add(Mesh);
}

void ATestCourse::BuildTrees()
{
	TArray<FTransform> Trunks, Leaves;
	FRandomStream Random(7);
	const auto Plant = [&](double X, double Y)
	{
		const double Scale = Random.FRandRange(0.85f, 1.35f), Z = Course->hill(X, Y);
		Trunks.Emplace(FQuat::Identity, ToWorld(X, Y, Z + 0.9), FVector(0.5, 0.5, 2.4));
		Leaves.Emplace(FQuat::Identity, ToWorld(X, Y, Z + 1.5 + 2.75 * Scale), FVector(2.6, 2.6, 5.5) * Scale);
	};
	for (const board::Feature& Feature : Course->features)
	{
		if (Feature.kind == board::Feature::Trunk)
		{
			Plant((Feature.x0 + Feature.x1) / 2, (Feature.y0 + Feature.y1) / 2);
		}
	}
	for (int32 Index = 0; Index < 500; ++Index) // lining the sides, outside the course
	{
		const double Out = board::Course::halfWidth + 2.0 + Random.FRandRange(0.0f, 40.0f);
		Plant(Random.FRandRange(0.0f, 1.0f) * (Course->length + Beyond) - 10.0, Index % 2 ? Out : -Out);
	}
	AddInstances(TEXT("Cylinder"), ELook::Trunk, Trunks);
	AddInstances(TEXT("Cone"), ELook::Leaves, Leaves);
}

void ATestCourse::BuildPoles()
{
	TArray<FTransform> Red, Blue, Dark;
	const auto Pole = [this](TArray<FTransform>& Poles, double X, double Y)
	{
		Poles.Emplace(FQuat::Identity, ToWorld(X, Y, Course->hill(X, Y) + 0.9), FVector(0.1, 0.1, 1.8));
	};
	const bool bCross = Course->id == board::CourseId::BoarderCross;
	if (bCross)
	{
		for (double X = 14.0; X < Course->length; X += 13.75)
		{
			Pole(Red, X, Course->trackCentre(X) - 7.5);
			Pole(Blue, X, Course->trackCentre(X) + 7.5);
		}
	}
	for (int32 Index = -5; Index <= 5; ++Index) // the finish
	{
		Pole(Index % 2 ? Dark : Red, Course->length, (bCross ? Course->trackCentre(Course->length) : 0.0) + Index * 2.0);
	}
	AddInstances(TEXT("Cylinder"), ELook::RedPole, Red);
	AddInstances(TEXT("Cylinder"), ELook::BluePole, Blue);
	AddInstances(TEXT("Cylinder"), ELook::DarkPole, Dark);
}
