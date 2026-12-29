#include "MountainStream.h"

#include "Components/InstancedStaticMeshComponent.h"
#include "Async/Async.h"
#include "Async/ParallelFor.h"
#include "Courses.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "HAL/PlatformTime.h"
#include "Misc/App.h"
#include "Misc/CoreDelegates.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "ProceduralMeshComponent.h"
#include "RideFilm.h"
#include "RideLook.h"
#include "ShapeMesh.h"
#include "UObject/UObjectGlobals.h"

namespace
{
	// Metres.
	constexpr double FinestTile = 16.0;
	constexpr int32 TopLevel = 5, Grid = 32;  // the widest tile is 512 m; each is this many cells across
	constexpr double Detail = 1.5;			  // a tile is split when it is closer than this many of its widths
	constexpr double JoinSlack = 1.15;			  // and joined again a little further out
	constexpr double TreeCell = 64.0, TreesIn = 200.0, TreesOut = 240.0;
	constexpr int32 SquaresInCell = 4, CellsInFar = 2; // each way
	constexpr double FarTile = 128.0;
	constexpr double FarEnd = 1250.0; // the ink pass leaves bare paper beyond 1190 m
	constexpr double GroundEnd = 1300.0;
	constexpr double Jump = 100.0;	  // the eye never moves this far in a frame by riding
	constexpr int32 WorkAFrame = 2400;				  // corners of mesh: two squares of ground, or part of the forest
	constexpr int32 TreesCost = 900, ClearCost = 900; // what a kind of tree in a cell, and taking a cell down, count as
	constexpr int32 SpareTreesKept = 10, SpareMeshesKept = 16;
	constexpr int32 NewCost = 900;	  // making a component
	constexpr double LongFrame = 0.025; // seconds; longer ones are written to the log with what was done in them
	constexpr double TidyAfter = 60.0;	  // seconds between throwing away unused objects, which is done between rides

	static_assert(TreeCell == SquaresInCell * board::Mountain::treeTile && FarTile == CellsInFar * TreeCell);

	/** From a spot to the nearest side of a square, 0 inside it. */
	double Away(const FVector2D& Eye, const FIntPoint& At, double Size)
	{
		const double X = FMath::Max3(At.X * Size - Eye.X, Eye.X - (At.X + 1) * Size, 0.0);
		const double Y = FMath::Max3(At.Y * Size - Eye.Y, Eye.Y - (At.Y + 1) * Size, 0.0);
		return FMath::Sqrt(X * X + Y * Y);
	}

	/** Every point round the outside of a tile once, starting along X so that the skirt faces out. */
	TArray<FIntPoint> Outline()
	{
		TArray<FIntPoint> Round;
		for (int32 N = 0; N < Grid; ++N)
		{
			Round.Emplace(N, 0);
		}
		for (int32 N = 0; N < Grid; ++N)
		{
			Round.Emplace(Grid, N);
		}
		for (int32 N = Grid; N > 0; --N)
		{
			Round.Emplace(N, Grid);
		}
		for (int32 N = Grid; N > 0; --N)
		{
			Round.Emplace(0, N);
		}
		return Round;
	}

	/** A square of ground, with a skirt hanging from its sides to hide the gaps beside coarser ones. */
	TSharedPtr<FMountainMesh> MakeGround(const board::Mountain& Mountain, int32 Level, const FIntPoint& At)
	{
		const double Size = FinestTile * (1 << Level), Cell = Size / Grid;
		const double X0 = At.X * Size, Y0 = At.Y * Size, Z0 = Mountain.bare(X0 + Size / 2, Y0 + Size / 2);
		// Worn lines are narrower than the wide cells, which would catch only odd points of them.
		const bool bWorn = Cell <= 2.0;
		const auto Hill = [&](double X, double Y) { return bWorn ? Mountain.hill(X, Y) : Mountain.broad(X, Y); };
		const double E = FMath::Max(0.25, Cell / 2);

		TSharedPtr<FMountainMesh> Sheet = MakeShared<FMountainMesh>();
		Sheet->Origin = FVector(X0, Y0, Z0) * 100.0;
		const TArray<FIntPoint> Round = Outline();
		constexpr int32 Row = Grid + 1;
		Sheet->Points.Reserve(Row * Row + Round.Num());
		Sheet->Normals.Reserve(Row * Row + Round.Num());
		Sheet->Colors.Reserve(Row * Row + Round.Num());
		Sheet->Beds.Reserve(Row * Row + Round.Num());
		Sheet->Triangles.Reserve((Grid * Grid + Round.Num()) * 6);
		for (int32 I = 0; I < Row; ++I)
		{
			for (int32 J = 0; J < Row; ++J)
			{
				const double X = X0 + I * Cell, Y = Y0 + J * Cell;
				Sheet->Points.Emplace(I * Cell * 100.0, J * Cell * 100.0, (Hill(X, Y) - Z0) * 100.0);
				Sheet->Normals.Add(FVector((Hill(X - E, Y) - Hill(X + E, Y)) / (2 * E), (Hill(X, Y - E) - Hill(X, Y + E)) / (2 * E), 1.0).GetSafeNormal());
				Sheet->Colors.Add(FColor(static_cast<uint8>(255.0 * Mountain.iceAt(X, Y)), 0, static_cast<uint8>(255.0 * Mountain.shown(X, Y)), static_cast<uint8>(255.0 * Mountain.firmAt(X, Y))));
				Sheet->Beds.Add(X, Y);
				if (I < Grid && J < Grid)
				{
					const int32 A = I * Row + J;
					Sheet->Triangles.Append({A, A + 1, A + Row, A + 1, A + Row + 1, A + Row});
				}
			}
		}
		const double Drop = (0.3 + 0.6 * Cell) * 100.0;
		const int32 Hem = Sheet->Points.Num();
		for (int32 N = 0; N < Round.Num(); ++N)
		{
			const int32 Next = (N + 1) % Round.Num();
			const int32 Top = Round[N].X * Row + Round[N].Y, NextTop = Round[Next].X * Row + Round[Next].Y;
			const FVector Point = Sheet->Points[Top] - FVector(0.0, 0.0, Drop), Normal = Sheet->Normals[Top];
			const FColor Color = Sheet->Colors[Top];
			Sheet->Points.Add(Point);
			Sheet->Normals.Add(Normal);
			Sheet->Colors.Add(Color);
			Sheet->Beds.Repeat(Top);
			Sheet->Triangles.Append({Hem + N, Top, Hem + Next, Top, NextTop, Hem + Next});
		}
		return Sheet;
	}

