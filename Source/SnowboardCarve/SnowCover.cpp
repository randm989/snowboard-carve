#include "SnowCover.h"

#include "Async/ParallelFor.h"
#include "Components/MeshComponent.h"
#include "Engine/Texture2D.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "ProceduralMeshComponent.h"
#include "RideLook.h"
#include "RideMeasure.h"

#include <cmath>

// How a clump is painted, from the same text as the browser page.
namespace Paint
{
	struct float4
	{
		double X, Y, Z, W;
		float4(double InX, double InY, double InZ, double InW) : X(InX), Y(InY), Z(InZ), W(InW) {}
	};
	static double saturate(double V) { return FMath::Clamp(V, 0.0, 1.0); }
	static double pow(double A, double B) { return std::pow(A, B); }
	static double fmod(double A, double B) { return std::fmod(A, B); }
	static double max(double A, double B) { return FMath::Max(A, B); }
	static double min(double A, double B) { return FMath::Min(A, B); }
	static double floor(double V) { return std::floor(V); }
	static double abs(double V) { return std::abs(V); }
	static double sin(double V) { return std::sin(V); }
	static double frac(double V) { return V - std::floor(V); }
	static double step(double Edge, double V) { return V < Edge ? 0.0 : 1.0; }
	static double smoothstep(double A, double B, double V) { V = saturate((V - A) / (B - A)); return V * V * (3.0 - 2.0 * V); }
#define float double
#include "../../Look/spray.hlsl"
#undef float
}

namespace
{
	constexpr double PatchSize = 8.0, PatchCell = 0.05; // metres
	constexpr int32 PatchSide = 161;					// points, from the two above
}

ASnowCover::ASnowCover()
{
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	Patch = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("Patch"));
	Patch->SetupAttachment(RootComponent);
	Patch->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Patch->SetCastShadow(false);
	Patch->ComponentTags.Add(TEXT("patch")); // for RideMeasure.h
	Swell = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("Swell"));
	Swell->SetupAttachment(RootComponent);
	Swell->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Swell->SetCastShadow(false);
	Swell->SetVisibility(false);
	Spray = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("Spray"));
	Spray->SetupAttachment(RootComponent);
	Spray->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Spray->SetCastShadow(false);
	Spray->ComponentTags.Add(TEXT("spray"));
}

void ASnowCover::BeginPlay()
{
	Super::BeginPlay();
	Track = UTexture2D::CreateTransient(board::Snow::size, board::Snow::size, PF_G32R32F);
	Track->SRGB = false;
	Track->Filter = TF_Bilinear;
	Track->AddressX = Track->AddressY = TA_Wrap;
	Track->NeverStream = true;
	Track->UpdateResource();

	NoTrack = UTexture2D::CreateTransient(1, 1, PF_G32R32F);
	NoTrack->SRGB = false;
	NoTrack->Filter = TF_Bilinear;
	NoTrack->AddressX = NoTrack->AddressY = TA_Wrap;
	NoTrack->NeverStream = true;
	FTexture2DMipMap& Only = NoTrack->GetPlatformData()->Mips[0];
	FMemory::Memzero(Only.BulkData.Lock(LOCK_READ_WRITE), Only.BulkData.GetBulkDataSize());
	Only.BulkData.Unlock();
	NoTrack->UpdateResource();

	const URideLook* Look = GetDefault<URideLook>();
	if (UMaterialInterface* Base = Look->Snow.LoadSynchronous())
	{
		Broad = UMaterialInstanceDynamic::Create(Base, this);
		Fine = UMaterialInstanceDynamic::Create(Base, this);
		Broad->SetTextureParameterValue(TEXT("Track"), Track);
		Fine->SetTextureParameterValue(TEXT("Track"), Track);
		Fine->SetScalarParameterValue(TEXT("Fine"), 1.0f);
		Plain = UMaterialInstanceDynamic::Create(Base, this);
		Plain->SetTextureParameterValue(TEXT("Track"), NoTrack);
	}
	Spray->SetMaterial(0, Look->Spray.LoadSynchronous());
}

UMaterialInterface* ASnowCover::GetBroadMaterial() const
{
	return Broad;
}

UMaterialInterface* ASnowCover::GetPlainMaterial() const
{
	return Plain;
}

