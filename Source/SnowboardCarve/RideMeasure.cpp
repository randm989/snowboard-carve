#include "RideMeasure.h"

#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PrimitiveComponent.h"
#include "DynamicRHI.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformTime.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/App.h"
#include "Misc/CommandLine.h"
#include "Misc/DateTime.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "RenderTimer.h"
#include "ProfilingDebugging/CpuProfilerTrace.h"
#include "RideLook.h"
#include "SceneryActor.h"
#include "TestCourse.h"

namespace
{
	constexpr int32 Spots = 4, Rounds = 5;
	constexpr int32 Counted = 12;		  // pictures that are timed at a turn
	constexpr int32 LongSkip = 40;		  // for what makes Unreal build meshes again
	constexpr int32 RideSteps = 120 * 8;  // to each spot
	constexpr double Settling = 3.0;	  // s before anything is timed at a spot

	bool bCounting = false; // this frame's work, as it is a frame of riding
	uint64 Worked[static_cast<int32>(EWork::Count)] = {};
	uint64 WorkedBefore[static_cast<int32>(EWork::Count)] = {}; // at the last picture
	const TCHAR* const WorkNames[] = {TEXT("riding physics"), TEXT("snow and its dents"), TEXT("other people"), TEXT("rider's body"), TEXT("animals, gusts"), TEXT("sound"), TEXT("camera, streaming"), TEXT("drawing people"), TEXT("drawing snow, spray"), TEXT("menus and gauges")};
	static_assert(UE_ARRAY_COUNT(WorkNames) == static_cast<int32>(EWork::Count));

	void Set(const TCHAR* Name, const TCHAR* Value)
	{
		if (IConsoleVariable* Variable = IConsoleManager::Get().FindConsoleVariable(Name))
		{
			Variable->Set(Value, ECVF_SetByConsole);
		}
	}

	double Middle(TArray<double> Of)
	{
		if (Of.IsEmpty())
		{
			return 0.0;
		}
		Of.Sort();
		return (Of[(Of.Num() - 1) / 2] + Of[Of.Num() / 2]) / 2.0;
	}
}

FTimedWork::FTimedWork(EWork InWork) : Work(InWork), Began(bCounting ? FPlatformTime::Cycles64() : 0)
{
#if CPUPROFILERTRACE_ENABLED
	if (bool(CpuChannel))
	{
		FCpuProfilerTrace::OutputBeginDynamicEvent(WorkNames[static_cast<int32>(Work)]); // the usual macro would keep the first name for all
	}
#endif
}

FTimedWork::~FTimedWork()
{
	TRACE_CPUPROFILER_EVENT_MANUAL_END();
	if (Began)
	{
		Worked[static_cast<int32>(Work)] += FPlatformTime::Cycles64() - Began;
	}
}

bool FRideMeasure::IsOn()
{
	static const bool bOn = FParse::Param(FCommandLine::Get(), TEXT("measure"));
	return bOn;
}

FRideMeasure::FRideMeasure(ATestCourse& InCourse) : Course(InCourse)
{
	Set(TEXT("t.MaxFPS"), TEXT("0"));
	Set(TEXT("r.VSync"), TEXT("0"));
	Set(TEXT("r.ProfileGPU.ShowUI"), TEXT("0"));
	Usual.SetNum(Spots);
}

FRideMeasure::~FRideMeasure() = default;

bool FRideMeasure::Wants(board::LessonStart& Start)
{
	if (bPlaced || bOver)
	{
		return false;
	}
	bPlaced = true;
	StepsLeft = RideSteps;
	Waited = 0.0;
	const board::Course& Hill = *Course.GetCourse();
	const double Share = (Spot + 0.25) / Spots;
	Start.speed = 8.0;
	Start.heading = {1, 0, 0};
	if (Hill.mountain)
	{
		const int32 Longest = static_cast<int32>(Hill.mountain->trails[0].points.size());
		board::Vec3 At;
		Hill.mountain->dropAt(0, static_cast<int32>(Share * Longest), At, Start.heading);
		Start.x = At.x;
		Start.y = At.y;
		StepsLeft = 120; // the scripted rider only knows single runs
	}
	else
	{
		Start.x = Share * Hill.length;
		Start.y = Hill.trackCentre(Start.x);
		Start.heading = {1, Hill.trackCentre(Start.x + 1.0) - Start.y, 0};
	}
	Pilot = MakeUnique<board::Pilot>(Hill, board::skills::expert, 3);
	return true;
}

