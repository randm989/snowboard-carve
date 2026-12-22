#include "TestSlope.h"

#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SkyAtmosphereComponent.h"
#include "Components/SkyLightComponent.h"
#include "Shapes.h"

namespace
{
	// Centimetres.
	constexpr double Length = 300000.0;
	constexpr double Width = 40000.0;
	constexpr double Thickness = 100.0;
	constexpr double AboveStart = 5000.0;
}

ATestSlope::ATestSlope()
{
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	Hill = CreateDefaultSubobject<USceneComponent>(TEXT("Hill"));
	Hill->SetupAttachment(RootComponent);

	Snow = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Snow"));
	Snow->SetupAttachment(Hill);
	Snow->SetCollisionProfileName(TEXT("BlockAll"));

	Grooves = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("Grooves"));
	Grooves->SetupAttachment(Hill);
	Grooves->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Grooves->SetCastShadow(false);

	Trees = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("Trees"));
	Trees->SetupAttachment(Hill);
	Trees->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	// A low, warm sun from ahead and to the side, so every groove and track throws a shadow.
	Sun = CreateDefaultSubobject<UDirectionalLightComponent>(TEXT("Sun"));
	Sun->SetupAttachment(RootComponent);
	Sun->SetMobility(EComponentMobility::Movable);
	Sun->SetRelativeRotation(FRotator(-20.0, 130.0, 0.0));
	Sun->SetIntensity(8.0f);
	Sun->SetAtmosphereSunLight(true);

	Atmosphere = CreateDefaultSubobject<USkyAtmosphereComponent>(TEXT("Atmosphere"));
	Atmosphere->SetupAttachment(RootComponent);

	Sky = CreateDefaultSubobject<USkyLightComponent>(TEXT("Sky"));
	Sky->SetupAttachment(RootComponent);
	Sky->SetMobility(EComponentMobility::Movable);
	Sky->bRealTimeCapture = true;

	Haze = CreateDefaultSubobject<UExponentialHeightFogComponent>(TEXT("Haze"));
	Haze->SetupAttachment(RootComponent);
	Haze->SetFogDensity(0.004f);
}

void ATestSlope::BeginPlay()
{
	Super::BeginPlay();

	Hill->SetRelativeRotation(FRotator(-Angle, 0.0, 0.0));

	const double Middle = Length / 2.0 - AboveStart;
	Snow->SetStaticMesh(Shapes::Load(TEXT("Cube")));
	Snow->SetRelativeLocation(FVector(Middle, 0.0, -Thickness / 2.0));
	Snow->SetRelativeScale3D(FVector(Length, Width, Thickness) / 100.0);
	Shapes::Paint(Snow, FLinearColor(0.82f, 0.87f, 0.95f));

	// Groomer lines down the hill, and cross lines for a sense of speed.
	Grooves->SetStaticMesh(Shapes::Load(TEXT("Cube")));
	for (double Y = -3000.0; Y <= 3000.0; Y += 50.0)
	{
		Grooves->AddInstance(FTransform(FQuat::Identity, FVector(Middle, Y, 0.0), FVector(Length / 100.0, 0.12, 0.015)));
	}
	for (double X = 0.0; X < Length - AboveStart; X += 1000.0)
	{
		Grooves->AddInstance(FTransform(FQuat::Identity, FVector(X, 0.0, 0.0), FVector(0.15, 60.0, 0.018)));
	}
	Shapes::Paint(Grooves, FLinearColor(0.60f, 0.70f, 0.86f));

	Trees->SetStaticMesh(Shapes::Load(TEXT("Cone")));
	FRandomStream Random(7);
	for (int32 Index = 0; Index < 1500; ++Index)
	{
		const double Side = Index % 2 ? 1.0 : -1.0;
		const double Height = Random.FRandRange(4.0f, 9.0f);
		const FVector Place(Random.FRandRange(0.0f, 1.0f) * (Length - AboveStart), Side * Random.FRandRange(3600.0f, 12000.0f), Height * 50.0);
		// Trees grow straight up, not square to the slope.
		Trees->AddInstance(FTransform(FRotator(Angle, 0.0, 0.0), Place, FVector(Height * 0.45, Height * 0.45, Height)));
	}
	Shapes::Paint(Trees, FLinearColor(0.03f, 0.08f, 0.05f));
}