	void AddCone(FMountainMesh& Sheet, const FVector& Foot, double Height, double Radius, double Turn)
	{
		constexpr int32 Sides = 4;
		const int32 First = Sheet.Points.Num();
		for (int32 N = 0; N < Sides; ++N)
		{
			const FVector Out(FMath::Cos(Turn + N * UE_DOUBLE_HALF_PI), FMath::Sin(Turn + N * UE_DOUBLE_HALF_PI), 0.0);
			Sheet.Points.Add(Foot + Out * Radius);
			Sheet.Normals.Add((Out * Height + FVector(0.0, 0.0, Radius)).GetSafeNormal());
			Sheet.Triangles.Append({First + N, First + Sides, First + (N + 1) % Sides});
		}
		Sheet.Points.Add(Foot + FVector(0.0, 0.0, Height));
		Sheet.Normals.Add(FVector::UpVector);
	}

	void AddStick(FMountainMesh& Sheet, const FVector& From, const FVector& To, double Radius)
	{
		constexpr int32 Sides = 3;
		const int32 First = Sheet.Points.Num();
		for (int32 N = 0; N < Sides; ++N)
		{
			const FVector Out(FMath::Cos(N * UE_DOUBLE_TWO_PI / Sides), FMath::Sin(N * UE_DOUBLE_TWO_PI / Sides), 0.0);
			Sheet.Points.Add(From + Out * Radius);
			Sheet.Normals.Add(Out);
			Sheet.Triangles.Append({First + N, First + Sides, First + (N + 1) % Sides});
		}
		Sheet.Points.Add(To);
		Sheet.Normals.Add(FVector::UpVector);
	}

	/** A tree without needles: a trunk, and for a birch a few long twigs. */
	void AddBare(FMountainMesh& Sheet, const board::Tree& Tree, const FVector& Foot, double Height, double Turn, int32 Thin)
	{
		const double Radius = (Tree.kind == board::Scenery::BurntTree ? 0.04 : 0.024) * Height * FMath::Sqrt(static_cast<double>(Thin));
		const double Lean = Tree.kind == board::Scenery::BurntTree ? 0.06 * Height : 0.0;
		AddStick(Sheet, Foot, Foot + FVector(Lean * FMath::Cos(Turn), Lean * FMath::Sin(Turn), Height), Radius); // as tall as the near one, or it would shrink as you come up to it
		for (int32 N = 0; N < 3 && Tree.kind == board::Scenery::Birch && Thin < 4; ++N)
		{
			const double Way = Turn + N * 2.4;
			const FVector From = Foot + FVector(0.0, 0.0, Height * (0.35 + 0.13 * N));
			AddStick(Sheet, From, From + FVector(0.17 * FMath::Cos(Way), 0.17 * FMath::Sin(Way), 0.24) * Height, 0.5 * Radius);
		}
	}

	/** The trees of a far tile as cones. Without has a bit for each cell to leave out, and one tree in Thin is kept. */
	TSharedPtr<FMountainMesh> MakeFar(const board::Mountain& Mountain, const FIntPoint& At, uint32 Without, int32 Thin, const TArray<FVector2D>& Sizes)
	{
		constexpr int32 Squares = SquaresInCell * CellsInFar;
		const double X0 = At.X * FarTile, Y0 = At.Y * FarTile, Z0 = Mountain.bare(X0 + FarTile / 2, Y0 + FarTile / 2);
		TSharedPtr<FMountainMesh> Sheet = MakeShared<FMountainMesh>();
		Sheet->Origin = FVector(X0, Y0, Z0) * 100.0;
		const double Wider = FMath::Sqrt(static_cast<double>(Thin)); // so that a thinned forest covers as much
		for (int32 I = 0; I < Squares; ++I)
		{
			for (int32 J = 0; J < Squares; ++J)
			{
				if ((Without >> (I / SquaresInCell * CellsInFar + J / SquaresInCell)) & 1u)
				{
					continue;
				}
				for (const board::Tree& Tree : Mountain.treesIn(At.X * Squares + I, At.Y * Squares + J))
				{
					if (Tree.turn * Thin >= 1.0f || Sizes.IsEmpty())
					{
						continue;
					}
					const FVector2D Shape = Sizes[FMath::Min<int32>(Tree.kind, Sizes.Num() - 1)] * Tree.size;
					const FVector Foot = FVector(Tree.x - X0, Tree.y - Y0, Mountain.bare(Tree.x, Tree.y) - Z0) * 100.0;
					const double Radius = Shape.Y * Wider, Turn = Tree.turn * Thin * UE_DOUBLE_HALF_PI;
					if (Tree.kind >= board::Scenery::BurntTree)
					{
						AddBare(*Sheet, Tree, Foot, Shape.X, Tree.turn * UE_DOUBLE_TWO_PI, Thin);
						continue;
					}
					if (Thin > 1)
					{
						AddCone(*Sheet, Foot + FVector(0.0, 0.0, 0.1 * Shape.X), 0.9 * Shape.X, Radius, Turn);
						continue;
					}
					AddCone(*Sheet, Foot + FVector(0.0, 0.0, 0.1 * Shape.X), 0.6 * Shape.X, Radius, Turn);
					AddCone(*Sheet, Foot + FVector(0.0, 0.0, 0.42 * Shape.X), 0.58 * Shape.X, 0.65 * Radius, Turn + 0.7);
				}
			}
		}
		return Sheet;
	}