void ASnowCover::SetLight(const FVector& Sun, float Shade)
{
	for (UMaterialInstanceDynamic* Material : {Broad.Get(), Fine.Get(), Plain.Get()})
	{
		if (Material)
		{
			Material->SetVectorParameterValue(TEXT("Sun"), FLinearColor(Sun));
			Material->SetScalarParameterValue(TEXT("Shade"), Shade);
		}
	}
}

void ASnowCover::SetSteps(int32 Count)
{
	if (Count == Steps)
	{
		return;
	}
	Steps = Count;
	for (UMaterialInstanceDynamic* Material : {Broad.Get(), Fine.Get(), Plain.Get()})
	{
		if (Material)
		{
			Material->SetScalarParameterValue(TEXT("Steps"), static_cast<float>(Steps));
		}
	}
}

void ASnowCover::ShowOldTracks(bool bShow)
{
	for (UMaterialInstanceDynamic* Material : {Broad.Get(), Fine.Get(), Plain.Get()})
	{
		if (Material)
		{
			Material->SetScalarParameterValue(TEXT("OldTracks"), bShow ? 1.0f : 0.0f);
		}
	}
}

void ASnowCover::SetHigh(bool bHigh)
{
	for (UMaterialInstanceDynamic* Material : {Broad.Get(), Fine.Get(), Plain.Get()})
	{
		if (Material)
		{
			Material->SetScalarParameterValue(TEXT("High"), bHigh ? 1.0f : 0.0f);
		}
	}
}

void ASnowCover::SetShade(UTexture2D* Map, const FVector2D& From, const FVector2D& Scale)
{
	for (UMaterialInstanceDynamic* Material : {Broad.Get(), Fine.Get(), Plain.Get()})
	{
		if (Material)
		{
			Material->SetTextureParameterValue(TEXT("Standing"), Map);
			Material->SetVectorParameterValue(TEXT("StandingFrom"), FLinearColor(static_cast<float>(From.X), static_cast<float>(From.Y), 0.0f));
			Material->SetVectorParameterValue(TEXT("StandingScale"), FLinearColor(static_cast<float>(Scale.X), static_cast<float>(Scale.Y), 0.0f));
		}
	}
}

void ASnowCover::SetGroomer(const board::Groomer* Groomer, const FVector& Eye)
{
	if (!Broad || !Groomer)
	{
		return; // only the open mountain's snow asks
	}
	const auto Lamps = Groomer->lamps({Eye.X / 100.0, Eye.Y / 100.0, Eye.Z / 100.0});
	const FName Names[] = {TEXT("Lamp0"), TEXT("Lamp1"), TEXT("Lamp2")};
	static_assert(UE_ARRAY_COUNT(Names) == board::Groomer::lampCount);
	for (UMaterialInstanceDynamic* Material : {Broad.Get(), Fine.Get(), Plain.Get()})
	{
		Material->SetVectorParameterValue(TEXT("Evening"), FLinearColor(static_cast<float>(Groomer->done()), static_cast<float>(Groomer->fresh()), 0.0f));
		for (int32 Index = 0; Index < board::Groomer::lampCount; ++Index)
		{
			const auto& Lamp = Lamps[static_cast<size_t>(Index)];
			Material->SetVectorParameterValue(Names[Index], FLinearColor(Lamp[0], Lamp[1], Lamp[2], Lamp[3]));
		}
	}
}

void ASnowCover::Restart(const board::State& State)
{
	Snow.reset(State.pos);
	PatchAt = FIntPoint(MAX_int32, 0);
}

void ASnowCover::Step(const board::State& State, const board::Tuning& Ride, const board::Ground& Ground, const board::Course& Course, double DeltaSeconds)
{
	const FTimedWork Timed(EWork::Snow);
	Snow.step(State, Ride, Ground, Course, DeltaSeconds);
}

void ASnowCover::Tumble(const rider::Animator& Animator, const board::State& State, const board::Course& Course, double DeltaSeconds)
{
	const FTimedWork Timed(EWork::Snow);
	rider::tumble(Animator, State, Course, Snow, DeltaSeconds);
}

