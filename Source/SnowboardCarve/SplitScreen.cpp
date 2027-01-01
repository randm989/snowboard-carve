#include "SplitScreen.h"

#include "Courses.h"
#include "Engine/GameEngine.h"
#include "GenericPlatform/GenericWindow.h"
#include "HAL/PlatformProcess.h"
#include "HAL/PlatformTime.h"
#include "Misc/App.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "UnrealEngine.h"
#include "Widgets/SWindow.h"

#if PLATFORM_WINDOWS
#include "Windows/AllowWindowsPlatformTypes.h"
#include "PairWindows.h"
#include "Windows/HideWindowsPlatformTypes.h"

struct FSplitScreen::FWindows
{
	pairwindows::Memory Memory;
	pairwindows::Was Before;
	pairwindows::Lookout Lookout;

	/** Our own window, or 0 while there is none. */
	static uint64 Own()
	{
		const UGameEngine* Game = Cast<UGameEngine>(GEngine);
		const TSharedPtr<SWindow> Window = Game ? Game->GameViewportWindow.Pin() : nullptr;
		const TSharedPtr<FGenericWindow> Native = Window ? Window->GetNativeWindow() : nullptr;
		return Native ? static_cast<uint64>(reinterpret_cast<UPTRINT>(Native->GetOSWindowHandle())) : 0;
	}
};

FSplitScreen::FSplitScreen()
{
	uint32 First = 0;
	if (!FParse::Value(FCommandLine::Get(), TEXT("pair="), First))
	{
		return;
	}
	Windows = MakeUnique<FWindows>();
	Pair = static_cast<board::Pair*>(Windows->Memory.open(First, sizeof(board::Pair), false));
	Other = FPlatformProcess::OpenProcess(First);
	Half = 2;
	if (!Pair || !Pair->good())
	{
		UE_LOG(LogTemp, Error, TEXT("Split screen: there is no first half to join"));
		LetGo();
		FPlatformMisc::RequestExit(true); // at once: Unreal would go on loading, and then wait for a model for ever
		return;
	}
	Link = MakeUnique<board::PairLink>(*Pair, 1);
	FApp::SetUnfocusedVolumeMultiplier(1.0f); // only one of the two windows can be in front
}

FSplitScreen::~FSplitScreen()
{
	if (Pair)
	{
		Pair->over = 1;
	}
	LetGo();
}

bool FSplitScreen::CanStart()
{
	return FWindows::Own() != 0 && !GIsEditor;
}

void FSplitScreen::Start(int32 CourseNumber, int64 Pad)
{
	const uint64 Window = FWindows::Own();
	int32 X = 0, Y = 0, Wide = 0, Tall = 0;
	if (Half != 0 || !pairwindows::pictureOf(Window, X, Y, Wide, Tall))
	{
		return;
	}
	Windows = MakeUnique<FWindows>();
	const uint32 Process = FPlatformProcess::GetCurrentProcessId();
	Pair = static_cast<board::Pair*>(Windows->Memory.open(Process, sizeof(board::Pair), true));
	if (!Pair)
	{
		UE_LOG(LogTemp, Error, TEXT("Split screen: Windows gives no memory to share"));
		LetGo();
		return;
	}
	Pair->begin();
	Pair->halves[0].window = Window;
	Link = MakeUnique<board::PairLink>(*Pair, 0);
	bShown = bCounted = false;
	Seats.begin(Pad);
	Swaps = 0;

	const board::OwnLevel* Own = board::ownLevel(static_cast<board::CourseId>(CourseNumber - 1)); // by name, for it may have another number there
	const FString Run = Own ? FString::Printf(TEXT("-levelkey=%s"), UTF8_TO_TCHAR(Own->key.c_str())) : FString::Printf(TEXT("-course=%d"), CourseNumber);
	FString Line = FString::Printf(TEXT("-pair=%u -saveddirsuffix=Two -ride %s -nofilm -nosplash -windowed -resx=%d -resy=%d -winx=%d -winy=%d"), Process, *Run, Wide / 2, Tall, X, Y);
	if (FPaths::IsProjectFilePathSet() && !FPlatformProperties::RequiresCookedData())
	{
		Line = FString::Printf(TEXT("\"%s\" -game %s"), *FPaths::ConvertRelativePathToFull(FPaths::GetProjectFilePath()), *Line);
	}
	// It loads behind this window, which keeps the keyboard.
	pairwindows::keepInFront(true);
	pairwindows::putAbove(Window, true);
	Other = FPlatformProcess::CreateProc(FPlatformProcess::ExecutablePath(), *Line, true, false, false, nullptr, 0, nullptr, nullptr);
	Half = 1;
	AskedAt = FPlatformTime::Seconds();
	if (!Other.IsValid())
	{
		UE_LOG(LogTemp, Error, TEXT("Split screen: the second copy of the game does not start"));
		End();
		return;
	}
	FApp::SetUnfocusedVolumeMultiplier(1.0f);
	UE_LOG(LogTemp, Display, TEXT("Split screen: starting the second half"));
}