	TSharedPtr<FTreePlaces> PlaceTrees(const board::Mountain& Mountain, const FIntPoint& At, int32 KindCount)
	{
		const double X0 = (At.X + 0.5) * TreeCell, Y0 = (At.Y + 0.5) * TreeCell;
		const FVector Origin(X0, Y0, Mountain.bare(X0, Y0));
		TSharedPtr<FTreePlaces> Places = MakeShared<FTreePlaces>();
		Places->Origin = Origin * 100.0;
		Places->Kinds.SetNum(KindCount);
		for (int32 I = 0; I < SquaresInCell && KindCount > 0; ++I)
		{
			for (int32 J = 0; J < SquaresInCell; ++J)
			{
				for (const board::Tree& Tree : Mountain.treesIn(At.X * SquaresInCell + I, At.Y * SquaresInCell + J))
				{
					const FVector Foot(Tree.x, Tree.y, Mountain.hill(Tree.x, Tree.y));
					Places->Kinds[FMath::Min<int32>(Tree.kind, KindCount - 1)].Emplace(FRotator(0.0, Tree.turn * 360.0, 0.0), (Foot - Origin) * 100.0, FVector(Tree.size));
				}
			}
		}
		return Places;
	}

	int32 ThinAt(double Distance)
	{
		return Distance < 450.0 ? 1 : Distance < 850.0 ? 2 : 4;
	}

	bool IsCovered(const FGroundTile& Tile)
	{
		if (Tile.Mesh)
		{
			return true;
		}
		for (const TUniquePtr<FGroundTile>& Part : Tile.Inside)
		{
			if (!IsCovered(*Part))
			{
				return false;
			}
		}
		return !Tile.Inside.IsEmpty();
	}

	bool IsInsideCovered(const FGroundTile& Tile)
	{
		for (const TUniquePtr<FGroundTile>& Part : Tile.Inside)
		{
			if (!IsCovered(*Part))
			{
				return false;
			}
		}
		return !Tile.Inside.IsEmpty();
	}
}

static board::Tracks& RiderTracks()
{
	static board::Tracks Tracks;
	return Tracks;
}

static FString TracksFile()
{
	return FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("MountainTracks.bin"));
}

static FString FoundFile()
{
	return FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("TrailsFound.txt"));
}

static TFuture<bool> MountainRead;
static TArray<FString> FoundSoFar; // the names in that file, read along with the mountain

void PrepareMountain()
{
	check(IsInGameThread());
	if (MountainRead.IsValid())
	{
		return;
	}
	board::grow::spread() = [](int Count, const std::function<void(int)>& Work) { ParallelFor(Count, [&Work](int32 Index) { Work(Index); }, EParallelForFlags::BackgroundPriority | EParallelForFlags::Unbalanced); };
	const FString File = FPaths::Combine(FPaths::ProjectDir(), TEXT("BoardSim/data/mountain.bin"));
	MountainRead = Async(EAsyncExecution::Thread, [File]
	{
		const double Began = FPlatformTime::Seconds();
		TArray<uint8> Bytes;
		const bool bRead = FFileHelper::LoadFileToArray(Bytes, *File) && board::unreadyMountain().load(Bytes.GetData(), static_cast<size_t>(Bytes.Num()));
		FFileHelper::LoadFileToStringArray(FoundSoFar, *FoundFile());
		for (const FString& Name : FoundSoFar) // before anybody sees the mountain, because the title's trail map shows them too
		{
			board::unreadyMountain().remember(TCHAR_TO_UTF8(*Name));
		}
		UE_LOG(LogTemp, Display, TEXT("Made the mountain in %.0f ms, away from the game"), (FPlatformTime::Seconds() - Began) * 1000.0);
		return bRead;
	});
	board::mountainReady() = [] { MountainRead.Wait(); };
	FCoreDelegates::OnPreExit.AddLambda([] { MountainRead.Wait(); }); // it must not outlive what it writes to
}