void ASnowCover::Cake(UMeshComponent* Figure, rider::Caked& Caked, const rider::Animator& Animator, const board::State& State, const board::Course& Course, double DeltaSeconds)
{
	const bool bHad = Caked.most() > 0.0;
	Caked.update(Animator, State, Course, Snow, DeltaSeconds);
	UMaterialInstanceDynamic* Coat = Cast<UMaterialInstanceDynamic>(Figure->GetMaterial(0));
	if (!Coat || (!bHad && Caked.most() <= 0.0))
	{
		return;
	}
	// Three patches to a parameter, as Look/make_look.py reads them: Caked_0, Caked_1 and so on.
	const auto On = [&Caked](int32 Index) { return Index < rider::patchCount ? Caked.on[Index] : 0.0f; };
	for (int32 Index = 0; Index < rider::patchCount; Index += 3)
	{
		Coat->SetVectorParameterValue(FName(TEXT("Caked"), Index / 3 + 1), FLinearColor(On(Index), On(Index + 1), On(Index + 2)));
	}
}

void ASnowCover::Draw(const board::State& State, const board::Course& Course, const FVector& Eye, const std::vector<board::Grain>& Haze)
{
	const FTimedWork Timed(EWork::DrawSnow);
	SendTrack();
	// More of it lies ahead of the rider, where the camera looks.
	const double Ahead = 1.4 / FMath::Max(3.0, board::length(State.vel));
	const FVector2D Middle(State.pos.x + State.vel.x * Ahead, State.pos.y + State.vel.y * Ahead);
	const FIntPoint Under(FMath::RoundToInt32(Middle.X), FMath::RoundToInt32(Middle.Y));
	const bool bPatched = Course.paths.empty(); // snow that hangs or stands on end has no map of heights to lay it from
	Patch->SetVisibility(bPatched);
	if (bPatched && Under != PatchAt)
	{
		const FIntPoint Was = PatchAt;
		PatchAt = Under;
		LayPatch(Course, Was);
	}
	else if (bPatched && (Course.swell.high != 0.0 || bHeaved))
	{
		LiftPatch(Course);
	}
	DrawSwell(Course);
	bHeaved = Course.swell.high != 0.0;
	if (Broad)
	{
		const FLinearColor Centre(static_cast<float>(State.pos.x), static_cast<float>(State.pos.y), 0.0f);
		Broad->SetVectorParameterValue(TEXT("Centre"), Centre);
		Fine->SetVectorParameterValue(TEXT("Centre"), Centre);
		Plain->SetVectorParameterValue(TEXT("Centre"), Centre);
		Fine->SetVectorParameterValue(TEXT("Middle"), FLinearColor(static_cast<float>(Middle.X), static_cast<float>(Middle.Y), 0.0f));
		// Which way the board points, shorter as it leaves the snow. It shades what is under it.
		double Clear = FMath::Max(0.0, State.pos.z - Course.height(State.pos.x, State.pos.y));
		if (!Course.models.empty())
		{
			const board::Ground Lies = Course.under(State.pos);
			Clear = FMath::Max(0.0, board::dot(State.pos - Lies.point, Lies.normal));
		}
		const double Touching = State.fall == board::Fall::None ? FMath::Max(0.0, 1.0 - Clear / 0.25) : 0.0;
		// It is placed as seen from above, so on steep snow it would stretch into a bar.
		const double Level = FMath::Clamp((State.up.z - 0.6) / 0.2, 0.0, 1.0);
		const FVector Pointing = FVector(State.heading.x, State.heading.y, 0.0).GetSafeNormal() * Touching * Level;
		Broad->SetVectorParameterValue(TEXT("Board"), FLinearColor(Pointing));
		Fine->SetVectorParameterValue(TEXT("Board"), FLinearColor(Pointing));
		Plain->SetVectorParameterValue(TEXT("Board"), FLinearColor(Pointing));
		// A little smaller than the patch, so the two overlap instead of leaving a crack.
		Broad->SetVectorParameterValue(TEXT("Hole"), FLinearColor(PatchAt.X, PatchAt.Y, bPatched ? static_cast<float>(PatchSize / 2.0 - 0.1) : -1.0f));
	}
	PaintSpray(Eye, Haze, Snow.tune.filmed ? &Course : nullptr);
}

