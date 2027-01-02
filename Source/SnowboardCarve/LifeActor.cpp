#include "LifeActor.h"

#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "ProceduralMeshComponent.h"
#include "RideLook.h"
#include "RideMeasure.h"
#include "RideSound.h"
#include "SceneryActor.h"
#include "Sound/SoundBase.h"

ALife::ALife()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PostUpdateWork; // like the scenery, which moves the lift
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	Mesh = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("Mesh"));
	Mesh->SetupAttachment(RootComponent);
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mesh->ComponentTags.Add(TEXT("life")); // for RideMeasure.h
}

void ALife::Build(const board::Course& Course, AScenery& InScenery, board::Blasts& Blasts)
{
	if (Scenery != &InScenery)
	{
		Scenery = &InScenery;
		AddTickPrerequisiteActor(Scenery);
	}
	Life = MakeUnique<board::Life>(Course, Scenery->GetAround());
	Life->setLight(Scenery->GetDaylight(), &Scenery->GetShadeMap());
	Life->blasts = &Blasts;
	if (Sounds.IsEmpty())
	{
		const URideSound* Set = GetDefault<URideSound>();
		Sounds = {Set->Flutter.LoadSynchronous(), Set->Flump.LoadSynchronous(), Set->Call.LoadSynchronous(), Set->Blast.LoadSynchronous(), Set->Snapped.LoadSynchronous()};
	}
}

void ALife::Clear()
{
	Life.Reset();
	Under = nullptr;
	Mesh->SetVisibility(false);
}

void ALife::Calm()
{
	if (Life)
	{
		Life->gusts.tune.most = 0;
		Life->gusts.clear();
	}
}

void ALife::SetBank(const board::Vec3& From, const board::Vec3& Way, double Age)
{
	if (Life)
	{
		Life->bank(From, Way, Age);
	}
}

void ALife::Restored()
{
	if (Life)
	{
		Life->restored();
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
	const FTimedWork Timed(EWork::Life);
	if (!Life)
	{
		return;
	}
	Life->breathe(Animator, State);
	Life->update(State, Snow, DeltaSeconds);
	Scenery->Sway(Life->gusts.shaken);
	Scenery->FoldTrees(Life->blasts->snaps.bent);
	Under = &Snow;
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

void ALife::Tick(float DeltaSeconds)
{
	const FTimedWork Timed(EWork::Life);
	Super::Tick(DeltaSeconds);
	if (Life && Under)
	{
		Life->emptyChair = EmptyChair;
		Life->emptyAlso.assign(TakenChairs.GetData(), TakenChairs.GetData() + TakenChairs.Num());
		Life->setLight(Scenery->GetDaylight(), &Scenery->GetShadeMap()); // the day goes by
		Life->draw(*Under, Scenery->GetLiftSeconds());
		Under = nullptr;
		Show(static_cast<int32>(Life->mesh.vertices.size()));
	}
}

/** Sends the triangles to the screen. */
void ALife::Show(int32 Count)
{
	TRACE_CPUPROFILER_EVENT_SCOPE(HeelsideSendLife);
	const std::vector<board::Shape::Vertex>& Corners = Life->mesh.vertices;
	Mesh->SetVisibility(Count > 0);
	if (Count == 0)
	{
		return;
	}
	// The corners not in use all sit on the first one. Making the mesh anew costs more than changing it, so room is added in large
	// steps, and only given back once most of it has been idle for a while, as after a blast.
	Idle = Count < Points.Num() / 3 ? Idle + 1 : 0;
	int32 Room = Points.Num();
	if (Count > Room || (Idle > 120 && Room > 9216))
	{
		Room = FMath::DivideAndRoundUp(Count + Count / 2, 3072) * 3072;
		Idle = 0;
	}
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