bool LoadMountain()
{
	static bool bTried = false, bLoaded = false;
	if (!bTried)
	{
		bTried = true;
		PrepareMountain();
		const double Began = FPlatformTime::Seconds();
		bLoaded = MountainRead.Get();
		const double Ready = FPlatformTime::Seconds();
		TArray<uint8> Bytes;
		if (!bLoaded)
		{
			UE_LOG(LogTemp, Error, TEXT("Could not read BoardSim/data/mountain.bin. The mountain will have no trees or trails."));
		}
		else if (FFileHelper::LoadFileToArray(Bytes, *TracksFile(), FILEREAD_Silent) && !RiderTracks().load(board::theMountain(), Bytes.GetData(), static_cast<size_t>(Bytes.Num())))
		{
			UE_LOG(LogTemp, Warning, TEXT("Could not read %s. The mountain starts without your old tracks."), *TracksFile());
		}
		UE_LOG(LogTemp, Display, TEXT("Waited %.0f ms for the mountain, then %.0f ms for your old tracks on it"), (Ready - Began) * 1000.0, (FPlatformTime::Seconds() - Ready) * 1000.0);
	}
	return bLoaded;
}

AMountainStream::AMountainStream()
{
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}

void AMountainStream::BeginPlay()
{
	Super::BeginPlay();
	Tidied = FPlatformTime::Seconds();
	BeforeTidy = FCoreUObjectDelegates::GetPreGarbageCollectDelegate().AddWeakLambda(this, [this] { TidyBegan = FPlatformTime::Seconds(); });
	AfterTidy = FCoreUObjectDelegates::GetPostGarbageCollect().AddWeakLambda(this, [this]
	{
		Tidied = FPlatformTime::Seconds();
		UE_LOG(LogTemp, Display, TEXT("Threw away unused objects in %.1f ms"), (Tidied - TidyBegan) * 1000.0);
	});
}

void AMountainStream::EndPlay(const EEndPlayReason::Type Reason)
{
	FCoreUObjectDelegates::GetPreGarbageCollectDelegate().Remove(BeforeTidy);
	FCoreUObjectDelegates::GetPostGarbageCollect().Remove(AfterTidy);
	PressRide(false);
	WaitForBuilds();
	Super::EndPlay(Reason);
}

void AMountainStream::NoteRide(const board::State& State)
{
	RiderTracks().note(State);
}

const std::string& AMountainStream::LookForTrail(const board::State& State)
{
	static std::string Latest;
	board::Mountain& Mountain = board::theMountain();
	const int32 Place = Mountain.visit(State.pos.x, State.pos.y);
	if (Place >= 0)
	{
		FoundSoFar.Add(UTF8_TO_TCHAR(Mountain.places[Place].name.c_str()));
		FFileHelper::SaveStringArrayToFile(FoundSoFar, *FoundFile());
		Latest = Mountain.tell(Place);
	}
	return Latest;
}

// What is on the mountain now: snow that is not in the file yet, or a friend's in place of the player's own.
static bool bUnkept = false, bBorrowed = false;

void AMountainStream::PressRide(bool bTogether)
{
	// Unreal does this every minute by itself, which stops a ride for a few frames. DefaultEngine.ini puts that off.
	if (GEngine && FPlatformTime::Seconds() - Tidied > TidyAfter)
	{
		GEngine->ForceGarbageCollection(true);
	}
	board::Tracks& Tracks = RiderTracks();
	if (!bTogether && bBorrowed)
	{
		GiveBack();
		return;
	}
	if (!bTogether && !Tracks.ride().empty() && LoadMountain()) // without its file, saving would lose the older tracks
	{
		WaitForBuilds();
		bUnkept |= Tracks.press(board::theMountain());
		RedoTouched();
	}
	if (bUnkept && !bBorrowed)
	{
		KeepTracks();
	}
}

void AMountainStream::PressTogether(board::Together& Session, const board::Vec3& Player, bool bRiding)
{
	if (!LoadMountain())
	{
		return;
	}
	const double Began = FPlatformTime::Seconds();
	WaitForBuilds();
	bBorrowed |= Session.guest();
	bUnkept |= Session.press(board::theMountain(), RiderTracks(), Player, bRiding) && !bBorrowed;
	RedoTouched();
	UE_LOG(LogTemp, Display, TEXT("Pressed friends' snow in %.1f ms"), (FPlatformTime::Seconds() - Began) * 1000.0);
}

void AMountainStream::RedoTouched()
{
	board::Tracks& Tracks = RiderTracks();
	if (Tracks.touched.empty())
	{
		return;
	}
	TSet<FIntPoint> Touched;
	for (const int64_t Key : Tracks.touched)
	{
		Touched.Add(FIntPoint(static_cast<int32>(Key >> 32), static_cast<int32>(Key & 0xffffffff)));
	}
	Tracks.touched.clear();
	for (const TUniquePtr<FGroundTile>& Tile : Ground)
	{
		Redo(*Tile, Touched);
	}
}

void AMountainStream::KeepTracks()
{
	bUnkept = false;
	const std::vector<uint8_t> Bytes = RiderTracks().save(board::theMountain());
	if (!FFileHelper::SaveArrayToFile(TArrayView<const uint8>(Bytes.data(), static_cast<int32>(Bytes.size())), *TracksFile()))
	{
		UE_LOG(LogTemp, Warning, TEXT("Could not write %s."), *TracksFile());
	}
}

