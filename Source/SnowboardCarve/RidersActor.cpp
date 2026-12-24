#include "RidersActor.h"

#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "ProceduralMeshComponent.h"
#include "RideFilm.h"
#include "RideLook.h"
#include "SceneryActor.h"

static FString GhostsFile()
{
	return FPaths::ProjectSavedDir() / TEXT("BestRides.bin");
}

static FString LinesFile()
{
	return FPaths::ProjectSavedDir() / TEXT("MountainLines.bin");
}

ARiders::ARiders()
{
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	People = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("People"));
	Tracks = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("Tracks"));
	Cast = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("Cast"));
	for (UProceduralMeshComponent* Mesh : {People.Get(), Tracks.Get(), Cast.Get()})
	{
		Mesh->SetupAttachment(RootComponent);
		Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Mesh->SetCastShadow(false);
	}
	Cast->SetHiddenInGame(true);
	Cast->SetCastHiddenShadow(true);
}

void ARiders::Build(const board::Course& Course, const AScenery& Scenery)
{
	if (!Ghosts)
	{
		Ghosts = MakeUnique<board::Ghosts>();
		TArray<uint8> Bytes;
		if (FFileHelper::LoadFileToArray(Bytes, *GhostsFile(), FILEREAD_Silent) && !Ghosts->load(Bytes.GetData(), static_cast<size_t>(Bytes.Num())))
		{
			UE_LOG(LogTemp, Warning, TEXT("Could not read %s. Your best rides start afresh."), *GhostsFile());
		}
	}
	static bool bLinesRead = false;
	if (Course.mountain && !bLinesRead)
	{
		bLinesRead = true;
		TArray<uint8> Bytes;
		if (FFileHelper::LoadFileToArray(Bytes, *LinesFile(), FILEREAD_Silent) && !board::oldTracks().load(Bytes.GetData(), static_cast<size_t>(Bytes.Num())))
		{
			UE_LOG(LogTemp, Warning, TEXT("Could not read %s. The mountain starts without your old lines."), *LinesFile());
		}
	}
	Hill = &Course;
	Riders = MakeUnique<board::Riders>(Course);
	Land = &Scenery;
	Riders->setLight(Scenery.GetDaylight(), &Scenery.GetShadeMap());
	Voices = board::Voices(static_cast<uint32>(FMath::Rand())); // or every game would open with the same words
	TrackVersion = -1;
}

void ARiders::Clear()
{
	KeepGhosts(); // while the course they were ridden on still stands
	KeepLines();
	Hill = nullptr;
	Riders.Reset();
	Beside.Reset();
	Voices.reset();
	People->SetVisibility(false);
	Tracks->SetVisibility(false);
	Cast->SetCastShadow(false);
}

void ARiders::Restart(const board::State& State, bool bEmpty, bool bFree)
{
	if (Riders)
	{
		Riders->reset(State, bEmpty);
		Voices.reset();
		KeepLines();
		Ghosts->begin(*Hill, bFree);
		KeepNew();
	}
}

void ARiders::Restored(const board::State& State, double RideSeconds)
{
	if (Riders)
	{
		Riders->restored(State);
		Voices.reset();
		Ghosts->returned(RideSeconds);
	}
}

void ARiders::StepGhost(const board::State& State, const board::Input& Input, bool bGoofy, bool bShow, double StepSeconds)
{
	if (Ghosts)
	{
		Ghosts->on = bShow;
		Ghosts->step(State, Input, bGoofy, StepSeconds);
	}
}

void ARiders::SetVisiting(bool bVisiting)
{
	if (Ghosts)
	{
		Ghosts->visit(bVisiting);
	}
}