board::Input FRideMeasure::Ride(const board::State& State, double StepSeconds)
{
	if (StepsLeft <= 0) // the frame has more steps in it
	{
		return {};
	}
	--StepsLeft;
	return Course.GetCourse()->mountain ? board::Input() : (*Pilot)(State, StepSeconds);
}

FRideMeasure::FTimes FRideMeasure::Now()
{
	FTimes Times;
	Times.Graphics = FPlatformTime::ToMilliseconds(RHIGetGPUFrameCycles(0));
	Times.Render = FPlatformTime::ToMilliseconds(GRenderThreadTime);
	Times.Game = FPlatformTime::ToMilliseconds(GGameThreadTime);
	Times.Whole = FApp::GetDeltaTime() * 1000.0;
	return Times;
}

TArray<UPrimitiveComponent*> FRideMeasure::Find(FName Tag) const
{
	TArray<UPrimitiveComponent*> All;
	for (TActorIterator<AActor> Actor(Course.GetWorld()); Actor; ++Actor)
	{
		Actor->ForEachComponent<UPrimitiveComponent>(false, [&](UPrimitiveComponent* Piece)
		{
			if (Piece->ComponentHasTag(Tag))
			{
				All.Add(Piece);
			}
		});
	}
	return All;
}

/** Hidden from the player's view only, so that no mesh has to be made again. */
void FRideMeasure::AddHidden(const TCHAR* Name, const TArray<FName>& Tags)
{
	Parts.Add({Name, [this, Tags](bool bOut)
	{
		if (APlayerController* Player = Course.GetWorld()->GetFirstPlayerController())
		{
			Player->HiddenPrimitiveComponents.Reset();
			for (const FName& Tag : Tags)
			{
				for (UPrimitiveComponent* Piece : bOut ? Find(Tag) : TArray<UPrimitiveComponent*>())
				{
					Player->HiddenPrimitiveComponents.Add(Piece);
				}
			}
		}
	}});
}

void FRideMeasure::AddSetting(const FString& Name, const FString& Value)
{
	const IConsoleVariable* Variable = IConsoleManager::Get().FindConsoleVariable(*Name);
	if (!Variable)
	{
		UE_LOG(LogTemp, Warning, TEXT("Measure: this engine has no %s"), *Name);
		return;
	}
	const FString Was = Variable->GetString();
	Parts.Add({Name + TEXT("=") + Value, [Name, Value, Was](bool bOut) { Set(*Name, bOut ? *Value : *Was); }, LongSkip});
}

void FRideMeasure::AddNearOnly(const TCHAR* Name, FName Tag, int32 Metres)
{
	TMap<TWeakObjectPtr<UInstancedStaticMeshComponent>, FIntPoint> Reach;
	for (UPrimitiveComponent* Piece : Find(Tag))
	{
		if (UInstancedStaticMeshComponent* Copies = Cast<UInstancedStaticMeshComponent>(Piece))
		{
			Reach.Add(Copies, FIntPoint(Copies->InstanceStartCullDistance, Copies->InstanceEndCullDistance));
		}
	}
	Parts.Add({Name, [Reach, Metres](bool bOut)
	{
		for (const auto& Copies : Reach)
		{
			if (Copies.Key.IsValid())
			{
				Copies.Key->SetCullDistances(bOut ? Metres * 100 : Copies.Value.X, bOut ? Metres * 100 : Copies.Value.Y);
			}
		}
	}, LongSkip});
}

