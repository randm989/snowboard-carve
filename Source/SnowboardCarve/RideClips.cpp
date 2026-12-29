#include "RideClips.h"

#include "AudioDevice.h"
#include "Clips.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Framework/Application/SlateApplication.h"
#include "HAL/FileManager.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformTime.h"
#include "ISubmixBufferListener.h"
#include "Misc/CommandLine.h"
#include "Misc/DateTime.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "RenderGraphBuilder.h"
#include "RenderGraphUtils.h"
#include "RenderingThread.h"
#include "Rendering/SlateRenderer.h"
#include "RHIGPUReadback.h"
#include "Slate/SlateViewportProvider.h"
#include "Sound/SoundSubmix.h"
#include "Widgets/SWindow.h"

#include <atomic>

#if PLATFORM_WINDOWS
#include "Windows/AllowWindowsPlatformTypes.h"
THIRD_PARTY_INCLUDES_START
#include "ClipWindows.h"
THIRD_PARTY_INCLUDES_END
#include "Windows/HideWindowsPlatformTypes.h"
#undef near
#undef far
#else
#include <functional>
#include <string>
namespace clipwindows
{
	/** Stands in where nothing is recorded, so that the rest still compiles there. */
	class Recorder
	{
	public:
		void picture(const clips::Shot&, std::shared_ptr<std::atomic<bool>> Done) { *Done = true; }
		void sound(clips::Time, std::vector<int16_t>, int) {}
		void clear() {}
		void save(std::wstring, std::function<void(double)> Told) { Told(-1.0); }
		void setKeep(clips::Time) {}
		void setMost(int) {}
		int getFps() const { return -1; }
		std::wstring getName() { return {}; }
	};
	inline std::wstring videosFolder() { return {}; }
}
#endif

namespace
{
	TAutoConsoleVariable<int32> CVarClips(TEXT("ride.Clips"), 1, TEXT("Whether the last seconds of the ride are kept, for saving as a video."));
	constexpr double Shown = 3.5; // s that a line stays up
	constexpr double Longest = 1.0 / 60.0;

	/** The graphics card's kinds of pixel that a window has. False for others, such as those of an HDR screen. */
	bool FindPixels(EPixelFormat Format, clips::Pixels& Out)
	{
		switch (Format)
		{
		case PF_B8G8R8A8: Out = clips::Pixels::Bgra8; return true;
		case PF_R8G8B8A8: Out = clips::Pixels::Rgba8; return true;
		case PF_A2B10G10R10: Out = clips::Pixels::Rgb10; return true;
		default: return false;
		}
	}
}

/** What the render thread, the sound's thread and the game share. */
struct FRideClips::FTape : public ISubmixBufferListener
{
	std::atomic<bool> bOn{false};
	std::atomic<double> Skipped{0.0}; // s of menus and the like, which the clip's own clock leaves out
	std::atomic<const SWindow*> Window{nullptr};
	std::atomic<double> Told{-2.0}; // what became of a clip, as in Recorder::save, or -2 with no news
	std::atomic<bool> bStrange{false}; // a window in colours that we can't read

	clips::Time Now() const { return static_cast<clips::Time>((FPlatformTime::Seconds() - Skipped) * static_cast<double>(clips::second)); }

	virtual const FString& GetListenerName() const override
	{
		static const FString Name = TEXT("Ride clips");
		return Name;
	}
	virtual void OnNewSubmixBuffer(const USoundSubmix*, float* Samples, int32 Count, int32 Channels, const int32 Rate, double) override
	{
		if (bOn && Channels > 0 && Count >= Channels)
		{
			Recorder.sound(Now(), clips::stereo(Samples, Count / Channels, Channels), Rate);
		}
	}

