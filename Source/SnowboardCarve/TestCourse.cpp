#include "TestCourse.h"

#include "Async/ParallelFor.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/HierarchicalInstancedStaticMeshComponent.h"
#include "Engine/World.h"
#include "FeaturePaint.h"
#include "GameFramework/PlayerController.h"
#include "LifeActor.h"
#include "LightLevel.h"
#include "LoadTime.h"
#include "RideLook.h"
#include "RideMeasure.h"
#include "RidersActor.h"
#include "MountainStream.h"
#include "ProceduralMeshComponent.h"
#include "SceneryActor.h"
#include "SheerEdge.h"
#include "SnowCover.h"

namespace
{
	// Metres, like the courses. ToWorld converts to centimetres.
	constexpr double Behind = board::Scenery::hillBehind, Beyond = board::Scenery::hillBeyond, Strip = 40.0;
	// From about ATestCourse::RoughFrom on the hill is drawn with a corner every 4 m down it and every 2 m across, not every metre. For a few
	// strips both are drawn, with the rough one a little lower, so that no gap opens between them.
	constexpr double RoughSunk = 0.06;
	constexpr int32 RoughAlong = 4, RoughAcross = 2;

	FVector ToWorld(double X, double Y, double Z) { return FVector(X, Y, Z) * 100.0; }

	/** A mesh section being put together. */
	struct FSheet
	{
		TArray<FVector> Points, Normals;
		TArray<int32> Triangles;
		TArray<FColor> Colors; // red is ice, green marks a shape standing on the hill, blue is packed by riders, alpha is how firm the snow is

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
		/** The same, cut from the first corner to the last. */
		void QuadSlanted(int32 A, int32 AlongY, int32 AlongX, int32 Both)
		{
			Triangles.Append({A, AlongY, Both, A, Both, AlongX});
		}
		/** Tone is for the materials that take their grey from the vertex colour. */
		void FlatTriangle(const FVector& A, const FVector& B, const FVector& C, uint8 Tone = 0) { FlatTriangle(A, B, C, Tone, Tone, Tone); }
		void FlatTriangle(const FVector& A, const FVector& B, const FVector& C, uint8 ToneA, uint8 ToneB, uint8 ToneC)
		{
			const FVector Normal = ((B - C) ^ (A - C)).GetSafeNormal();
			if (!Normal.IsNearlyZero())
			{
				const int32 First = Add(A, Normal, FColor(ToneA, 255, 0));
				Add(B, Normal, FColor(ToneB, 255, 0));
				Add(C, Normal, FColor(ToneC, 255, 0));
				Triangles.Append({First, First + 1, First + 2});
			}
		}
		void Commit(UProceduralMeshComponent* Mesh, UMaterialInterface* Material)
		{
			if (Material && Material == GetDefault<URideLook>()->Prop.Get()) // it shows the colour as it is, and only red holds the tone here
			{
				for (FColor& Color : Colors)
				{
					Color = FColor(Color.R, Color.R, Color.R);
				}
			}
			const int32 Section = Mesh->GetNumSections();
			Mesh->CreateMeshSection(Section, Points, Triangles, Normals, TArray<FVector2D>(), Colors, TArray<FProcMeshTangent>(), false);
			Mesh->SetMaterial(Section, Material);
		}
	};
}

ATestCourse::ATestCourse()
{
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}

void ATestCourse::BeginPlay()
{
	Super::BeginPlay();
	{
		const FLoadTime Time(TEXT("finishing shaders"));
		URideLook::Prepare(); // before there is a hill to build again
	}
	PrepareMountain();
	const FLoadTime Time(TEXT("snow, scenery, animals and riders"));
	Snow = GetWorld()->SpawnActor<ASnowCover>();
	Scenery = GetWorld()->SpawnActor<AScenery>();
	Life = GetWorld()->SpawnActor<ALife>();
	Riders = GetWorld()->SpawnActor<ARiders>();
}