void FRideMeasure::AddParts()
{
	// The tags are given where the meshes are made.
	AddHidden(TEXT("trees"), {TEXT("trees")});
	AddHidden(TEXT("birches"), {TEXT("birches")});
	AddHidden(TEXT("tree lights"), {TEXT("lights")});
	AddHidden(TEXT("rocks, fences, lift"), {TEXT("props")});
	AddHidden(TEXT("the run's snow"), {TEXT("ground"), TEXT("rough")});
	AddHidden(TEXT("land beside the run"), {TEXT("land")});
	AddHidden(TEXT("fine snow and trail"), {TEXT("patch")});
	AddHidden(TEXT("flying snow"), {TEXT("spray"), TEXT("flakes")});
	AddHidden(TEXT("the rider"), {TEXT("rider")});
	AddHidden(TEXT("other people, tracks"), {TEXT("people")});
	AddHidden(TEXT("animals"), {TEXT("life")});
	AddNearOnly(TEXT("trees past 120 m"), TEXT("trees"), 120);
	AddNearOnly(TEXT("rocks etc. past 120 m"), TEXT("props"), 120);
	if (Course.GetCourse()->fold.empty() && !Course.GetCourse()->mountain && Course.GetCourse()->paths.empty()) // else there is no rough ground, or KeepInSight chooses
	{
		Parts.Add({TEXT("fine ground past 100 m"), [this](bool bOut)
		{
			// The rough ground begins there instead, still a little before the fine one ends.
			for (UPrimitiveComponent* Piece : Find(TEXT("ground")))
			{
				Piece->SetCullDistance((bOut ? 110.0f : static_cast<float>(ATestCourse::FineTo)) * 100.0f);
			}
			for (UPrimitiveComponent* Piece : Find(TEXT("rough")))
			{
				Piece->MinDrawDistance = (bOut ? 100.0f : static_cast<float>(ATestCourse::RoughFrom)) * 100.0f + 2.0f * static_cast<float>(Piece->Bounds.SphereRadius); // as BuildHill
				Piece->MarkRenderStateDirty();
			}
		}, LongSkip});
	}
	Parts.Add({TEXT("live shadows"), [this](bool bOut) { Course.GetScenery()->ShowForMeasure(!bOut, true); }});
	Parts.Add({TEXT("ink over the picture"), [this](bool bOut) { Course.GetScenery()->ShowForMeasure(true, !bOut); }});
	Parts.Add({TEXT("snow painted plain"), [this](bool bOut)
	{
		if (!bOut)
		{
			for (const auto& Was : Painted)
			{
				for (int32 Slot = 0; Was.Key.IsValid() && Slot < Was.Value.Num(); ++Slot)
				{
					Was.Key->SetMaterial(Slot, Was.Value[Slot].Get());
				}
			}
			Painted.Reset();
			return;
		}
		UMaterialInterface* Plain = URideLook::Material(ELook::Metal, &Course);
		for (const TCHAR* Tag : {TEXT("ground"), TEXT("rough"), TEXT("land"), TEXT("patch")})
		{
			for (UPrimitiveComponent* Piece : Find(Tag))
			{
				TArray<TWeakObjectPtr<UMaterialInterface>>& Was = Painted.Add(Piece);
				for (int32 Slot = 0; Slot < Piece->GetNumMaterials(); ++Slot)
				{
					Was.Add(Piece->GetMaterial(Slot));
					Piece->SetMaterial(Slot, Plain);
				}
			}
		}
	}, LongSkip});
	// Two things in the snow's paint, each by itself, so that they are weighed in the same run as the whole of it.
	const auto AddPaint = [this](const TCHAR* Name, FName Parameter)
	{
		Parts.Add({Name, [this, Parameter](bool bOut)
		{
			for (const TCHAR* Tag : {TEXT("ground"), TEXT("rough"), TEXT("land"), TEXT("patch")})
			{
				for (UPrimitiveComponent* Piece : Find(Tag))
				{
					for (int32 Slot = 0; Slot < Piece->GetNumMaterials(); ++Slot)
					{
						if (UMaterialInstanceDynamic* Paint = Cast<UMaterialInstanceDynamic>(Piece->GetMaterial(Slot)))
						{
							Paint->SetScalarParameterValue(Parameter, bOut ? 0.0f : 1.0f);
						}
					}
				}
			}
		}});
	};
	AddPaint(TEXT("grain of packed snow"), TEXT("Grain"));
	AddPaint(TEXT("shade at the feet"), TEXT("Feet"));
	AddSetting(TEXT("ride.Clips"), TEXT("0"));
	AddSetting(TEXT("r.ScreenPercentage"), TEXT("50"));
	FString Asked; // -measuresettings=r.One=0,r.Two=1 tries more of the engine's own
	if (FParse::Value(FCommandLine::Get(), TEXT("measuresettings="), Asked, false))
	{
		TArray<FString> Settings;
		Asked.ParseIntoArray(Settings, TEXT(","));
		for (const FString& Setting : Settings)
		{
			FString Name, Value;
			if (Setting.Split(TEXT("="), &Name, &Value))
			{
				AddSetting(Name, Value);
			}
		}
	}
	if (FParse::Param(FCommandLine::Get(), TEXT("measurequick"))) // the ink alone, whose time says how fast the graphics chip was going
	{
		Parts.RemoveAll([](const FPart& Part) { return !Part.Name.StartsWith(TEXT("ink")); });
	}
	Saved.SetNum(Parts.Num());
	for (TArray<TArray<FTimes>>& Part : Saved)
	{
		Part.SetNum(Spots);
	}
}