	/** On the render thread, with the window's picture finished and about to be shown. */
	void Look(SWindow& Shot, ISlateViewportProvider& From)
	{
		Pass(false);
		FRHITexture* const Picture = From.GetBackBufferResource();
		if (!bOn || &Shot != Window || !Picture)
		{
			return;
		}
		const double Clock = FPlatformTime::Seconds(), Length = 1.0 / FMath::Max(1, Recorder.getFps() > 0 ? Recorder.getFps() : 60);
		if (Clock < Due - 0.003)
		{
			return;
		}
		Due = FMath::Max(Due + Length, Clock);
		clips::Pixels Pixels;
		if (!FindPixels(Picture->GetFormat(), Pixels))
		{
			bStrange = true;
			return;
		}
		FCopy* Free = nullptr;
		for (FCopy& Copy : Copies)
		{
			Free = !Free && Copy.Stage == EStage::Free ? &Copy : Free;
		}
		if (!Free)
		{
			return; // everybody is behind, so this picture is left out
		}
		const FIntPoint Size(static_cast<int32>(Picture->GetSizeX()), static_cast<int32>(Picture->GetSizeY()));
		if (Free->Memory && (Free->Size != Size || Free->Shot.pixels != Pixels))
		{
			Free->Memory.Reset(); // it keeps the size of its first picture, and one that doesn't fit takes the game down
		}
		Free->Size = Size;
		if (!Free->Memory)
		{
			Free->Memory = MakeUnique<FRHIGPUTextureReadback>(TEXT("Ride clip"));
		}
		Free->Shot.width = Size.X;
		Free->Shot.height = Size.Y;
		Free->Shot.pixels = Pixels;
		Free->Shot.time = Now();
		Free->Stage = EStage::Copying;
		Free->Turn = ++Turns;
		FRDGBuilder Graph(FRHICommandListImmediate::Get());
		AddEnqueueCopyPass(Graph, Free->Memory.Get(), RegisterExternalTexture(Graph, Picture, TEXT("RideClip")));
		Graph.Execute();
	}

	/** Hands over the copies that have arrived, oldest first, and takes back those that have been read. */
	void Pass(bool bEnd)
	{
		for (FCopy& Copy : Copies)
		{
			if (Copy.Stage == EStage::Reading && *Copy.Done)
			{
				Copy.Memory->Unlock();
				Copy.Stage = EStage::Free;
			}
		}
		while (!bEnd)
		{
			FCopy* Oldest = nullptr;
			for (FCopy& Copy : Copies)
			{
				Oldest = Copy.Stage == EStage::Copying && (!Oldest || Copy.Turn < Oldest->Turn) ? &Copy : Oldest;
			}
			if (!Oldest || !Oldest->Memory->IsReady())
			{
				return;
			}
			int32 Wide = 0; // pixels from one row to the next
			Oldest->Shot.data = static_cast<const uint8_t*>(Oldest->Memory->Lock(Wide));
			if (!Oldest->Shot.data)
			{
				Oldest->Stage = EStage::Free;
				continue;
			}
			Oldest->Shot.pitch = Wide * 4;
			Oldest->Done = std::make_shared<std::atomic<bool>>(false);
			Oldest->Stage = EStage::Reading;
			Recorder.picture(Oldest->Shot, Oldest->Done);
		}
	}

	/** On the render thread, at the end. */
	void PutAway()
	{
		for (FCopy& Copy : Copies)
		{
			while (Copy.Stage == EStage::Reading && !*Copy.Done)
			{
				FPlatformProcess::Sleep(0.001f);
			}
		}
		Pass(true);
		for (FCopy& Copy : Copies)
		{
			Copy.Memory.Reset();
			Copy.Stage = EStage::Free;
		}
	}

private:
	enum class EStage : uint8
	{
		Free,
		Copying, // the graphics card is at it
		Reading	 // the recorder is
	};
	struct FCopy
	{
		TUniquePtr<FRHIGPUTextureReadback> Memory;
		FIntPoint Size = FIntPoint::ZeroValue;
		clips::Shot Shot;
		std::shared_ptr<std::atomic<bool>> Done;
		uint64 Turn = 0;
		EStage Stage = EStage::Free;
	};
	// Only the render thread touches these.
	FCopy Copies[6];
	uint64 Turns = 0;
	double Due = 0.0;

public:
	clipwindows::Recorder Recorder; // last, so that it goes first: it may still be telling how a clip went
};

FRideClips::FRideClips()
{
#if PLATFORM_WINDOWS
	if (!FSlateApplication::IsInitialized() || !FSlateApplication::Get().GetRenderer() || !GEngine || !GEngine->GameViewport || GUsingNullRHI)
	{
		return;
	}
	Tape = MakeShared<FTape, ESPMode::ThreadSafe>();
	Shutter = FSlateApplication::Get().GetRenderer()->OnBackBufferReadyToPresent().AddSP(Tape.ToSharedRef(), &FTape::Look);
	FParse::Value(FCommandLine::Get(), TEXT("saveclip="), SaveIn); // presses the button by itself after so many seconds, for trying it
#endif
}

