#include "RidersActor.h"

#include "Async/ParallelFor.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "QuickMesh.h"
#include "RideFilm.h"
#include "RideLook.h"
#include "RideMeasure.h"
#include "SceneryActor.h"

static FString GhostsFile()
{
	return FPaths::ProjectSavedDir() / TEXT("BestRides.bin");
}

static FString LinesFile()
{
	return FPaths::ProjectSavedDir() / TEXT("MountainLines.bin");
}

/** The triangles between two rows of Across corners. */
static TArray<uint32> Strip(uint32 Across)
{
	TArray<uint32> Joins;
	for (uint32 A = 0, B = Across; A + 1 < Across; ++A, ++B)
	{
		Joins.Append({A, A + 1, B, A + 1, B + 1, B});
	}
	return Joins;
}

ARiders::ARiders()
{
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	People = CreateDefaultSubobject<UQuickMesh>(TEXT("People"));
	Tracks = CreateDefaultSubobject<UQuickMesh>(TEXT("Tracks"));
	FarTracks = CreateDefaultSubobject<UQuickMesh>(TEXT("FarTracks"));
	Cast = CreateDefaultSubobject<UQuickMesh>(TEXT("Cast"));
	for (UQuickMesh* Mesh : {People.Get(), Tracks.Get(), FarTracks.Get(), Cast.Get()})
	{
		Mesh->SetupAttachment(RootComponent);
		Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Mesh->SetCastShadow(false);
		Mesh->ComponentTags.Add(TEXT("people")); // for RideMeasure.h
	}
	Tracks->SetUnit(2 * 11, Strip(11));
	FarTracks->SetUnit(2 * 2, Strip(2));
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
	Crew.clear();
	Riders = MakeUnique<board::Riders>(Course);
	Riders->trails.spread = [](size_t Parts, const std::function<void(size_t)>& Do)
	{
		ParallelFor(static_cast<int32>(Parts), [&Do](int32 Part) { Do(static_cast<size_t>(Part)); });
	};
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
	Behind.Reset();
	Voices.reset();
	People->SetVisibility(false);
	Tracks->SetVisibility(false);
	FarTracks->SetVisibility(false);
	Cast->SetCastShadow(false);
}