bool FRideMeasure::Next(const board::State& State)
{
	if (bOver)
	{
		return true;
	}
	if (StepsLeft > 0)
	{
		// The first second still has the work of the start in it. On the mountain that is all there is, and putting up a whole new
		// piece of it takes 100 ms, so nothing there counts as riding. Its long pictures are in the log of any real ride.
		bCounting = !Course.GetCourse()->mountain && StepsLeft < RideSteps - 120;
		if (bCounting)
		{
			Ridden.Add(Now());
			NoteSlow(State);
		}
		FMemory::Memcpy(WorkedBefore, Worked, sizeof(Worked));
		return false;
	}
	bCounting = false;
	if (Waited < Settling)
	{
		if (Waited == 0.0)
		{
			Reached.Add(State.pos.x);
			if (Parts.IsEmpty())
			{
				AddParts();
			}
			Round = Turn = Picture = 0;
			Sum = Before = FTimes();
		}
		Waited += FMath::Max(FApp::GetDeltaTime(), 1e-3);
		if (Waited >= Settling)
		{
			UE_LOG(LogTemp, Display, TEXT("Measure: spot %d of %d, %.0f m down. The engine's own list of this picture follows."), Spot + 1, Spots, State.pos.x);
			GEngine->Exec(Course.GetWorld(), TEXT("ProfileGPU"));
			Picture = -60; // it takes a while
		}
		return true;
	}
	// Turns go: whole picture, first part out, whole picture, second part out, and so on. An even one is whole.
	const bool bWhole = Turn % 2 == 0;
	const int32 Skip = bWhole ? (Turn > 0 ? Parts[Turn / 2 - 1].Skip : 8) : Parts[Turn / 2].Skip;
	if (Picture++ < Skip)
	{
		return true;
	}
	const FTimes Seen = Now();
	Sum.Graphics += Seen.Graphics / Counted;
	Sum.Render += Seen.Render / Counted;
	Sum.Game += Seen.Game / Counted;
	Sum.Whole += Seen.Whole / Counted;
	if (Picture < Skip + Counted)
	{
		return true;
	}
	if (bWhole)
	{
		Usual[Spot].Add(Sum);
		if (Turn > 0) // the part before it was compared with the whole picture on one side only so far
		{
			FTimes& Last = Saved[Turn / 2 - 1][Spot].Last();
			Last.Graphics += (Before.Graphics + Sum.Graphics) / 2.0;
			Last.Render += (Before.Render + Sum.Render) / 2.0;
			Last.Game += (Before.Game + Sum.Game) / 2.0;
			Last.Whole += (Before.Whole + Sum.Whole) / 2.0;
		}
		Before = Sum;
	}
	else
	{
		Saved[Turn / 2][Spot].Add({-Sum.Graphics, -Sum.Render, -Sum.Game, -Sum.Whole});
		Parts[Turn / 2].Out(false);
	}
	Sum = FTimes();
	Picture = 0;
	if (++Turn > Parts.Num() * 2)
	{
		Turn = 0;
		if (++Round >= Rounds)
		{
			bPlaced = false;
			bOver = ++Spot >= Spots;
			if (bOver)
			{
				Report();
			}
		}
	}
	else if (Turn % 2 == 1)
	{
		Parts[Turn / 2].Out(true);
	}
	return true;
}

/** What the game was doing in a picture that took long. */
void FRideMeasure::NoteSlow(const board::State& State)
{
	const FTimes& Seen = Ridden.Last();
	if (Seen.Whole < 1000.0 / 60.0)
	{
		return;
	}
	FString Line = FString::Printf(TEXT("  %5.1f ms at %4.0f m: graphics %.1f, render thread %.1f, game thread %.1f"), Seen.Whole, State.pos.x, Seen.Graphics, Seen.Render, Seen.Game);
	for (int32 Index = 0; Index < static_cast<int32>(EWork::Count); ++Index)
	{
		if (const double Took = FPlatformTime::ToMilliseconds64(Worked[Index] - WorkedBefore[Index]); Took > 1.0)
		{
			Line += FString::Printf(TEXT(", %s %.1f"), WorkNames[Index], Took);
		}
	}
	Slow.Emplace(Seen.Whole, Line);
}