FRideClips::~FRideClips()
{
	if (!Tape)
	{
		return;
	}
	Tape->bOn = false;
	if (FSlateApplication::IsInitialized() && FSlateApplication::Get().GetRenderer())
	{
		FSlateApplication::Get().GetRenderer()->OnBackBufferReadyToPresent().Remove(Shutter);
	}
	if (FAudioDevice* Device = HeardOn && GEngine && GEngine->GetAudioDeviceManager() ? GEngine->GetAudioDeviceManager()->GetAudioDeviceRaw(HeardOn) : nullptr)
	{
		Device->UnregisterSubmixBufferListener(Tape.ToSharedRef(), Device->GetMainSubmixObject());
	}
	ENQUEUE_RENDER_COMMAND(PutClipsAway)([Tape = Tape](FRHICommandListImmediate&) { Tape->PutAway(); });
	FlushRenderingCommands();
}

bool FRideClips::IsPossible() const
{
	return Tape && Tape->Recorder.getFps() >= 0 && !Tape->bStrange;
}

void FRideClips::Say(const FString& Words)
{
	Line = Words;
	LineLeft = Shown;
}

void FRideClips::Follow(bool bRiding, int32 InSeconds, int32 InHill, bool bShared, FAudioDevice* Device, double DeltaSeconds)
{
	LineLeft = FMath::Max(0.0, LineLeft - DeltaSeconds);
	if (!Tape)
	{
		return;
	}
	if (const double Told = Tape->Told.exchange(-2.0); Told > -2.0)
	{
		const int32 Long = FMath::Min(FMath::RoundToInt32(Told), Seconds);
		Say(Told > 0.0 ? FString::Printf(TEXT("Saved the last %d seconds"), Long) : Told < 0.0 ? FString(TEXT("Couldn't save the clip")) : FString(TEXT("Nothing to save yet")));
		UE_LOG(LogTemp, Display, TEXT("Clip: %s (%s, %d pictures a second)"), *Line, WCHAR_TO_TCHAR(Tape->Recorder.getName().c_str()), Tape->Recorder.getFps());
	}
	Tape->Recorder.setMost(bShared ? 30 : 60); // two at 60 cost a split screen about a tenth of its speed
	const int32 Wanted = CVarClips.GetValueOnGameThread() > 0 ? InSeconds : 0;
	if (InHill != Hill || Wanted != Seconds)
	{
		if (InHill != Hill || Wanted == 0)
		{
			Tape->Recorder.clear();
		}
		Hill = InHill;
		Seconds = Wanted;
		Tape->Recorder.setKeep(Seconds * clips::second);
	}
	if (Device && Device->DeviceID != HeardOn)
	{
		Device->RegisterSubmixBufferListener(Tape.ToSharedRef(), Device->GetMainSubmixObject());
		HeardOn = Device->DeviceID;
	}
	const TSharedPtr<SWindow> Window = GEngine && GEngine->GameViewport ? GEngine->GameViewport->GetWindow() : nullptr;
	Tape->Window = Window.Get();
	const bool bOn = bRiding && Seconds > 0 && IsPossible();
	const double Now = FPlatformTime::Seconds();

	if (bOn && !Tape->bOn)
	{
		Tape->Skipped = Tape->Skipped + (Since > 0.0 ? Now - Since - Longest : 0.0); // goes on one picture after the last
	}
	else if (!bOn && Tape->bOn)
	{
		Since = Now;
	}
	Tape->bOn = bOn;
	if (SaveIn > 0.0 && bOn && (SaveIn -= DeltaSeconds) <= 0.0)
	{
		Save(TEXT("Test"));
	}
}

void FRideClips::Save(const FString& Level)
{
	if (!Tape)
	{
		return;
	}
	if (Seconds <= 0)
	{
		Say(TEXT("Clips are off. Turn them on in Settings."));
		return;
	}
	const FString Videos = Tape->Recorder.getFps() >= 0 ? FString(WCHAR_TO_TCHAR(clipwindows::videosFolder().c_str())) : FString();
	const FString Folder = (Videos.IsEmpty() ? FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()) : Videos) / TEXT("Heelside/Clips");
	IFileManager::Get().MakeDirectory(*Folder, true);
	FString File = Folder / FString::Printf(TEXT("%s %s.mp4"), *FDateTime::Now().ToString(TEXT("%Y-%m-%d %H.%M.%S")), *FPaths::MakeValidFileName(Level));
	FPaths::MakePlatformFilename(File);
	UE_LOG(LogTemp, Display, TEXT("Clip: saving %s"), *FPaths::GetCleanFilename(File));
	// The recorder is part of the tape and finishes before it goes, so this may hold on to it.
	Tape->Recorder.save(std::wstring(TCHAR_TO_WCHAR(*File)), [To = &Tape->Told](double Long) { *To = Long; });
}
