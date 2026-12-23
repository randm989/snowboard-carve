#include "LifeActor.h"

#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "ProceduralMeshComponent.h"
#include "RideLook.h"
#include "RideSound.h"
#include "Sound/SoundBase.h"

ALife::ALife()
{
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	Mesh = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("Mesh"));
	Mesh->SetupAttachment(RootComponent);
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mesh->SetCastShadow(false);
}

void ALife::Build(const board::Course& Course, const board::Scenery& Around)
{
	Life = MakeUnique<board::Life>(Course, Around);
	if (Sounds.IsEmpty())
	{
		const URideSound* Set = GetDefault<URideSound>();
		Sounds = {Set->Flutter.LoadSynchronous(), Set->Flump.LoadSynchronous(), Set->Call.LoadSynchronous()};
	}
}

void ALife::SetLight(const board::Daylight& Day, const board::ShadeMap& Shade)
{
	if (Life)
	{
		Life->setLight(Day, &Shade);
	}
}

void ALife::Restart(const board::State& State)
{
	if (Life)
	{
		Life->reset(State);
	}
}

void ALife::Update(const rider::Animator& Animator, const board::State& State, board::Snow& Snow, double DeltaSeconds, float Volume)
{
	if (!Life)
	{
		return;
	}
	Life->breathe(Animator, State);
	Life->update(State, Snow, DeltaSeconds);
	// The chairs move twelve times a second, on world time (SceneryActor.cpp), so whoever sits in them does too.
	Life->draw(Snow, LiftSeconds);
	Show();
	for (int32 Index = 0; Index < Sounds.Num(); ++Index)
	{
		const float Loud = static_cast<float>(Life->heard[Index]) * Volume;
		if (Sounds[Index] && Loud > 0.01f)
		{
			UGameplayStatics::PlaySound2D(this, Sounds[Index], Loud);
		}
	}
	Life->hush();
}

void ALife::Show()
{
	const std::vector<board::Shape::Vertex>& Corners = Life->mesh.vertices;
	const int32 Count = static_cast<int32>(Corners.size());
	Mesh->SetVisibility(Count > 0);
	if (Count == 0)
	{
		return;
	}
	// Room is only ever added, and the corners not in use all sit on the first one.
	const int32 Room = FMath::Max(Points.Num(), FMath::DivideAndRoundUp(Count, 3072) * 3072);
	const bool bGrown = Room != Points.Num();
	Points.SetNumUninitialized(Room);
	Normals.SetNumUninitialized(Room);
	Colors.SetNumUninitialized(Room);
	for (int32 Index = 0; Index < Room; ++Index)
	{
		const board::Shape::Vertex& Corner = Corners[Index < Count ? Index : 0];
		Points[Index] = FVector(Corner.x, Corner.y, Corner.z) * 100.0;
		Normals[Index] = FVector(Corner.nx, Corner.ny, Corner.nz);
		const uint8 Tone = static_cast<uint8>(255.0f * FMath::Clamp(Corner.tone, 0.0f, 1.0f));
		Colors[Index] = FColor(Tone, Tone, Tone);
	}
	if (!bGrown)
	{
		Mesh->UpdateMeshSection(0, Points, Normals, TArray<FVector2D>(), Colors, TArray<FProcMeshTangent>());
		return;
	}
	TArray<int32> Triangles;
	Triangles.SetNumUninitialized(Room);
	for (int32 Index = 0; Index < Room; ++Index)
	{
		Triangles[Index] = Index;
	}
	Mesh->CreateMeshSection(0, Points, Triangles, Normals, TArray<FVector2D>(), Colors, TArray<FProcMeshTangent>(), false);
	Mesh->SetMaterial(0, GetDefault<URideLook>()->Prop.LoadSynchronous());
}