/** Sends the rows that changed to the texture. */
void ASnowCover::SendTrack()
{
	if (Snow.dirtyTo < Snow.dirtyFrom)
	{
		return;
	}
	constexpr uint32 Size = board::Snow::size, Pitch = Size * sizeof(board::Snow::Cell);
	const uint32 Rows = static_cast<uint32>(Snow.dirtyTo - Snow.dirtyFrom + 1);
	uint8* Copy = new uint8[Rows * Pitch]; // the render thread reads it later, then frees it
	FMemory::Memcpy(Copy, Snow.cells.data() + static_cast<size_t>(Snow.dirtyFrom) * Size, Rows * Pitch);
	FUpdateTextureRegion2D* Region = new FUpdateTextureRegion2D(0, static_cast<uint32>(Snow.dirtyFrom), 0, 0, Size, Rows);
	Snow.clearDirty();
	Track->UpdateTextureRegions(0, 1, Region, Pitch, sizeof(board::Snow::Cell), Copy, [](uint8* Data, const FUpdateTextureRegion2D* Regions)
	{
		delete[] Data;
		delete Regions;
	});
}

/** Up the hill's side and across it, as LayPatch and DrawSwell list their points. */
static void FaceUp(const TArray<FVector>& Points, int32 Rows, int32 Columns, TArray<FVector>& Normals)
{
	const auto At = [&](int32 I, int32 J) -> const FVector& { return Points[FMath::Clamp(I, 0, Rows - 1) * Columns + FMath::Clamp(J, 0, Columns - 1)]; };
	Normals.SetNumUninitialized(Points.Num());
	ParallelFor(Rows, [&](int32 I)
	{
		for (int32 J = 0; J < Columns; ++J)
		{
			Normals[I * Columns + J] = ((At(I + 1, J) - At(I - 1, J)) ^ (At(I, J + 1) - At(I, J - 1))).GetSafeNormal();
		}
	}, Rows < 100 ? EParallelForFlags::ForceSingleThread : EParallelForFlags::None);
}

/** Only the snow that heaves has moved since the patch was laid, so that alone is asked for again. */
void ASnowCover::LiftPatch(const board::Course& Course)
{
	TArray<FVector> Points = Laid, Normals;
	for (FVector& Point : Points)
	{
		Point.Z += 100.0 * Course.swell.at(Point.X / 100.0, Point.Y / 100.0);
	}
	FaceUp(Points, PatchSide, PatchSide, Normals);
	Patch->UpdateMeshSection(0, Points, Normals, TArray<FVector2D>(), TArray<FVector2D>(), TArray<FVector2D>(), TArray<FVector2D>(), TArray<FColor>(), TArray<FProcMeshTangent>());
}

/** Snow that heaves up in a scene: a sheet over what lies there, with its rim under the snow. */
void ASnowCover::DrawSwell(const board::Course& Course)
{
	const auto& Moved = Course.swell;
	Swell->SetVisibility(Moved.high > 0.0);
	if (Moved.high <= 0.0)
	{
		return;
	}
	constexpr int32 Rows = 21, Columns = 45;
	TArray<FVector> Points, Normals;
	TArray<FColor> Colors;
	Colors.Init(FColor(0, 0, 0), Rows * Columns);
	for (int32 I = 0; I < Rows; ++I)
	{
		for (int32 J = 0; J < Columns; ++J)
		{
			const double X = Moved.x + (2.0 * I / (Rows - 1) - 1.0) * Moved.length, Y = Moved.y + (2.0 * J / (Columns - 1) - 1.0) * Moved.width;
			Points.Add(FVector(X, Y, Course.snowTop(X, Y) + FMath::Min(0.012, Moved.at(X, Y) - 0.03)) * 100.0);
		}
	}
	FaceUp(Points, Rows, Columns, Normals);
	if (Swell->GetNumSections() > 0)
	{
		Swell->UpdateMeshSection(0, Points, Normals, TArray<FVector2D>(), Colors, TArray<FProcMeshTangent>());
		return;
	}
	TArray<int32> Triangles;
	for (int32 I = 0; I + 1 < Rows; ++I)
	{
		for (int32 J = 0; J + 1 < Columns; ++J)
		{
			const int32 A = I * Columns + J;
			Triangles.Append({A, A + 1, A + Columns, A + 1, A + Columns + 1, A + Columns});
		}
	}
	Swell->CreateMeshSection(0, Points, Triangles, Normals, TArray<FVector2D>(), Colors, TArray<FProcMeshTangent>(), false);
	Swell->SetMaterial(0, Broad);
}

