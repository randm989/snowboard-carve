#include "RidersActor.h"

#include "ProceduralMeshComponent.h"
#include "RideLook.h"
#include "SceneryActor.h"

ARiders::ARiders()
{
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	People = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("People"));
	Tracks = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("Tracks"));
	for (UProceduralMeshComponent* Mesh : {People.Get(), Tracks.Get()})
	{
		Mesh->SetupAttachment(RootComponent);
		Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Mesh->SetCastShadow(false);
	}
}

void ARiders::Build(const board::Course& Course, const AScenery& Scenery)
{
	Riders = MakeUnique<board::Riders>(Course);
	Riders->setLight(board::daylights[Scenery.GetDaylight()], &Scenery.GetShadeMap());
	TrackVersion = -1;
}

void ARiders::Clear()
{
	Riders.Reset();
	People->SetVisibility(false);
	Tracks->SetVisibility(false);
}

void ARiders::Restart(const board::State& State, bool bAlone)
{
	if (Riders)
	{
		Riders->reset(State, bAlone);
	}
}

void ARiders::Restored(const board::State& State)
{
	if (Riders)
	{
		Riders->restored(State);
	}
}

bool ARiders::Step(board::State& State, const board::Tuning& Tuning, const board::Ground& Ground, board::Snow& Snow, double StepSeconds)
{
	if (!Riders)
	{
		return false;
	}
	Riders->step(State, Tuning, Ground, Snow, StepSeconds);
	const bool bStruck = Riders->struck;
	Riders->struck = false;
	State.leanRate += Riders->nudge;
	Riders->nudge = 0.0;
	return bStruck;
}

void ARiders::Draw(board::Snow& Snow, const FVector& Eye, const FVector& Way, double DeltaSeconds, double Blend)
{
	if (!Riders)
	{
		return;
	}
	Riders->draw(Snow, {Eye.X / 100.0, Eye.Y / 100.0, Eye.Z / 100.0}, {Way.X, Way.Y, Way.Z}, DeltaSeconds, Blend);
	Riders->events.clear(); // voices will be chosen from these
	Show(People, Riders->mesh, PeopleRoom);
	if (TrackVersion != Riders->trails.version)
	{
		TrackVersion = Riders->trails.version;
		Show(Tracks, Riders->trails.mesh, TrackRoom);
	}
}

/** Sends the triangles to the screen, three corners each. */
void ARiders::Show(UProceduralMeshComponent* Mesh, const board::Shape& Shape, int32& Room)
{
	const int32 Count = static_cast<int32>(Shape.indices.size());
	Mesh->SetVisibility(Count > 0);
	if (Count == 0)
	{
		return;
	}
	// Room is only ever added, and the corners not in use all sit on the first one.
	const int32 Needed = FMath::Max(Room, FMath::DivideAndRoundUp(Count, 3072) * 3072);
	const bool bGrown = Needed != Room;
	Room = Needed;
	Points.SetNumUninitialized(Room);
	Normals.SetNumUninitialized(Room);
	Colors.SetNumUninitialized(Room);
	for (int32 Index = 0; Index < Room; ++Index)
	{
		const board::Shape::Vertex& Corner = Shape.vertices[Shape.indices[Index < Count ? Index : 0]];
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