void FSplitScreen::End()
{
	if (Half == 0)
	{
		return;
	}
	Pair->over = 1;
	if (Half == 2)
	{
		FPlatformMisc::RequestExit(false);
		return;
	}
	const uint64 Window = FWindows::Own();
	pairwindows::keepInFront(false);
	if (Windows->Before.bKept)
	{
		pairwindows::putBack(Window, Windows->Before);
		pairwindows::bringToFront(Window);
		if (Mode != EWindowMode::Windowed)
		{
			FSystemResolution::RequestResolutionChange(Pair->wide, Pair->tall, static_cast<EWindowMode::Type>(Mode));
		}
	}
	else
	{
		pairwindows::putAbove(Window, false);
	}
	LetGo();
}

void FSplitScreen::LetGo()
{
	if (Looking.IsValid())
	{
		Looking.Wait();
		Looking = {};
	}
	Link.Reset();
	Pair = nullptr;
	Windows.Reset(); // the memory with it
	if (Other.IsValid())
	{
		FPlatformProcess::CloseProc(Other);
	}
	Half = 0;
	bShown = false;
}

bool FSplitScreen::IsOtherRunning() const
{
	FProcHandle Process = Other;
	return Process.IsValid() && FPlatformProcess::IsProcRunning(Process);
}

FSplitScreen::ENews FSplitScreen::Update(bool bStacked)
{
	if (Half == 0)
	{
		return ENews::None;
	}
	const uint64 Window = FWindows::Own();
	Pair->halves[Half - 1].window = Window;
	if (Pair->over || !IsOtherRunning())
	{
		UE_LOG(LogTemp, Display, TEXT("Split screen: over"));
		End();
		return ENews::Over;
	}
	ENews News = ENews::None;
	if (Half == 1)
	{
		Pair->stacked = bStacked ? 1 : 0;
		ShareControls();
		if (!bShown && Pair->halves[1].ready)
		{
			int32 X = 0, Y = 0, Wide = 0, Tall = 0;
			if (pairwindows::pictureOf(Window, X, Y, Wide, Tall))
			{
				Pair->x = X;
				Pair->y = Y;
				Pair->wide = Wide;
				Pair->tall = Tall;
				Mode = GSystemResolution.WindowMode;
				if (Mode != EWindowMode::Windowed)
				{
					FSystemResolution::RequestResolutionChange(Wide, Tall, EWindowMode::Windowed);
				}
				pairwindows::keepInFront(false);
				Pair->shown = 1;
				UE_LOG(LogTemp, Display, TEXT("Split screen: the second half took %.1f s to load"), FPlatformTime::Seconds() - AskedAt);
			}
		}
	}
	if (!bShown && Pair->shown)
	{
		bShown = true;
		News = ENews::Shown;
	}
	Arrange();
	return News;
}