/** The player's own snow again, from the file. */
void AMountainStream::GiveBack()
{
	bBorrowed = false;
	WaitForBuilds();
	board::Tracks& Tracks = RiderTracks();
	Tracks.clear(board::theMountain());
	TArray<uint8> Bytes;
	if (FFileHelper::LoadFileToArray(Bytes, *TracksFile(), FILEREAD_Silent) && Tracks.load(board::theMountain(), Bytes.GetData(), static_cast<size_t>(Bytes.Num())))
	{
		const std::vector<int64_t> Marked = Tracks.changed();
		Tracks.touched.insert(Tracks.touched.end(), Marked.begin(), Marked.end());
	}
	RedoTouched();
}

/** Marks the squares that hold changed snow to be made again. The old mesh stays up until the new one is ready. */
void AMountainStream::Redo(FGroundTile& Tile, const TSet<FIntPoint>& Touched)
{
	const double Size = FinestTile * (1 << Tile.Level), Edge = 1.0;
	const auto TileOf = [](double Value) { return FMath::FloorToInt32(Value / board::Wear::tileSize); };
	bool bTouched = false;
	for (int32 I = TileOf(Tile.At.X * Size - Edge); I <= TileOf((Tile.At.X + 1) * Size + Edge) && !bTouched; ++I)
	{
		for (int32 J = TileOf(Tile.At.Y * Size - Edge); J <= TileOf((Tile.At.Y + 1) * Size + Edge) && !bTouched; ++J)
		{
			bTouched = Touched.Contains(FIntPoint(I, J));
		}
	}
	if (!bTouched)
	{
		return;
	}
	Tile.Building = FMountainTask(); // made from the old snow
	Tile.bStale = Tile.Mesh != nullptr;
	for (const TUniquePtr<FGroundTile>& Part : Tile.Inside)
	{
		Redo(*Part, Touched);
	}
}

void AMountainStream::Show(const board::Mountain& InMountain, UMaterialInterface* Snow)
{
	Hide();
	Mountain = &InMountain;
	SnowMaterial = Snow;
	if (!FarMaterial)
	{
		FarMaterial = URideLook::Material(ELook::Rock, this); // about as dark as the trees
		for (const TSoftObjectPtr<UStaticMesh>& Kind : GetDefault<URideLook>()->Trees)
		{
			if (UStaticMesh* Mesh = Kind.LoadSynchronous())
			{
				Kinds.Add(Mesh);
				const FBoxSphereBounds Bounds = Mesh->GetBounds();
				Sizes.Emplace(Bounds.Origin.Z + Bounds.BoxExtent.Z, 0.45 * (Bounds.BoxExtent.X + Bounds.BoxExtent.Y));
			}
		}
		if (Kinds.Num() == board::Scenery::BurntTree) // the ones that are made in code come after the models
		{
			GiveModels();
			UMaterialInterface* Bark = GetDefault<URideLook>()->Prop.LoadSynchronous();
			for (const int Kind : {int(board::Scenery::BurntTree), int(board::Scenery::Birch)})
			{
				UStaticMesh* Mesh = MakeShapeMesh(this, board::Scenery::madeTree(Kind), Bark);
				Kinds.Add(Mesh);
				Sizes.Emplace(Mesh->GetBounds().Origin.Z + Mesh->GetBounds().BoxExtent.Z, 30.0);
			}
		}
		SpareTrees.SetNum(Kinds.Num());
	}
	const double Size = FinestTile * (1 << TopLevel);
	const double SideEnd = board::Mountain::halfWidth + board::Mountain::beyond;
	for (int32 I = FMath::FloorToInt32(-board::Mountain::beyond / Size); I * Size < board::Mountain::length + board::Mountain::beyond; ++I)
	{
		for (int32 J = FMath::FloorToInt32(-SideEnd / Size); J * Size < SideEnd; ++J)
		{
			TUniquePtr<FGroundTile>& Tile = Ground.Add_GetRef(MakeUnique<FGroundTile>());
			Tile->Level = TopLevel;
			Tile->At = FIntPoint(I, J);
		}
	}
	bPlaced = false;
}

void AMountainStream::SetShadowTile(double Size)
{
	if (Size == ShadowTile)
	{
		return;
	}
	ShadowTile = Size;
	for (const TUniquePtr<FGroundTile>& Tile : Ground)
	{
		ShadeGround(*Tile);
	}
}

void AMountainStream::ShadeGround(FGroundTile& Tile)
{
	if (Tile.Mesh)
	{
		Tile.Mesh->SetCastShadow(FinestTile * (1 << Tile.Level) <= ShadowTile);
	}
	for (const TUniquePtr<FGroundTile>& Part : Tile.Inside)
	{
		ShadeGround(*Part);
	}
}

void AMountainStream::Hide()
{
	WaitForBuilds();
	for (const TUniquePtr<FGroundTile>& Tile : Ground)
	{
		DropGround(*Tile);
	}
	Ground.Reset();
	for (TPair<FIntPoint, FTreeCell>& Cell : Cells)
	{
		ClearCell(Cell.Value);
	}
	Cells.Reset();
	for (TPair<FIntPoint, FFarTile>& Tile : Far)
	{
		Release(Tile.Value.Mesh);
	}
	Far.Reset();
	Mountain = nullptr;
}