void ASnowCover::LayPatch(const board::Course& Course, const FIntPoint& Was)
{
	TRACE_CPUPROFILER_EVENT_SCOPE(HeelsideLayPatch);
	// It moves by whole metres, so most of its points lie where others lay before, and only the new edge has to be asked for. Asking
	// for all of them took about 8 ms, once a metre. A blast changes the snow, so after one nothing is kept.
	constexpr int32 PerMetre = 20;
	static_assert(PerMetre * PatchCell == 1.0);
	const bool bKeep = LaidOn == &Course && Laid.Num() == PatchSide * PatchSide && LaidAfter == Course.blows() && FMath::Abs(static_cast<int64>(Was.X) - PatchAt.X) < 8 && FMath::Abs(static_cast<int64>(Was.Y) - PatchAt.Y) < 8;
	const FIntPoint Moved = bKeep ? (PatchAt - Was) * PerMetre : FIntPoint::ZeroValue;
	LaidOn = &Course;
	LaidAfter = Course.blows();
	TArray<FVector> Points, Normals;
	TArray<FColor> Colors;
	FGroomedBeds Beds;
	Points.SetNumUninitialized(PatchSide * PatchSide);
	Colors.SetNumUninitialized(PatchSide * PatchSide);
	if (Course.mountain)
	{
		Beds.SetNum(PatchSide * PatchSide);
		board::groomedRuns(); // made here if it wasn't yet, not by all threads at once
	}
	ParallelFor(PatchSide, [&](int32 I)
	{
		const double X = PatchAt.X - PatchSize / 2.0 + I * PatchCell;
		const int32 OldI = I + Moved.X;
		for (int32 J = 0; J < PatchSide; ++J)
		{
			const int32 Point = I * PatchSide + J, OldJ = J + Moved.Y;
			if (bKeep && OldI >= 0 && OldI < PatchSide && OldJ >= 0 && OldJ < PatchSide)
			{
				const int32 Old = OldI * PatchSide + OldJ;
				Points[Point] = Laid[Old];
				Colors[Point] = LaidColors[Old];
				if (Course.mountain)
				{
					Beds.Copy(Point, LaidBeds, Old);
				}
				continue;
			}
			const double Y = PatchAt.Y - PatchSize / 2.0 + J * PatchCell;
			const double Heaved = Course.swell.high != 0.0 ? Course.swell.at(X, Y) : 0.0;
			Points[Point] = FVector(X, Y, Course.snowTop(X, Y) - Heaved) * 100.0;
			// Green is how grey it is, up to 100, as more marks a shape standing on the hill. Blue is packed snow, as on the mountain's own tiles, and alpha is how firm it is.
			Colors[Point] = FColor(static_cast<uint8>(255.0 * Course.iceAt(X, Y)), static_cast<uint8>(100.0 * FMath::Clamp(Course.greyAt(X, Y), 0.0, 1.0)), static_cast<uint8>(255.0 * Course.wornAt(X, Y)), static_cast<uint8>(255.0 * Course.firmAt(X, Y)));
			if (Course.mountain)
			{
				Beds.Set(Point, X, Y);
			}
		}
	});
	Laid = Points;
	LaidColors = Colors;
	LaidBeds = Beds;
	if (Course.swell.high != 0.0)
	{
		for (FVector& Point : Points)
		{
			Point.Z += 100.0 * Course.swell.at(Point.X / 100.0, Point.Y / 100.0);
		}
	}
	FaceUp(Points, PatchSide, PatchSide, Normals);
	const bool bDug = Course.models.digsAbout(PatchAt.X, PatchAt.Y, PatchSize);
	TArray<bool> Gone;
	if (bDug)
	{
		Gone.SetNumUninitialized(PatchSide * PatchSide);
		ParallelFor(PatchSide, [&](int32 I)
		{
			for (int32 J = 0; J < PatchSide; ++J)
			{
				Gone[I * PatchSide + J] = Course.dug(PatchAt.X - PatchSize / 2.0 + I * PatchCell, PatchAt.Y - PatchSize / 2.0 + J * PatchCell);
			}
		});
	}
	const bool bSameSquares = !bDug && !bHoled;
	bHoled = bDug;
	if (Patch->GetNumSections() > 0 && bSameSquares)
	{
		Patch->UpdateMeshSection(0, Points, Normals, Beds.Across, Beds.Share, Beds.Along, TArray<FVector2D>(), Colors, TArray<FProcMeshTangent>());
		return;
	}
	TArray<int32> Triangles;
	Triangles.Reserve((PatchSide - 1) * (PatchSide - 1) * 6);
	for (int32 I = 0; I + 1 < PatchSide; ++I)
	{
		for (int32 J = 0; J + 1 < PatchSide; ++J)
		{
			const int32 A = I * PatchSide + J;
			if (bDug && (Gone[A] || Gone[A + 1] || Gone[A + PatchSide] || Gone[A + PatchSide + 1]))
			{
				continue;
			}
			Triangles.Append({A, A + 1, A + PatchSide, A + 1, A + PatchSide + 1, A + PatchSide});
		}
	}
	Patch->CreateMeshSection(0, Points, Triangles, Normals, Beds.Across, Beds.Share, Beds.Along, TArray<FVector2D>(), Colors, TArray<FProcMeshTangent>(), false);
	Patch->SetMaterial(0, Fine);
}