/** Keeps the lines of the last few rides on the mountain, the one that has just ended too. */
void ARiders::KeepLines()
{
	if (!Riders || FRideFilm::IsOn()) // that ride was kept when it was ridden
	{
		return;
	}
	Riders->keepLine();
	if (!board::oldTracks().changed)
	{
		return;
	}
	board::oldTracks().changed = false;
	const std::vector<uint8_t> Bytes = board::oldTracks().save();
	if (!FFileHelper::SaveArrayToFile(TArrayView<const uint8>(Bytes.data(), static_cast<int32>(Bytes.size())), *LinesFile()))
	{
		UE_LOG(LogTemp, Warning, TEXT("Could not write %s."), *LinesFile());
	}
}

/** The ride is over: keep it if it is the best yet. */
void ARiders::KeepGhosts()
{
	if (Ghosts)
	{
		Ghosts->over();
		KeepNew();
	}
}

void ARiders::KeepNew()
{
	if (!Ghosts->changed || FRideFilm::IsOn())
	{
		return;
	}
	Ghosts->changed = false;
	const std::vector<uint8_t> Bytes = Ghosts->save();
	if (!FFileHelper::SaveArrayToFile(TArrayView<const uint8>(Bytes.data(), static_cast<int32>(Bytes.size())), *GhostsFile()))
	{
		UE_LOG(LogTemp, Warning, TEXT("Could not write %s."), *GhostsFile());
	}
}

void ARiders::EndPlay(const EEndPlayReason::Type Reason)
{
	if (Hill)
	{
		KeepGhosts();
		KeepLines();
	}
	Super::EndPlay(Reason);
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

void ARiders::StepFriends(board::Company& Friends, board::Snow& Snow, double Now, double StepSeconds)
{
	if (Riders)
	{
		Friends.step(Now, StepSeconds, *Hill, *Riders, Snow);
	}
}

void ARiders::Moved(const board::State& State)
{
	if (Riders)
	{
		Riders->restored(State);
	}
}

void ARiders::PoseBeside(const board::LiftRide& Lift, const board::Tuning& Tuning, double DeltaSeconds)
{
	if (!Lift.companion() || !Hill)
	{
		Beside.Reset();
		return;
	}
	if (!Beside)
	{
		Beside = MakeUnique<rider::Animator>();
		Beside->lively = false;
	}
	board::Input Theirs;
	BesideState = Lift.companionState(*Hill, Theirs, BesideSeed);
	Beside->goofy = board::LiftRide::goofy(BesideSeed);
	Beside->update(BesideState, Theirs, Tuning, DeltaSeconds, false, Hill);
}

void ARiders::Draw(board::Snow& Snow, board::Company* Friends, const FVector& Eye, const FVector& Way, double DeltaSeconds, double Blend)
{
	if (!Riders)
	{
		return;
	}
	const board::Vec3 From{Eye.X / 100.0, Eye.Y / 100.0, Eye.Z / 100.0}, Ahead{Way.X, Way.Y, Way.Z};
	if (Land)
	{
		Riders->setLight(Land->GetDaylight(), &Land->GetShadeMap()); // the day goes by
		Riders->hours = Land->GetHours();							 // and the snowcats set out by it
	}
	Riders->draw(Snow, From, Ahead, DeltaSeconds, Blend);
	if (Friends)
	{
		Friends->draw(*Riders, Snow, *Hill, From, Ahead, DeltaSeconds, Blend);
	}
	if (Beside)
	{
		Riders->drawGuest(*Beside, board::LiftRide::clothes(BesideSeed), BesideState, 0.0, Snow, From);
	}
	Ghosts->draw(Riders->mesh, From, DeltaSeconds, Blend);
	Voices.update(*Riders, Riders->playerState(), DeltaSeconds);
	Riders->events.clear();
	Show(People, Riders->mesh, PeopleRoom);
	Cast->SetCastShadow(!Riders->cast.indices.empty()); // hiding it would not stop its shadow
	Show(Cast, Riders->cast, CastRoom);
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
		float Paint[3];
		scarf::color(Corner.tone, Paint);
		Colors[Index] = FColor(static_cast<uint8>(255.0f * Paint[0]), static_cast<uint8>(255.0f * Paint[1]), static_cast<uint8>(255.0f * Paint[2]));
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