void AMountainStream::Follow(const FVector& Eye)
{
	if (!Mountain)
	{
		return;
	}
	const FVector2D Here = FVector2D(Eye.X, Eye.Y) / 100.0;
	if (bPlaced && FApp::GetDeltaTime() > LongFrame) // the frame that has just ended, so Did is still about it
	{
		UE_LOG(LogTemp, Display, TEXT("Long frame of %.0f ms at x %.0f, y %.0f: streaming took %.1f ms, for %d corners, %d kinds of tree, %d cells cleared and %d new components"),
			FApp::GetDeltaTime() * 1000.0, LastEye.X, LastEye.Y, Did.Seconds * 1000.0, Did.Corners, Did.Planted, Did.Cleared, Did.Components);
	}
	Did = FWork();
	const double Began = FPlatformTime::Seconds();
	if (!bPlaced || FVector2D::Distance(Here, LastEye) > Jump || FRideFilm::IsOn()) // a film has time to wait for every piece
	{
		// Asks for all of it, then puts it up.
		FStreamBudget Everything;
		Everything.bAll = true;
		Update(Here, Everything);
		WaitForBuilds();
		Update(Here, Everything);
		FillSpares();
		bPlaced = true;
	}
	else
	{
		FStreamBudget Frame;
		Frame.Left = WorkAFrame;
		Update(Here, Frame);
	}
	LastEye = Here;
	Did.Seconds = FPlatformTime::Seconds() - Began;
}

void AMountainStream::WaitForBuilds()
{
	if (!Running.IsEmpty())
	{
		UE::Tasks::Wait(Running);
	}
	Running.Reset();
}

void AMountainStream::Update(const FVector2D& Eye, FStreamBudget Budget)
{
	Running.RemoveAllSwap([](const UE::Tasks::FTask& Task) { return Task.IsCompleted(); });
	for (const TUniquePtr<FGroundTile>& Tile : Ground)
	{
		UpdateGround(*Tile, Eye, Budget);
		ShowGround(*Tile, true);
	}
	UpdateTrees(Eye, Budget);
	UpdateFar(Eye, Budget);
	if (!Budget.bAll)
	{
		TopUpSpares(Budget);
	}
}

FMountainTask AMountainStream::Launch(TFunction<TSharedPtr<FMountainMesh>()> Make)
{
	FMountainTask Task = UE::Tasks::Launch(UE_SOURCE_LOCATION, MoveTemp(Make), UE::Tasks::ETaskPriority::BackgroundNormal);
	Running.Add(Task);
	return Task;
}

bool AMountainStream::Collect(FMountainTask& Task, UProceduralMeshComponent*& Mesh, UMaterialInterface* Material, bool bShadow, FStreamBudget& Budget)
{
	if (!Task.IsValid() || !Task.IsCompleted())
	{
		return false;
	}
	const TSharedPtr<FMountainMesh> Sheet = Task.GetResult();
	if (!Budget.Take(Sheet->Points.Num()))
	{
		return false;
	}
	Task = FMountainTask();
	Did.Corners += Sheet->Points.Num();
	if (!Mesh)
	{
		Mesh = SpareMeshes.IsEmpty() ? NewMesh() : SpareMeshes.Pop();
	}
	Mesh->SetCastShadow(bShadow);
	Mesh->SetRelativeLocation(Sheet->Origin);
	if (Sheet->Triangles.IsEmpty())
	{
		Mesh->ClearAllMeshSections();
	}
	else
	{
		Mesh->CreateMeshSection(0, Sheet->Points, Sheet->Triangles, Sheet->Normals, Sheet->Beds.Across, Sheet->Beds.Share, Sheet->Beds.Along, TArray<FVector2D>(), Sheet->Colors, TArray<FProcMeshTangent>(), false);
		Mesh->SetMaterial(0, Material);
	}
	Mesh->SetVisibility(true);
	return true;
}

UProceduralMeshComponent* AMountainStream::NewMesh()
{
	UProceduralMeshComponent* Mesh = NewObject<UProceduralMeshComponent>(this);
	Mesh->SetupAttachment(RootComponent);
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mesh->ComponentTags.Add(TEXT("ground")); // for RideMeasure.h
	Mesh->RegisterComponent();
	Made.Add(Mesh);
	++Did.Components;
	return Mesh;
}

UInstancedStaticMeshComponent* AMountainStream::NewTrees(int32 Kind)
{
	// Not the hierarchical kind: that one rebuilds its tree on every change, which can stall a frame.
	UInstancedStaticMeshComponent* Copies = NewObject<UInstancedStaticMeshComponent>(this);
	Copies->SetStaticMesh(Kinds[Kind]);
	Copies->SetupAttachment(RootComponent);
	Copies->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	const int32 End = FMath::CeilToInt32((TreesOut + TreeCell * 1.5) * 100.0); // the far corner of the last cell
	Copies->SetCullDistances(End, End);
	Copies->ComponentTags.Add(TEXT("trees"));
	Copies->RegisterComponent();
	Made.Add(Copies);
	++Did.Components;
	return Copies;
}

void AMountainStream::FillSpares()
{
	while (SpareMeshes.Num() < SpareMeshesKept)
	{
		UProceduralMeshComponent* Mesh = NewMesh();
		Release(Mesh);
	}
	for (int32 Kind = 0; Kind < Kinds.Num(); ++Kind)
	{
		while (SpareTrees[Kind].Num() < SpareTreesKept)
		{
			UInstancedStaticMeshComponent* Copies = NewTrees(Kind);
			Copies->SetVisibility(false);
			SpareTrees[Kind].Add(Copies);
		}
	}
}