/** One square a clump, turned to the eye. All of them are always there, the spare ones with no size. */
void ASnowCover::PaintSpray(const FVector& Eye, const std::vector<board::Grain>& Haze, const board::Course* Above)
{
	TRACE_CPUPROFILER_EVENT_SCOPE(HeelsideSpray);
	// In blocks, so that what is not in the air costs nothing, but few of them, as each costs something to send: a block is a section of its own, and an empty one is hidden and left alone.
	constexpr int32 Block = 370, Blocks = (board::Snow::maxGrains + board::Gusts::mostHaze + Block - 1) / Block;
	const int32 Clumps = static_cast<int32>(Snow.grains.size()), Flying = Clumps + static_cast<int32>(Haze.size());
	TArray<FVector> Normals;
	Normals.Init(FVector::UpVector, Block * 4);
	if (Spray->GetNumSections() == 0)
	{
		TArray<int32> Triangles;
		TArray<FVector> Points;
		TArray<FVector2D> UVs;
		TArray<FColor> Colors;
		Points.SetNumZeroed(Block * 4);
		UVs.SetNumZeroed(Block * 4);
		Colors.SetNumZeroed(Block * 4);
		for (int32 A = 0; A < Block * 4; A += 4)
		{
			Triangles.Append({A, A + 1, A + 2, A + 1, A + 3, A + 2});
		}
		UMaterialInterface* Material = Spray->GetMaterial(0);
		for (int32 Section = 0; Section < Blocks; ++Section)
		{
			Spray->CreateMeshSection(Section, Points, Triangles, Normals, UVs, Colors, TArray<FProcMeshTangent>(), false);
			Spray->SetMaterial(Section, Material);
			Spray->SetMeshSectionVisible(Section, false);
		}
	}
	struct FSquares
	{
		TArray<FVector> Points;
		TArray<FVector2D> UVs;
		TArray<FColor> Colors;
	};
	TArray<FSquares> Squares;
	Squares.SetNum(FMath::Min(Blocks, FMath::DivideAndRoundUp(Flying, Block)));
	ParallelFor(Squares.Num(), [&](int32 Section)
	{
		FSquares& Of = Squares[Section];
		Of.Points.SetNumUninitialized(Block * 4);
		Of.UVs.SetNumUninitialized(Block * 4);
		Of.Colors.SetNumUninitialized(Block * 4);
		FillSpray(Section * Block, Eye, Haze, Above, Of.Points, Of.UVs, Of.Colors);
	}, Squares.Num() < 3 ? EParallelForFlags::ForceSingleThread : EParallelForFlags::None);
	for (int32 Section = 0; Section < Blocks; ++Section)
	{
		const bool bUsed = Section * Block < Flying;
		if (Spray->IsMeshSectionVisible(Section) != bUsed)
		{
			Spray->SetMeshSectionVisible(Section, bUsed);
		}
		if (bUsed)
		{
			Spray->UpdateMeshSection(Section, Squares[Section].Points, Normals, Squares[Section].UVs, Squares[Section].Colors, TArray<FProcMeshTangent>());
		}
	}
}

/** Lays out as many squares as Points has room for, from the clump or haze numbered First on. Those left over have no size.
 * With Above, none dips into that course's snow, which would cut it off along a straight line. */