/** Puts this window where it belongs, and lets whoever has the keyboard be in front. */
void FSplitScreen::Arrange()
{
	const uint64 Window = Pair->halves[Half - 1].window, Beside = GetOtherWindow();
	const bool bFront = pairwindows::isInFront(Window);
	if (!bShown)
	{
		if (Half == 2 && bFront)
		{
			pairwindows::bringToFront(Beside);
		}
		return;
	}
	// Notes where a long picture comes from: a change of size, or something else.
	const double Now = FPlatformTime::Seconds(), Took = Now - ArrangedAt;
	const uint32 Whole = Pair->whole;
	if (Whole != WholeWas)
	{
		WholeWas = Whole;
		WholeChangedAt = Now;
		UE_LOG(LogTemp, Display, TEXT("Split screen: half %d, %s"), Half, Whole ? TEXT("one picture for both") : TEXT("two pictures again"));
	}
	if (Took > 0.1 && ArrangedAt > 0.0)
	{
		UE_LOG(LogTemp, Display, TEXT("Split screen: half %d took %.0f ms for a picture, %.2f s after the last change (-1: none yet), laying out the window %.0f ms of it"), Half, 1000.0 * Took, WholeChangedAt > 0.0 ? Now - WholeChangedAt : -1.0, 1000.0 * LayTook);
	}
	ArrangedAt = Now;
	const board::Pair::Place At = Pair->place(Half - 1);
	// Above the taskbar while they play. The second half goes below the first one while that has the whole screen.
	pairwindows::lay(Window, At.x, At.y, At.wide, At.tall, !IsHidden() && (bFront || pairwindows::isInFront(Beside)), &Windows->Before);
	LayTook = FPlatformTime::Seconds() - Now;
	if (bFront && Pair->halves[2 - Half].device == board::Pair::Keys && Pair->halves[Half - 1].device != board::Pair::Keys)
	{
		pairwindows::bringToFront(Beside);
	}
}

/** The first half looks which controllers there are, now and then, and says who gets which. */
void FSplitScreen::ShareControls()
{
	if (Looking.IsValid() && Looking.IsCompleted())
	{
		const TArray<int64>& Pads = Looking.GetResult();
		Seats.see({Pads.GetData(), Pads.GetData() + Pads.Num()});
		bCounted = true;
		Looking = {};
	}
	if (!Looking.IsValid() && Windows->Lookout.due(FPlatformTime::Seconds()))
	{
		Looking = UE::Tasks::Launch(UE_SOURCE_LOCATION, [] { return FDualSensePad::List(); }); // opening them takes a moment
	}
	if (Pair->swap != Swaps)
	{
		Swaps = Pair->swap;
		Seats.swap();
	}
	for (int32 Each = 0; Each < 2; ++Each)
	{
		if (const int64 Now = Seats.of(Each); Pair->halves[Each].device.exchange(Now) != Now)
		{
			UE_LOG(LogTemp, Display, TEXT("Split screen: Player %d has %s"), Each + 1, Now == board::Pair::Keys ? TEXT("the keyboard") : Now == board::Pair::Nothing ? TEXT("no controller") : TEXT("a controller"));
		}
	}
}

void FSplitScreen::SwapControls()
{
	if (Half != 0)
	{
		++Pair->swap;
	}
}

void FSplitScreen::SetWhole(bool bWanted)
{
	if (Half != 1 || !bShown)
	{
		return;
	}
	// From one scene to the next there may be a moment in between, and the windows should not jump about for that.
	const double Now = FPlatformTime::Seconds();
	WholeAt = bWanted ? Now : WholeAt;
	Pair->whole = Now - WholeAt < 0.3 ? 1 : 0;
}

void FSplitScreen::SetReady()
{
	if (Half == 2)
	{
		Pair->halves[1].ready = 1;
	}
}

#else

struct FSplitScreen::FWindows {};
FSplitScreen::FSplitScreen() = default;
FSplitScreen::~FSplitScreen() = default;
bool FSplitScreen::CanStart() { return false; }
void FSplitScreen::Start(int32, int64) {}
void FSplitScreen::End() {}
FSplitScreen::ENews FSplitScreen::Update(bool) { return ENews::None; }
void FSplitScreen::SetReady() {}
void FSplitScreen::SwapControls() {}
void FSplitScreen::SetWhole(bool) {}

#endif