/** One at a time, in a frame with nothing else to do. */
void AMountainStream::TopUpSpares(FStreamBudget& Budget)
{
	if (Budget.Left < WorkAFrame)
	{
		return;
	}
	if (SpareMeshes.Num() < SpareMeshesKept / 2)
	{
		Budget.Take(NewCost);
		UProceduralMeshComponent* Mesh = NewMesh();
		Release(Mesh);
		return;
	}
	for (int32 Kind = 0; Kind < Kinds.Num(); ++Kind)
	{
		if (SpareTrees[Kind].Num() < SpareTreesKept / 2)
		{
			Budget.Take(NewCost);
			UInstancedStaticMeshComponent* Copies = NewTrees(Kind);
			Copies->SetVisibility(false);
			SpareTrees[Kind].Add(Copies);
			return;
		}
	}
}

void AMountainStream::Release(UProceduralMeshComponent*& Mesh)
{
	if (Mesh)
	{
		Mesh->SetVisibility(false);
		SpareMeshes.Add(Mesh);
		Mesh = nullptr;
	}
}

void AMountainStream::UpdateGround(FGroundTile& Tile, const FVector2D& Eye, FStreamBudget& Budget)
{
	const double Size = FinestTile * (1 << Tile.Level);
	if (Tile.Level == TopLevel && Away(Eye, Tile.At, Size) > GroundEnd) // too far off to be seen
	{
		Tile.Building = FMountainTask();
		DropGround(Tile);
		return;
	}
	const bool bSplit = Tile.Level > 0 && Away(Eye, Tile.At, Size) < Size * Detail * (Tile.Inside.IsEmpty() ? 1.0 : JoinSlack);
	if (bSplit)
	{
		if (Tile.Inside.IsEmpty())
		{
			for (int32 N = 0; N < 4; ++N)
			{
				TUniquePtr<FGroundTile>& Part = Tile.Inside.Add_GetRef(MakeUnique<FGroundTile>());
				Part->Level = Tile.Level - 1;
				Part->At = FIntPoint(Tile.At.X * 2 + (N & 1), Tile.At.Y * 2 + (N >> 1));
			}
		}
		for (const TUniquePtr<FGroundTile>& Part : Tile.Inside)
		{
			UpdateGround(*Part, Eye, Budget);
		}
		if (IsInsideCovered(Tile))
		{
			Release(Tile.Mesh);
			Tile.Building = FMountainTask();
		}
		return;
	}
	if ((!Tile.Mesh || Tile.bStale) && !Tile.Building.IsValid())
	{
		Tile.bStale = false;
		Tile.Building = Launch([From = Mountain, Level = Tile.Level, At = Tile.At] { return MakeGround(*From, Level, At); });
	}
	Collect(Tile.Building, Tile.Mesh, SnowMaterial, Size <= ShadowTile, Budget);
	if (Tile.Mesh)
	{
		for (const TUniquePtr<FGroundTile>& Part : Tile.Inside)
		{
			DropGround(*Part);
		}
		Tile.Inside.Reset();
	}
}

/** Smaller tiles take the place of a wider one only when there are none missing. */
void AMountainStream::ShowGround(FGroundTile& Tile, bool bShow)
{
	const bool bInside = bShow && (!Tile.Mesh || IsInsideCovered(Tile));
	if (Tile.Mesh)
	{
		Tile.Mesh->SetVisibility(bShow && !bInside);
	}
	for (const TUniquePtr<FGroundTile>& Part : Tile.Inside)
	{
		ShowGround(*Part, bInside);
	}
}

void AMountainStream::DropGround(FGroundTile& Tile)
{
	Release(Tile.Mesh);
	for (const TUniquePtr<FGroundTile>& Part : Tile.Inside)
	{
		DropGround(*Part);
	}
	Tile.Inside.Reset();
}

void AMountainStream::UpdateTrees(const FVector2D& Eye, FStreamBudget& Budget)
{
	const FIntPoint Middle(FMath::FloorToInt32(Eye.X / TreeCell), FMath::FloorToInt32(Eye.Y / TreeCell));
	const int32 Reach = FMath::CeilToInt32(TreesIn / TreeCell);
	for (int32 I = -Reach; I <= Reach; ++I)
	{
		for (int32 J = -Reach; J <= Reach; ++J)
		{
			const FIntPoint At = Middle + FIntPoint(I, J);
			if (Away(Eye, At, TreeCell) > TreesIn)
			{
				continue;
			}
			FTreeCell* Cell = Cells.Find(At);
			if (!Cell)
			{
				Cell = &Cells.Add(At);
				Cell->Placing = UE::Tasks::Launch(UE_SOURCE_LOCATION, [From = Mountain, At, Count = Kinds.Num()] { return PlaceTrees(*From, At, Count); }, UE::Tasks::ETaskPriority::BackgroundNormal);
				Running.Add(Cell->Placing);
			}
			Cell->bLeaving = false;
			if (!Cell->bPlanted)
			{
				PlantCell(*Cell, Budget);
			}
		}
	}
	for (auto It = Cells.CreateIterator(); It; ++It)
	{
		const FIntPoint At = It.Key();
		FTreeCell& Cell = It.Value();
		Cell.bLeaving = Cell.bLeaving || Away(Eye, At, TreeCell) > TreesOut;
		if (!Cell.bLeaving)
		{
			continue;
		}
		const FIntPoint Tile(FMath::FloorToInt32(static_cast<double>(At.X) / CellsInFar), FMath::FloorToInt32(static_cast<double>(At.Y) / CellsInFar));
		const FFarTile* Behind = Far.Find(Tile);
		const int32 Bit = (At.X - Tile.X * CellsInFar) * CellsInFar + At.Y - Tile.Y * CellsInFar;
		if ((!Behind || (Behind->Thin > 0 && !((Behind->Without >> Bit) & 1u))) && Budget.Take(ClearCost))
		{
			ClearCell(Cell);
			++Did.Cleared;
			It.RemoveCurrent();
		}
	}
}