void FRideMeasure::Report()
{
	const board::Course& Hill = *Course.GetCourse();
	const FString Key = UTF8_TO_TCHAR(board::levelOf(Hill.id).key);
	const auto Pick = [](const TArray<FTimes>& From, double FTimes::*Which)
	{
		TArray<double> All;
		for (const FTimes& Times : From)
		{
			All.Add(Times.*Which);
		}
		return All;
	};
	FString Text = FString::Printf(TEXT("%s, %s\n"), *Key, *GRHIAdapterName);
	if (TArray<double> Frames = Pick(Ridden, &FTimes::Whole); !Frames.IsEmpty())
	{
		Frames.Sort();
		double Total = 0.0;
		for (const double Frame : Frames)
		{
			Total += Frame;
		}
		Text += FString::Printf(TEXT("\nRiding: %.0f fps on average, %.0f in the slowest hundredth. The middle picture: graphics %.2f ms, render thread %.2f, game thread %.2f.\nThe game's own work, ms a picture:\n"),
			1000.0 * Frames.Num() / Total, 1000.0 / Frames[FMath::Min(Frames.Num() - 1, Frames.Num() * 99 / 100)], Middle(Pick(Ridden, &FTimes::Graphics)), Middle(Pick(Ridden, &FTimes::Render)), Middle(Pick(Ridden, &FTimes::Game)));
		for (int32 Index = 0; Index < static_cast<int32>(EWork::Count); ++Index)
		{
			Text += FString::Printf(TEXT("  %-22s %6.2f\n"), WorkNames[Index], FPlatformTime::ToMilliseconds64(Worked[Index]) / Frames.Num());
		}
		Slow.Sort([](const TPair<double, FString>& A, const TPair<double, FString>& B) { return A.Key > B.Key; });
		Text += FString::Printf(TEXT("\nPictures below 60 fps: %d of %d. The slowest, with the game's work that took over 1 ms:\n"), Slow.Num(), Frames.Num());
		for (int32 Index = 0; Index < FMath::Min(Slow.Num(), 15); ++Index)
		{
			Text += Slow[Index].Value + TEXT("\n");
		}
	}
	Text += TEXT("\nStanding still, graphics ms. What is saved by taking each thing out, at each spot, then the middle of them and of the render thread:\n");
	FString Head = FString::Printf(TEXT("  %-24s"), TEXT("m down the run")), Whole = FString::Printf(TEXT("  %-24s"), TEXT("the whole picture"));
	TArray<double> Wholes, Renders;
	for (int32 At = 0; At < Spots; ++At)
	{
		Head += FString::Printf(TEXT(" %7.0f"), Reached[At]);
		Wholes.Add(Middle(Pick(Usual[At], &FTimes::Graphics)));
		Renders.Add(Middle(Pick(Usual[At], &FTimes::Render)));
		Whole += FString::Printf(TEXT(" %7.2f"), Wholes.Last());
	}
	Text += Head + TEXT("  |  middle  render\n") + Whole + FString::Printf(TEXT("  | %7.2f %7.2f\n"), Middle(Wholes), Middle(Renders));
	for (int32 Part = 0; Part < Parts.Num(); ++Part)
	{
		TArray<double> Each, Render;
		FString Line = FString::Printf(TEXT("  %-24s"), *Parts[Part].Name);
		for (int32 At = 0; At < Spots; ++At)
		{
			Each.Add(Middle(Pick(Saved[Part][At], &FTimes::Graphics)));
			Render.Add(Middle(Pick(Saved[Part][At], &FTimes::Render)));
			Line += FString::Printf(TEXT(" %7.2f"), Each.Last());
		}
		Text += Line + FString::Printf(TEXT("  | %7.2f %7.2f\n"), Middle(Each), Middle(Render));
	}
	const FString File = FPaths::ProjectSavedDir() / TEXT("Measure") / FString::Printf(TEXT("%s_%s.txt"), *Key, *FDateTime::Now().ToString(TEXT("%Y%m%d_%H%M%S")));
	FFileHelper::SaveStringToFile(Text, *File);
	UE_LOG(LogTemp, Display, TEXT("Measure: written to %s\n%s"), *File, *Text);
}