void ASnowCover::FillSpray(int32 First, const FVector& Eye, const std::vector<board::Grain>& Haze, const board::Course* Above, TArray<FVector>& Points, TArray<FVector2D>& UVs, TArray<FColor>& Colors) const
{
	const auto Find = [&](int32 Number) -> const board::Grain* // the haze of the gusts comes after the clumps
	{
		const int32 Beyond = Number - static_cast<int32>(Snow.grains.size());
		return Beyond < 0 ? &Snow.grains[static_cast<size_t>(Number)] : Beyond < static_cast<int32>(Haze.size()) ? &Haze[static_cast<size_t>(Beyond)] : nullptr;
	};
	const board::Grain* Leader = Find(First);
	const FVector Middle = Leader ? FVector(Leader->pos.x, Leader->pos.y, Leader->pos.z) * 100.0 : Eye;
	for (int32 Index = 0; Index < Points.Num() / 4; ++Index)
	{
		const board::Grain* Found = Find(First + Index);
		FVector Centre = Middle, Across = FVector::ZeroVector, Over = FVector::ZeroVector;
		Paint::float4 Clump(0.0, 0.0, 0.0, 0.0);
		FColor Color(0, 0, 0, 0);
		if (Found)
		{
			const board::Grain& Grain = *Found;
			const double Id = Grain.id % 4095;
			Clump = Paint::Clump(Grain.volume * 1000.0, Grain.age, Id);
			if (Clump.Y <= 0.0)
			{
				Clump.X = 0.0; // faded away, but fine snow hangs on and grows, and would still cost its full size to draw
			}
			Centre = FVector(Grain.pos.x, Grain.pos.y, Grain.pos.z) * 100.0;
			// No clump covers more than about a third of the picture's height, or one that drifts past the eye would fill it.
			Clump.X = FMath::Min(Clump.X, FVector::Distance(Eye, Centre) * 0.0033);
			if (Paint::Powder(Grain.volume * 1000.0, Id))
			{
				const FVector Body = FVector(Snow.still.mover.x, Snow.still.mover.y, Snow.still.mover.z) * 100.0 - Eye, Out = Centre - Eye;
				const FVector Line = Body.GetSafeNormal();
				const double Along = Out | Line;
				Clump.Y *= Paint::PowderClears((Out - Line * Along).Size() / 100.0, Along / 100.0, Body.Size() / 100.0, Clump.X);
			}
			const FVector Toward = (Eye - Centre).GetSafeNormal();
			// Drawn out along its flight, as the eye sees it.
			const FVector Going(Grain.stroke().x, Grain.stroke().y, Grain.stroke().z);
			Across = FVector::VectorPlaneProject(Going, Toward).GetSafeNormal(UE_SMALL_NUMBER, FVector::UpVector ^ Toward) * Clump.X * 50.0;
			Over = (Toward ^ Across) / Paint::ClumpStretch(Grain.volume * 1000.0, Going.Size(), Id);
			if (Above && Clump.X > 0.0)
			{
				double Under = 0.0;
				for (int32 Corner = 0; Corner < 4; ++Corner)
				{
					const FVector At = Centre + Across * (Corner & 1 ? 1.0 : -1.0) + Over * (Corner & 2 ? 1.0 : -1.0);
					Under = FMath::Max(Under, Above->snowTop(At.X / 100.0, At.Y / 100.0) * 100.0 + 3.0 - At.Z);
				}
				// Nearer and smaller, so that it looks the same. At most half a metre, or it would come out in front of the rider.
				const double Away = FVector::Distance(Eye, Centre), Nearer = FMath::Min3(Under / FMath::Max(0.3, Toward.Z), 50.0, Away * 0.5);
				Centre += Toward * Nearer;
				Across *= 1.0 - Nearer / Away;
				Over *= 1.0 - Nearer / Away;
			}
			const uint8 Tone = static_cast<uint8>(255.0 * Paint::ClumpInk(Grain.volume * 1000.0, Id));
			Color = FColor(Tone, Tone, Tone, static_cast<uint8>(255.0 * Clump.Y));
		}
		for (int32 Corner = 0; Corner < 4; ++Corner)
		{
			const double U = Corner & 1, V = Corner >> 1;
			Points[Index * 4 + Corner] = Centre + Across * (2.0 * U - 1.0) + Over * (2.0 * V - 1.0);
			UVs[Index * 4 + Corner] = FVector2D((Clump.Z + 0.02 + 0.96 * U) / 4.0, (Clump.W + 0.02 + 0.96 * V) / 4.0);
			Colors[Index * 4 + Corner] = Color;
		}
	}
}