void ATestCourse::Build(board::CourseId Id, double Steepness)
{
	for (USceneComponent* Piece : Pieces)
	{
		Piece->DestroyComponent();
	}
	Pieces.Reset();
	Gates.Reset();
	Charged.Reset();
	Passing.Reset();
	Loose.Reset();
	Marks = nullptr;
	if (Stream)
	{
		Stream->Hide(); // before anything can change the mountain
	}
	if (Id == board::CourseId::Mountain)
	{
		LoadMountain();
	}
	Life->Clear(); // these read the course
	Riders->Clear();
	{
		const FLoadTime Time(TEXT("a hill's shape"));
		Course = MakeUnique<board::Course>(Id, Steepness);
	}
	Snow->ShowOldTracks(!Course->mountain && Course->paths.empty()); // they are drawn from above, and smear on steep snow
	Snow->SetHigh(Course->treeless());
	if (Course->mountain)
	{
		if (!Stream)
		{
			Stream = GetWorld()->SpawnActor<AMountainStream>();
			Stream->SetShadowTile(ShadowTile);
		}
		Stream->Show(*Course->mountain, Snow->GetBroadMaterial());
		BuildPoles();
		Scenery->Build(*Course, Snow); // only the light
		Life->Build(*Course, *Scenery, Blasts);
		Riders->Build(*Course, *Scenery);
		return;
	}
	{
		const FLoadTime Time(TEXT("a hill's ground"));
		BuildHill();
	}
	for (const board::Feature& Feature : Course->features)
	{
		if (Feature.kind != board::Feature::Trunk && Feature.kind != board::Feature::Boulder && Feature.kind != board::Feature::Fallen) // the scenery draws those
		{
			BuildFeature(Feature);
		}
	}
	BuildPoles();
	{
		const FLoadTime Time(TEXT("a hill's scenery and light"));
		Scenery->Build(*Course, Snow);
	}
	Life->Build(*Course, *Scenery, Blasts);
	Riders->Build(*Course, *Scenery);
	if (!Course->fold.empty()) // before their bounds are widened
	{
		for (USceneComponent* Piece : Pieces)
		{
			if (UPrimitiveComponent* Drawn = Cast<UPrimitiveComponent>(Piece))
			{
				const FBoxSphereBounds Lies = Drawn->CalcBounds(Drawn->GetComponentTransform());
				// The fine ground reaches as far here as the rough one under it, so that both count as bent together and one of them is always drawn.
				const double More = Drawn->ComponentHasTag(TEXT("ground")) ? RoughAlong : 0.0;
				Loose.Add({Drawn, (Lies.Origin.X - Lies.BoxExtent.X) / 100.0 - More, (Lies.Origin.X + Lies.BoxExtent.X) / 100.0 + More, true, Drawn->ComponentHasTag(TEXT("swaps")) ? 1 : Drawn->ComponentHasTag(TEXT("rough")) ? 2 : 0});
			}
		}
	}
	// Folded land is drawn far from where it lies, and a tree that folds beside where it stands, so nothing may be left out for lying out of sight.
	for (AActor* Actor : {static_cast<AActor*>(this), static_cast<AActor*>(Scenery.Get()), static_cast<AActor*>(Life.Get()), static_cast<AActor*>(Riders.Get())})
	{
		Actor->ForEachComponent<UPrimitiveComponent>(false, [this](UPrimitiveComponent* Piece) { Piece->SetBoundsScale(!Course->fold.empty() ? 30.0f : Course->snaps().empty() ? 1.0f : 6.0f); });
	}
}