void ARiders::Restart(const board::State& State, bool bEmpty, bool bFree, bool bRivals)
{
	if (Riders)
	{
		Riders->rivals = bRivals;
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
	if (!Riders || FRideFilm::IsOn() || FRideMeasure::IsOn()) // that ride was kept when it was ridden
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
	if (!Ghosts->changed || FRideFilm::IsOn() || FRideMeasure::IsOn())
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
	const FTimedWork Timed(EWork::People);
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

void ARiders::Moved(const board::State& State, bool bFell)
{
	if (Riders)
	{
		Riders->restored(State, bFell);
	}
}

void ARiders::PoseBeside(const board::LiftRide& Lift, const board::Tuning& Tuning, double DeltaSeconds)
{
	const int32 Others = Hill ? Lift.alsoCount() : 0;
	if (Behind.Num() != Others)
	{
		Behind.Reset();
		for (int32 Index = 0; Index < Others; ++Index)
		{
			Behind.Add(MakeUnique<FSeated>());
			Behind[Index]->Body.lively = false;
		}
	}
	for (int32 Index = 0; Index < Others; ++Index)
	{
		FSeated& One = *Behind[Index];
		board::Input Hands;
		One.State = Lift.alsoState(*Hill, Index, Hands);
		One.Wears = Lift.also[static_cast<size_t>(Index)].wears;
		One.Body.goofy = Lift.also[static_cast<size_t>(Index)].goofy;
		One.Body.posesPerSecond = Riders && Riders->ones ? 0.0 : 12.0;
		One.Body.update(One.State, Hands, Tuning, DeltaSeconds, false, Hill);
	}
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
	Beside->goofy = Lift.theirGoofy();
	BesideWears = Lift.theirClothes();
	Beside->update(BesideState, Theirs, Tuning, DeltaSeconds, false, Hill);
}

void ARiders::Draw(board::Snow& Snow, board::Company* Friends, const FVector& Eye, const FVector& Way, double DeltaSeconds, double Blend)
{
	const FTimedWork Timed(EWork::DrawPeople);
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
	{
		TRACE_CPUPROFILER_EVENT_SCOPE(HeelsidePaintPeople);
		Riders->draw(Snow, From, Ahead, DeltaSeconds, Blend);
	}
	if (Friends)
	{
		Friends->draw(*Riders, Snow, *Hill, From, Ahead, DeltaSeconds, Blend);
	}
	if (Beside)
	{
		Riders->drawGuest(*Beside, BesideWears, BesideState, 0.0, Snow, From);
	}
	for (const TUniquePtr<FSeated>& One : Behind)
	{
		Riders->drawGuest(One->Body, One->Wears, One->State, 0.0, Snow, From);
	}
	static const board::Tuning Plain;
	Crew.draw(*Riders, *Hill, Snow, Plain, Riders->playerState(), From, DeltaSeconds);
	Ghosts->draw(Riders->mesh, From, DeltaSeconds, Blend);
	Voices.update(*Riders, Riders->playerState(), DeltaSeconds);
	Riders->events.clear();
	TRACE_CPUPROFILER_EVENT_SCOPE(HeelsideSendPeople);
	Show(*People, Riders->mesh);
	Cast->SetCastShadow(!Riders->cast.indices.empty()); // hiding it would not stop its shadow
	Show(*Cast, Riders->cast);
	if (TrackVersion != Riders->trails.version)
	{
		TRACE_CPUPROFILER_EVENT_SCOPE(HeelsideSendTracks);
		TrackVersion = Riders->trails.version;
		ShowRows(*Tracks, 11, Riders->trails.banks);
		ShowRows(*FarTracks, 2, Riders->trails.bands);
	}
}

/** Sends Count corners to the screen. Corner(Index) gives one. */
template <class CornerType>
static void Fill(UQuickMesh& Mesh, int32 Count, const CornerType& Corner)
{
	constexpr int32 Some = 3072; // for one processor core at a time
	const TSharedRef<FQuickCorners> Corners = Mesh.Borrow(Count);
	const int32 Parts = FMath::DivideAndRoundUp(Count, Some);
	ParallelFor(Parts, [&](int32 Part)
	{
		for (int32 Index = Part * Some; Index < FMath::Min(Count, (Part + 1) * Some); ++Index)
		{
			const board::Shape::Vertex& Vertex = Corner(Index);
			float Paint[3];
			scarf::color(Vertex.tone, Paint);
			Corners->Set(Index, FVector3f(Vertex.x, Vertex.y, Vertex.z) * 100.0f, FVector3f(Vertex.nx, Vertex.ny, Vertex.nz),
				FColor(static_cast<uint8>(255.0f * Paint[0]), static_cast<uint8>(255.0f * Paint[1]), static_cast<uint8>(255.0f * Paint[2])));
		}
	}, Parts < 3 ? EParallelForFlags::ForceSingleThread : EParallelForFlags::None);
	if (Count > 0 && !Mesh.OverrideMaterials.Num())
	{
		Mesh.SetMaterial(0, GetDefault<URideLook>()->Prop.LoadSynchronous());
	}
	Mesh.Send(Corners);
}

void ARiders::Show(UQuickMesh& Mesh, const board::Shape& Shape)
{
	Fill(Mesh, static_cast<int32>(Shape.indices.size()), [&](int32 Index) -> const board::Shape::Vertex& { return Shape.vertices[Shape.indices[Index]]; });
}

/** Tracks are strips between two rows of Across corners, which the triangles share. */
void ARiders::ShowRows(UQuickMesh& Mesh, int32 Across, const std::vector<std::array<unsigned, 2>>& Strips)
{
	const std::vector<board::Shape::Vertex>& Vertices = Riders->trails.mesh.vertices;
	Fill(Mesh, static_cast<int32>(Strips.size()) * 2 * Across, [&](int32 Index) -> const board::Shape::Vertex&
	{
		return Vertices[Strips[Index / (2 * Across)][Index / Across % 2] + Index % Across];
	});
}