void AMountainStream::PlantCell(FTreeCell& Cell, FStreamBudget& Budget)
{
	if (!Cell.Places)
	{
		if (!Cell.Placing.IsValid() || !Cell.Placing.IsCompleted())
		{
			return;
		}
		Cell.Places = Cell.Placing.GetResult();
		Cell.Placing = FTreeTask();
	}
	for (; Cell.NextKind < Cell.Places->Kinds.Num(); ++Cell.NextKind)
	{
		if (Cell.Places->Kinds[Cell.NextKind].IsEmpty())
		{
			continue;
		}
		if (!Budget.Take(TreesCost))
		{
			return;
		}
		PlantKind(*Cell.Places, Cell.NextKind, Cell);
	}
	Cell.Places.Reset();
	Cell.bPlanted = true;
}

void AMountainStream::PlantKind(const FTreePlaces& Places, int32 Kind, FTreeCell& Cell)
{
	UInstancedStaticMeshComponent* Copies = SpareTrees[Kind].IsEmpty() ? NewTrees(Kind) : SpareTrees[Kind].Pop();
	Copies->SetRelativeLocation(Places.Origin);
	Copies->AddInstances(Places.Kinds[Kind], false, false);
	Copies->SetVisibility(true);
	++Did.Planted;
	Cell.Copies.Emplace(Kind, Copies);
}

void AMountainStream::ClearCell(FTreeCell& Cell)
{
	for (const TPair<int32, UInstancedStaticMeshComponent*>& Copies : Cell.Copies)
	{
		Copies.Value->SetVisibility(false);
		Copies.Value->ClearInstances();
		SpareTrees[Copies.Key].Add(Copies.Value);
	}
	Cell.Copies.Reset();
}

void AMountainStream::UpdateFar(const FVector2D& Eye, FStreamBudget& Budget)
{
	const double SideEnd = board::Mountain::halfWidth + board::Mountain::beyond;
	// Only the part of the mountain in reach, and one tile more, whose trees are taken down.
	const int32 FirstI = FMath::FloorToInt32(FMath::Max(-board::Mountain::beyond, Eye.X - FarEnd - 2 * FarTile) / FarTile);
	const int32 FirstJ = FMath::FloorToInt32(FMath::Max(-SideEnd, Eye.Y - FarEnd - 2 * FarTile) / FarTile);
	const double LastX = FMath::Min(board::Mountain::length + board::Mountain::beyond, Eye.X + FarEnd + 2 * FarTile);
	const double LastY = FMath::Min(SideEnd, Eye.Y + FarEnd + 2 * FarTile);
	for (auto It = Far.CreateIterator(); It; ++It) // left behind by a jump
	{
		const FIntPoint At = It.Key();
		if (At.X < FirstI || At.Y < FirstJ || At.X * FarTile >= LastX || At.Y * FarTile >= LastY)
		{
			Release(It.Value().Mesh);
			It.RemoveCurrent();
		}
	}
	for (int32 I = FirstI; I * FarTile < LastX; ++I)
	{
		for (int32 J = FirstJ; J * FarTile < LastY; ++J)
		{
			const FIntPoint At(I, J);
			const double Distance = Away(Eye, At, FarTile);
			FFarTile* Tile = Far.Find(At);
			if (Distance > FarEnd)
			{
				if (Tile)
				{
					Release(Tile->Mesh);
					Far.Remove(At);
				}
				continue;
			}
			if (!Tile)
			{
				Tile = &Far.Add(At);
			}
			if (Collect(Tile->Building, Tile->Mesh, FarMaterial, false, Budget))
			{
				Tile->Without = Tile->BuildingWithout;
				Tile->Thin = Tile->BuildingThin;
			}
			if (Tile->Building.IsValid())
			{
				continue;
			}
			uint32 Without = 0;
			bool bWaiting = false; // for cells still being planted, so that the tile is made once and not after each
			for (int32 N = 0; N < CellsInFar * CellsInFar; ++N)
			{
				const FTreeCell* Cell = Cells.Find(FIntPoint(I * CellsInFar + N / CellsInFar, J * CellsInFar + N % CellsInFar));
				Without |= Cell && !Cell->bLeaving ? 1u << N : 0u;
				bWaiting = bWaiting || (Cell && !Cell->bLeaving && !Cell->bPlanted);
			}
			if (bWaiting && !Budget.bAll)
			{
				continue;
			}
			// Thins a little later than it fills in, so that a tile on the line does not keep changing.
			const int32 Thin = FMath::Max(ThinAt(FMath::Max(0.0, Distance - 50.0)), FMath::Min(Tile->Thin, ThinAt(Distance)));
			if (Thin != Tile->Thin || Without != Tile->Without)
			{
				Tile->BuildingWithout = Without;
				Tile->BuildingThin = Thin;
				Tile->Building = Launch([From = Mountain, At, Without, Thin, Shapes = Sizes] { return MakeFar(*From, At, Without, Thin, Shapes); });
			}
		}
	}
}