void ATestCourse::KeepInSight(bool bRiding)
{
	if (Loose.IsEmpty())
	{
		return;
	}
	// Land that rolls goes far to the side and up, but never along the run (Fold::onlyCurls). So how far down the run something is says for
	// certain how near it can be, and whether it can be seen by somebody who looks down the run. Only while they ride, as a scene may cut to any view.
	struct FEye
	{
		double X, Beside; // m, and how far from straight up the run the edge of the picture is, rad
	};
	TArray<FEye, TInlineAllocator<2>> Eyes;
	for (FConstPlayerControllerIterator Each = GetWorld()->GetPlayerControllerIterator(); Each; ++Each)
	{
		const APlayerController* Player = Each->Get();
		if (Player && Player->PlayerCameraManager)
		{
			const double Up = FMath::Acos(FMath::Clamp(-Player->PlayerCameraManager->GetCameraRotation().Vector().X, -1.0, 1.0));
			const double Corner = FMath::Atan(1.2 * FMath::Tan(FMath::DegreesToRadians(Player->PlayerCameraManager->GetFOVAngle() / 2.0)));
			Eyes.Add({Player->PlayerCameraManager->GetCameraLocation().X / 100.0, Up - Corner});
		}
	}
	for (FLoose& Piece : Loose)
	{
		bool bBent = Course->fold.bent(Piece.From, Piece.To);
		if (Piece.Ground != 0 && !Eyes.IsEmpty())
		{
			bool bSeen = !bRiding;
			double Away = UE_BIG_NUMBER;
			for (const FEye& Eye : Eyes)
			{
				const double Past = Eye.X - Piece.To;
				Away = FMath::Min(Away, FMath::Max3(0.0, Past, Piece.From - Eye.X));
				bSeen = bSeen || Past < 40.0 || Eye.Beside < UE_DOUBLE_HALF_PI + 0.1;
			}
			// With wide bounds the fine ground is never too far off to be drawn, and with its own it always is where the rough one takes over.
			bBent = bSeen && (Piece.Ground == 1 ? Away < FineTo : bBent);
			const bool bShown = Piece.Ground == 1 || Away > RoughFrom;
			if (bShown != Piece.bShown && Piece.Mesh.IsValid())
			{
				Piece.bShown = bShown;
				Piece.Mesh->SetVisibility(bShown);
			}
		}
		if (bBent != Piece.bBent && Piece.Mesh.IsValid())
		{
			Piece.bBent = bBent;
			Piece.Mesh->SetBoundsScale(bBent ? 30.0f : 1.05f);
		}
	}
}

void ATestCourse::SetLightLevel(int32 Number)
{
	Number = FMath::Clamp(Number, 0, board::lightLevelCount - 1);
	Scenery->SetLevel(Number);
	ShadowTile = board::lightLevels[Number].shadowTile;
	if (Stream)
	{
		Stream->SetShadowTile(ShadowTile);
	}
}

void ATestCourse::Follow(const FVector& Eye)
{
	const FTimedWork Timed(EWork::Camera);
	if (Stream)
	{
		Stream->Follow(Eye);
	}
}

void ATestCourse::NoteRide(const board::State& State)
{
	if (Course->mountain)
	{
		AMountainStream::NoteRide(State);
	}
}

void ATestCourse::PressRide(bool bTogether)
{
	if (Stream)
	{
		Stream->PressRide(bTogether);
	}
}

void ATestCourse::PressTogether(board::Together& Session, const board::Vec3& Player, bool bRiding)
{
	if (Stream)
	{
		Stream->PressTogether(Session, Player, bRiding);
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
	if (!Course->paths.empty())
	{
		BuildPaths();
		return;
	}
	const double Side = Course->halfWidth + 17.0; // as board::Scenery::hillSide

	// Worked out on every core, as a long level has over half a million corners.
	const int32 Strips = FMath::CeilToInt32((Course->length + Beyond + Behind) / Strip);
	const auto bCharged = [this](double X, double Y) // BuildCharges lays the ground there
	{
		return std::any_of(Course->charges().begin(), Course->charges().end(), [&](const board::Charge& Charge) { return Charge.covers(X, Y); });
	};
	const board::SheerEdge Edges(Course->jumps());
	const auto Lay = [&](FSheet& Sheet, double From, double To, int32 StepAlong, int32 StepAcross, double Sunk)
	{
		const int32 Along = FMath::RoundToInt32((To - From) / StepAlong), Across = FMath::CeilToInt32(2 * Side / StepAcross);
		for (int32 I = 0; I <= Along; ++I)
		{
			for (int32 J = 0; J <= Across; ++J)
			{
				const double Flat = From + I * StepAlong, Y = FMath::Min(J * StepAcross - Side, Side);
				const double X = StepAlong == 1 ? Edges.lay(Flat, Y) : Flat;
				Sheet.Add(ToWorld(X, Y, Course->hill(X, Y) - Sunk), Slope(X, Y), FColor(static_cast<uint8>(255.0 * Course->iceAt(X, Y)), static_cast<uint8>(100.0 * FMath::Clamp(Course->greyAt(X, Y), 0.0, 1.0)), static_cast<uint8>(255.0 * Course->wornAt(X, Y)), static_cast<uint8>(255.0 * Course->firmAt(X, Y))));
				if (I < Along && J < Across && (Sunk > 0.0 || !bCharged(Flat + 0.5 * StepAlong, Y + 0.5 * StepAcross))) // far off nobody sees a crater
				{
					const int32 A = I * (Across + 1) + J;
					if (StepAlong == 1 && Edges.slants(Flat, Y))
					{
						Sheet.QuadSlanted(A, A + 1, A + Across + 1, A + Across + 2);
					}
					else
					{
						Sheet.Quad(A, A + 1, A + Across + 1, A + Across + 2);
					}
				}
			}
		}
	};
	// Folded land may be seen from much nearer than it lies, and then all of it is fine. Where only the sides roll up it stays far enough down the hill.
	const bool bRough = Course->fold.onlyCurls();
	BuildCharges();
	BuildModels();
	// Where a model took something out of the hill the core cuts the squares finely along the edge of that.
	TArray<bool> Dug;
	for (int32 Number = 0; Number < Strips; ++Number)
	{
		Dug.Add(Course->models.digsAlong(-Behind + Number * Strip, -Behind + (Number + 1) * Strip));
	}
	TArray<FSheet> Fine, Rough;
	Fine.SetNum(Strips);
	Rough.SetNum(bRough ? Strips : 0);
	ParallelFor(Strips, [&](int32 Number)
	{
		const double Start = -Behind + Number * Strip;
		if (Dug[Number])
		{
			return;
		}
		Lay(Fine[Number], Start, Start + Strip, 1, 1, 0.0);
		if (bRough)
		{
			Lay(Rough[Number], Start - RoughAlong, Start + Strip + RoughAlong, RoughAlong, RoughAcross, RoughSunk); // on under its neighbours
		}
	});
	for (int32 Number = 0; Number < Strips; ++Number)
	{
		if (Dug[Number])
		{
			LayPiece(Course->hillPiece(-Behind + Number * Strip, -Behind + (Number + 1) * Strip, -Side, Side, 1.0), true);
			continue;
		}
		UProceduralMeshComponent* Mesh = AddSurface(false); // its shadows are in the shade map
		Mesh->ComponentTags.Add(TEXT("ground"));
		Fine[Number].Commit(Mesh, Snow->GetBroadMaterial());
		if (bRough)
		{
			Mesh->ComponentTags.Add(TEXT("swaps"));
			Mesh->SetCullDistance(FineTo * 100.0);
			UProceduralMeshComponent* Far = AddSurface(false);
			Far->ComponentTags.Add(TEXT("rough"));
			// Unreal passes over something near only once its far side is nearer than this, and over something far once its near side is further than its own
			// limit. So twice how far the strip reaches is added, or on a wide hill the rough snow would lie in every hollow right by the rider.
			const double Reach = Mesh->Bounds.SphereRadius * (Course->snaps().empty() ? 1.0 : 6.0); // Build widens the bounds
			Far->MinDrawDistance = Course->fold.empty() ? RoughFrom * 100.0 + 2.0 * Reach : 0.0; // on land that rolls KeepInSight sees to it
			Rough[Number].Commit(Far, Snow->GetBroadMaterial()); // which also hands the distance on to the renderer
		}
	}
}

void ATestCourse::OpenGates(const board::State& State)
{
	for (const TPair<int32, TWeakObjectPtr<UProceduralMeshComponent>>& Gate : Gates)
	{
		if (UProceduralMeshComponent* Mesh = Gate.Value.Get())
		{
			Mesh->SetVisibility(!Course->paths.passing(Gate.Key, State));
		}
	}
	for (const TPair<int32, TWeakObjectPtr<UProceduralMeshComponent>>& Piece : Passing)
	{
		if (UProceduralMeshComponent* Mesh = Piece.Value.Get())
		{
			Mesh->SetVisibility(Course->models.there(Piece.Key));
		}
	}
	for (int32 Index = 0; Index < Charged.Num(); ++Index)
	{
		const bool bBlown = Course->blown(static_cast<size_t>(Index));
		if (UProceduralMeshComponent* Whole = Charged[Index].Key.Get())
		{
			Whole->SetVisibility(!bBlown);
		}
		if (UProceduralMeshComponent* Broken = Charged[Index].Value.Get())
		{
			Broken->SetVisibility(bBlown);
		}
	}
}

/** One of the pieces that the core works out itself. */
UProceduralMeshComponent* ATestCourse::LayPiece(const board::Paths::Sheet& From, bool bSnow)
{
	if (From.indices.empty())
	{
		return nullptr;
	}
	const bool bHill = Course->paths.empty(); // then it lies among the strips of BuildHill, and shows packed snow as they do
	FSheet Sheet;
	for (const board::Paths::Corner& Corner : From.corners)
	{
		const uint8 Worn = bHill ? static_cast<uint8>(255.0 * Course->wornAt(Corner.x, Corner.y)) : 0;
		Sheet.Add(ToWorld(Corner.x, Corner.y, Corner.z), FVector(Corner.nx, Corner.ny, Corner.nz), FColor(static_cast<uint8>(255.0f * FMath::Clamp(Corner.tone, 0.0f, 1.0f)), static_cast<uint8>(100.0f * FMath::Clamp(-Corner.tone, 0.0f, 1.0f)), Worn, bHill ? static_cast<uint8>(255.0 * Course->firmAt(Corner.x, Corner.y)) : 255));
	}
	for (const unsigned Index : From.indices)
	{
		Sheet.Triangles.Add(static_cast<int32>(Index));
	}
	// The far sides cast the shadows, as the snow would shade itself.
	UMaterialInterface* Grey = GetDefault<URideLook>()->Prop.LoadSynchronous();
	UProceduralMeshComponent* Mesh = AddSurface(!bSnow);
	Mesh->ComponentTags.Add(TEXT("ground"));
	Sheet.Commit(Mesh, bSnow || !Grey ? Snow->GetBroadMaterial() : Grey);
	if (From.gate)
	{
		Mesh->SetCastHiddenShadow(!bSnow); // it opens for the eye, not for the sun
		Gates.Emplace(From.gate, Mesh);
	}
	return Mesh;
}

/** The ground round each charge, before and after. Both are made now, as a blast must not stop the game for a moment. */
void ATestCourse::BuildCharges()
{
	const double Side = Course->halfWidth + 17.0;
	for (size_t Index = 0; Index < Course->charges().size(); ++Index)
	{
		UProceduralMeshComponent* Whole = LayPiece(Course->chargePiece(Index, false, -Behind, -Side, 1.0), true);
		UProceduralMeshComponent* Broken = LayPiece(Course->chargePiece(Index, true, -Behind, -Side, 1.0), true);
		Broken->SetVisibility(false);
		Charged.Emplace(Whole, Broken);
	}
}

/** Pieces from 3D models, in lengths of 40 m so that those out of view are skipped. */
void ATestCourse::BuildModels()
{
	if (Course->models.empty())
	{
		return;
	}
	using EKind = board::ModelFile::Kind;
	TMap<TTuple<int32, int32, int32>, FSheet> Sheets; // by what they are made of, how far down the hill, and when they are there. -1 are the backs
	for (const board::Meshes::Tri& Tri : Course->models.skin())
	{
		const board::ModelFile::Matter& Matter = Course->models.matters()[static_cast<size_t>(Tri.matter)];
		const int32 Part = FMath::FloorToInt32((Tri.a.x + Tri.b.x + Tri.c.x) / 3.0 / Strip);
		const bool bSnow = Matter.kind == EKind::Snow || Matter.kind == EKind::Ice;
		// Green keeps it from being left out where the fine snow lies. The others show their red as grey.
		const FColor Color = bSnow ? FColor(Matter.kind == EKind::Ice ? 205 : 0, 255, 0, static_cast<uint8>(255.0 * board::surfaces::firmness(Matter.surface))) : FColor(Matter.kind == EKind::Wood ? 90 : 120, 255, 0);
		FSheet& Sheet = Sheets.FindOrAdd({bSnow ? static_cast<int32>(EKind::Snow) : static_cast<int32>(Matter.kind), Part, Tri.when});
		int32 First = 0;
		for (int32 Corner = 0; Corner < 3; ++Corner)
		{
			const board::Vec3& At = Corner == 0 ? Tri.a : Corner == 1 ? Tri.b : Tri.c;
			const board::Vec3& Up = Corner == 0 ? Tri.na : Corner == 1 ? Tri.nb : Tri.nc;
			const int32 Point = Sheet.Add(ToWorld(At.x, At.y, At.z), FVector(Up.x, Up.y, Up.z).GetSafeNormal(), Color);
			First = Corner == 0 ? Point : First;
		}
		Sheet.Triangles.Append({First, First + 1, First + 2});
		if (bSnow) // it would shade itself, so its far side casts the shadows
		{
			FSheet& Back = Sheets.FindOrAdd({-1, Part, Tri.when});
			const auto Inward = [&](const board::Vec3& At) { return ToWorld(At.x - 0.03 * Tri.n.x, At.y - 0.03 * Tri.n.y, At.z - 0.03 * Tri.n.z); };
			Back.FlatTriangle(Inward(Tri.a), Inward(Tri.c), Inward(Tri.b), 45);
		}
	}
	UMaterialInterface* Grey = GetDefault<URideLook>()->Prop.LoadSynchronous();
	for (TPair<TTuple<int32, int32, int32>, FSheet>& Each : Sheets)
	{
		const int32 Kind = Each.Key.Get<0>(), When = Each.Key.Get<2>();
		const bool bSnow = Kind == static_cast<int32>(EKind::Snow);
		UMaterialInterface* Material = bSnow ? Snow->GetPlainMaterial() : Kind == static_cast<int32>(EKind::Metal) ? URideLook::Material(ELook::Metal, this) : Grey;
		UProceduralMeshComponent* Mesh = AddSurface(!bSnow);
		Mesh->ComponentTags.Add(TEXT("ground"));
		Each.Value.Commit(Mesh, Material ? Material : Snow->GetPlainMaterial());
		if (When != 0)
		{
			Mesh->SetVisibility(Course->models.there(When));
			Passing.Emplace(When, Mesh);
		}
	}
}

/** Snow that need not be a hill, and the hill as it is left between it. */
void ATestCourse::BuildPaths()
{
	constexpr double Piece = 40.0;
	const double Side = Course->halfWidth + 17.0;
	for (double Start = -Behind; Start < Course->length + Beyond; Start += Piece)
	{
		LayPiece(Course->hillPiece(Start, Start + Piece, -Side, Side, 1.0), true);
	}
	BuildCharges();
	for (const board::Paths::Sheet& Sheet : Course->paths.snow)
	{
		LayPiece(Sheet, true);
	}
	for (const board::Paths::Sheet& Sheet : Course->paths.under)
	{
		LayPiece(Sheet, false);
	}
}

/** The top of a feature, with a rim that drops to the snow to make its sides. */
void ATestCourse::BuildFeature(const board::Feature& Feature)
{
	if (Feature.kind == board::Feature::Rail || Feature.bend)
	{
		const auto Hill = [this](double X, double Y) { return Course->metalBase(X, Y); };
		const auto Floor = [this](double X, double Y) { return Course->hill(X, Y); };
		const auto Lay = [this](const std::vector<board::Vec3>& Corners, UMaterialInterface* Material, uint8 Tone, bool bShade)
		{
			FSheet Metal;
			for (size_t Index = 0; Index + 2 < Corners.size(); Index += 3)
			{
				const auto At = [&](size_t Which) { const board::Vec3& Corner = Corners[Index + Which]; return ToWorld(Corner.x, Corner.y, Corner.z); };
				Metal.FlatTriangle(At(0), At(1), At(2), Tone);
			}
			Metal.Commit(AddSurface(bShade), Material);
		};
		Lay(board::railShape(Feature, Hill, Floor), URideLook::Material(ELook::Metal, this), 0, true);
		if (Feature.kind == board::Feature::Box && GetDefault<URideLook>()->Metal.IsNull())
		{
			if (UMaterialInterface* Grey = GetDefault<URideLook>()->Prop.LoadSynchronous())
			{
				Lay(board::bentDeck(Feature, Hill, 0.001), Grey, static_cast<uint8>(255.0 * board::deckTone), false);
			}
		}
		return;
	}
	const bool bRock = Feature.kind == board::Feature::Rock;
	const double Step = bRock ? 0.1 : 0.4, In = 0.001;
	const double X0 = Feature.x0 + In, X1 = Feature.x1 - In, Y0 = Feature.y0 + In, Y1 = Feature.y1 - In;
	const int32 NX = FMath::Max(2, FMath::CeilToInt32((X1 - X0) / Step)), NY = FMath::Max(2, FMath::CeilToInt32((Y1 - Y0) / Step));
	const URideLook* Look = GetDefault<URideLook>();
	// A box has its deck painted over the metal. That is where the board rides, and the board is only a centimetre thick, so the metal lies a little lower.
	const bool bMetal = Feature.kind == board::Feature::Box && !Feature.roof;
	const bool bDeck = bMetal && Look->Metal.IsNull();
	const double Rise = bDeck ? -0.014 : 0.005;
	const auto Corner = [&](int32 I, int32 J)
	{
		const int32 CI = FMath::Clamp(I, 0, NX), CJ = FMath::Clamp(J, 0, NY);
		const double X = FMath::Lerp(X0, X1, double(CI) / NX), Y = FMath::Lerp(Y0, Y1, double(CJ) / NY);
		const double Hill = Course->hill(X, Y), Top = Course->height(X, Y);
		const bool bRim = CI != I || CJ != J || Top < Hill + 1e-6;
		return ToWorld(X, Y, bRim ? Hill - 0.1 : Top + (bRock ? board::rockLook(Feature, X, Y).rise : Rise));
	};
	const auto ToneOf = [&](const FVector& At) -> uint8
	{
		return bRock ? static_cast<uint8>(255.0 * board::rockLook(Feature, At.X / 100.0, At.Y / 100.0).tone) : 0;
	};
	FSheet Sheet;
	for (int32 I = -1; I <= NX; ++I)
	{
		for (int32 J = -1; J <= NY; ++J)
		{
			const FVector A = Corner(I, J), AlongY = Corner(I, J + 1), AlongX = Corner(I + 1, J), Both = Corner(I + 1, J + 1);
			Sheet.FlatTriangle(A, AlongY, AlongX, ToneOf(A), ToneOf(AlongY), ToneOf(AlongX));
			Sheet.FlatTriangle(AlongY, Both, AlongX, ToneOf(AlongY), ToneOf(Both), ToneOf(AlongX));
		}
	}
	if (Feature.kind == board::Feature::Ramp || Feature.kind == board::Feature::Lead || Feature.roof)
	{
		// The fine snow takes the place of a jump inside its rim, so that tracks on it are dents too. See Course::snowTop.
		for (int32 Index = 0; Index < Sheet.Points.Num(); ++Index)
		{
			const double X = Sheet.Points[Index].X / 100.0, Y = Sheet.Points[Index].Y / 100.0;
			if (X > X0 + 0.01 && X < X1 - 0.01 && Y > Y0 + 0.01 && Y < Y1 - 0.01)
			{
				Sheet.Colors[Index].G = 0;
			}
		}
	}
	// A rock carries its own tones, unless the settings name a material for it.
	UMaterialInterface* Toned = Look->Rock.IsNull() ? Look->Prop.LoadSynchronous() : nullptr;
	UMaterialInterface* Material = bRock ? (Toned ? Toned : URideLook::Material(ELook::Rock, this)) : bMetal ? URideLook::Material(ELook::Metal, this) : Snow->GetBroadMaterial();
	Sheet.Commit(AddSurface(true), Material);
	// Paint lies just above the shape.
	const auto Paint = [&](FSheet& On, const board::PaintStrip& Painted, uint8 Tone)
	{
		const double Above = bDeck ? 0.001 : 0.02;
		const auto At = [&](double X, double Y) { return ToWorld(X, Y, Course->height(X, Y) + Above); };
		const int32 Steps = FMath::CeilToInt32((Painted.x1 - Painted.x0) / 0.4);
		for (int32 I = 0; I < Steps; ++I)
		{
			const double XA = FMath::Lerp(Painted.x0, Painted.x1, double(I) / Steps), XB = FMath::Lerp(Painted.x0, Painted.x1, double(I + 1) / Steps);
			On.FlatTriangle(At(XA, Painted.y0), At(XA, Painted.y1), At(XB, Painted.y0), Tone);
			On.FlatTriangle(At(XA, Painted.y1), At(XB, Painted.y1), At(XB, Painted.y0), Tone);
		}
	};
	if (bMetal)
	{
		// A material named for metal in the settings covers the whole box instead.
		if (UMaterialInterface* Grey = bDeck ? Look->Prop.LoadSynchronous() : nullptr)
		{
			FSheet Deck;
			Paint(Deck, board::boxDeck(Feature), static_cast<uint8>(255.0 * board::deckTone));
			Deck.Commit(AddSurface(false), Grey);
		}
	}
	else if (Feature.kind == board::Feature::Ramp)
	{
		FSheet Dye;
		for (const board::PaintStrip& Painted : board::lipPaint(Feature))
		{
			Paint(Dye, Painted, 0);
		}
		Dye.Commit(AddSurface(false), URideLook::Material(ELook::Pole, this));
	}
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

void ATestCourse::ShowMarks(const board::Lessons& Lessons, const board::Vec3* Spot)
{
	if (Marks)
	{
		Marks->ClearAllMeshSections();
	}
	if (Lessons.markCount() == 0 && !Spot)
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
	if (Spot)
	{
		for (const double Foot : {-0.9, 0.9})
		{
			Band(Spot->x - 0.15, Spot->y + Foot - 0.17, Spot->x + 0.15, Spot->y + Foot + 0.17);
		}
	}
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
	Sheet.Commit(Marks, URideLook::Material(ELook::Mark, this));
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

	// The lines painted on the snow, in pieces along the hill so that those out of view are skipped.
	TMap<int32, FSheet> Lines;
	const auto Hill = [this](double X, double Y) { return Course->hill(X, Y); };
	const auto Drawn = board::snowAsDrawn(Hill, -Behind, -Course->halfWidth - 17.0, 1.0, 1.0); // the corners of BuildHill
	const bool bHill = Course->paths.empty();
	for (const board::Dye& Line : Course->dyes)
	{
		const std::vector<board::Vec3> Shape = bHill ? board::dyeShape(Line, Drawn) : board::dyeShape(Line, Hill);
		for (size_t I = 0; I + 2 < Shape.size(); I += 3)
		{
			const auto At = [&](size_t K) { return ToWorld(Shape[I + K].x, Shape[I + K].y, Shape[I + K].z); };
			Lines.FindOrAdd(FMath::FloorToInt32(Shape[I].x / 80.0)).FlatTriangle(At(0), At(1), At(2));
		}
	}
	for (TPair<int32, FSheet>& Piece : Lines)
	{
		Piece.Value.Commit(AddSurface(false), URideLook::Material(ELook::Pole, this));
	}
}
