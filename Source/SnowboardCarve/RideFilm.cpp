#include "RideFilm.h"

#include "Async/Async.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "HAL/FileManager.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformProcess.h"
#include "HAL/PlatformTime.h"
#include "ImageUtils.h"
#include "Misc/App.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "UnrealClient.h"
#if WITH_EDITOR
#include "AssetCompilingManager.h"
#include "ShaderCompiler.h"
#endif

namespace
{
	constexpr int32 RidesKept = 200;  // one evening of short tries is already more than 40
	constexpr double WorthKeeping = 8.0; // s
	constexpr double RunUpStep = 1.0 / 30.0;
	constexpr double LeastClock = 1e-5; // s, because the engine's own clock must go forward

	FString ScriptFile()
	{
		FString File;
		FParse::Value(FCommandLine::Get(), TEXT("film="), File);
		return File;
	}

	FString RidesFolder() { return FPaths::ProjectSavedDir() / TEXT("Rides"); }

	/** Newest first, because the names begin with the time. */
	TArray<FString> KeptRides()
	{
		TArray<FString> Files;
		IFileManager::Get().FindFiles(Files, *(RidesFolder() / TEXT("*.ride")), true, false);
		Files.Sort([](const FString& A, const FString& B) { return A > B; });
		return Files;
	}

	bool StillCompiling()
	{
#if WITH_EDITOR
		return (GShaderCompilingManager && GShaderCompilingManager->IsCompiling()) || FAssetCompilingManager::Get().GetNumRemainingAssets() > 0;
#else
		return false;
#endif
	}

	void SetWorldDrawn(bool bDrawn)
	{
		if (GEngine && GEngine->GameViewport)
		{
			GEngine->GameViewport->bDisableWorldRendering = !bDrawn;
		}
	}
}

bool FRideFilm::IsOn()
{
	static const bool bOn = !ScriptFile().IsEmpty();
	return bOn;
}

bool FRideFilm::IsPlay()
{
	static const bool bPlay = []
	{
		FString Text;
		board::FilmScript Asked;
		return IsOn() && FFileHelper::LoadFileToString(Text, *ScriptFile()) && Asked.read(TCHAR_TO_UTF8(*Text)).empty() && Asked.play.on;
	}();
	return bPlay;
}

void FRideFilm::Keep(TUniquePtr<board::RideLog> Ride, bool bWait)
{
	if (!Ride || Ride->seconds() < WorthKeeping || IsOn())
	{
		return;
	}
	const board::Level& Level = board::levelOf(static_cast<board::CourseId>(static_cast<int32>(Ride->start.course)));
	const FString File = RidesFolder() / FString::Printf(TEXT("%s_%s_%ds.ride"), *FDateTime::Now().ToString(TEXT("%Y%m%d-%H%M%S")), UTF8_TO_TCHAR(Level.key), FMath::RoundToInt32(Ride->seconds()));
	auto Write = [File, Whole = MoveTemp(Ride)]()
	{
		const std::vector<uint8_t> Bytes = Whole->save();
		if (!FFileHelper::SaveArrayToFile(TArrayView<const uint8>(Bytes.data(), static_cast<int32>(Bytes.size())), *File))
		{
			UE_LOG(LogTemp, Warning, TEXT("Could not write %s."), *File);
		}
		const TArray<FString> Files = KeptRides();
		for (int32 Index = RidesKept; Index < Files.Num(); ++Index)
		{
			IFileManager::Get().Delete(*(RidesFolder() / Files[Index]));
		}
	};
	if (bWait)
	{
		Write();
	}
	else
	{
		AsyncTask(ENamedThreads::AnyBackgroundThreadNormalTask, MoveTemp(Write));
	}
}

void FRideFilm::Fail(const FString& Why) const
{
	UE_LOG(LogTemp, Error, TEXT("Film: %s"), *Why); // Film/film.py looks for this
}

bool FRideFilm::Open()
{
	FString Text;
	const FString File = ScriptFile();
	if (!FFileHelper::LoadFileToString(Text, *File))
	{
		Fail(TEXT("can't read ") + File);
		return false;
	}
	const std::string Wrong = Script.read(TCHAR_TO_UTF8(*Text));
	if (!Wrong.empty())
	{
		Fail(UTF8_TO_TCHAR(Wrong.c_str()));
		return false;
	}
	if (Script.play.on)
	{
		return true;
	}
	if (!Read(UTF8_TO_TCHAR(Script.rideFile.c_str()), Log))
	{
		return false;
	}
	for (const board::FilmScript::Friend& Each : Script.friends)
	{
		board::RideLog Theirs;
		if (!Read(UTF8_TO_TCHAR(Each.rideFile.c_str()), Theirs))
		{
			return false;
		}
		Others.push_back(MoveTemp(Theirs));
	}
	return true;
}

/** Beside the script, or one that the game kept. */
bool FRideFilm::Read(FString Ride, board::RideLog& To) const
{
	if (Ride == TEXT("latest"))
	{
		const TArray<FString> Files = KeptRides();
		if (Files.IsEmpty())
		{
			Fail(TEXT("no ride has been kept yet"));
			return false;
		}
		Ride = RidesFolder() / Files[0];
	}
	else if (FPaths::IsRelative(Ride))
	{
		const FString Beside = FPaths::GetPath(ScriptFile()) / Ride;
		Ride = FPaths::FileExists(Beside) ? Beside : RidesFolder() / Ride;
	}
	TArray<uint8> Bytes;
	if (!FFileHelper::LoadFileToArray(Bytes, *Ride) || !To.load(Bytes.GetData(), static_cast<size_t>(Bytes.Num())))
	{
		Fail(TEXT("can't read the ride ") + Ride);
		return false;
	}
	return true;
}

void FRideFilm::NotePlay(double Ride, int32 Serial, const FString& Clip)
{
	if (Phase == EPhase::Roll)
	{
		Heard += FString::Printf(TEXT("%d,%d,%.5f,%d,%s\n"), Picture, Part, Ride, Serial, *Clip);
	}
}

void FRideFilm::SavePlayed(const board::RideLog& Ride)
{
	const std::vector<uint8_t> Bytes = Ride.save();
	const FString File = Folder / FString::Printf(TEXT("part%d.ride"), Part++);
	if (!FFileHelper::SaveArrayToFile(TArrayView<const uint8>(Bytes.data(), static_cast<int32>(Bytes.size())), *File))
	{
		UE_LOG(LogTemp, Warning, TEXT("Film: could not write %s"), *File);
	}
}

bool FRideFilm::Plan(const board::Course* Course)
{
	const std::string Wrong = Course ? Script.plan(Log, *Course) : Script.planPlay();
	if (!Wrong.empty())
	{
		Fail(UTF8_TO_TCHAR(Wrong.c_str()));
		return false;
	}
	Folder = FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / TEXT("Films") / UTF8_TO_TCHAR(Script.title.c_str()));
	IFileManager::Get().DeleteDirectory(*Folder, false, true); // the pictures of the last try
	IFileManager::Get().MakeDirectory(*Folder, true);

	FString Times = TEXT("picture,ride\n"); // for whoever adds the sound
	for (size_t Index = 0; Index < Script.frames.size(); ++Index)
	{
		Times += FString::Printf(TEXT("%d,%.5f\n"), static_cast<int32>(Index), Script.frames[Index].ride);
	}
	FFileHelper::SaveStringToFile(Times, *(Folder / TEXT("times.csv")));

	if (IConsoleVariable* Sharp = IConsoleManager::Get().FindConsoleVariable(TEXT("r.ScreenPercentage")))
	{
		Sharp->Set(static_cast<float>(Script.sharp), ECVF_SetByConsole);
	}
	Shutter = UGameViewportClient::OnScreenshotCaptured().AddRaw(this, &FRideFilm::Take);
	GAreScreenMessagesEnabled = false;
	SetWorldDrawn(false);
	FApp::SetUseFixedTimeStep(true);
	SetClock(RunUpStep);
	return true;
}

FRideFilm::~FRideFilm()
{
	if (Shutter.IsValid())
	{
		UGameViewportClient::OnScreenshotCaptured().Remove(Shutter);
	}
}

void FRideFilm::SetClock(double Seconds) const
{
	FApp::SetFixedDeltaTime(FMath::Max(Seconds, LeastClock)); // what moves by itself, like the flakes, slows down too
}

bool FRideFilm::Next()
{
	Step = 0.0;
	if (Phase == EPhase::RunUp)
	{
		const double To = FMath::Min(Script.begins, Time + (Script.play.on ? 1.0 / Script.fps : RunUpStep));
		Step = To - Time;
		Time = To;
		if (Time >= Script.begins)
		{
			Phase = EPhase::Settle;
			WaitingSince = FPlatformTime::Seconds();
			SetWorldDrawn(true);
			SetClock(0.0);
		}
		return true;
	}
	if (Phase == EPhase::Settle)
	{
		// Pictures in a row with nothing left to prepare. The sky needs a few seconds to give its light.
		const double Waited = FPlatformTime::Seconds() - WaitingSince;
		Settled = StillCompiling() ? 0 : Settled + 1;
		if ((Settled < 60 || Waited < 4.0) && Waited < 900.0)
		{
			return true;
		}
		UE_LOG(LogTemp, Display, TEXT("Film: rolling after %.0f s, %d pictures"), Waited, static_cast<int32>(Script.frames.size()));
		Phase = EPhase::Roll;
	}
	const int32 Count = static_cast<int32>(Script.frames.size());
	if (Phase == EPhase::Roll)
	{
		while (Writing->load() > 16) // or the memory fills with them
		{
			FPlatformProcess::Sleep(0.002f);
		}
		if (++Picture < Count)
		{
			const double To = Script.frames[static_cast<size_t>(Picture)].ride;
			Step = FMath::Max(0.0, To - Time);
			Time = To;
			SetClock(Picture + 1 < Count ? Script.frames[static_cast<size_t>(Picture) + 1].ride - To : 0.0); // the engine asks for the next one
			const bool bKept = Picture % Script.every == 0;
			SetWorldDrawn(bKept);
			if (bKept)
			{
				++Expected;
				FScreenshotRequest::RequestScreenshot(Folder / TEXT("picture.png"), false, false); // Take gets it instead of that file
			}
			if (Picture % 100 == 0)
			{
				UE_LOG(LogTemp, Display, TEXT("Film: picture %d of %d"), Picture, Count);
			}
			return true;
		}
		Picture = Count - 1;
		Phase = EPhase::Write;
	}
	if (Writing->load() > 0)
	{
		return true;
	}
	if (Taken != Expected || Failed->load() > 0)
	{
		Fail(FString::Printf(TEXT("only %d of %d pictures were written"), Taken - Failed->load(), Expected));
	}
	else
	{
		if (Script.play.on)
		{
			FFileHelper::SaveStringToFile(Heard, *(Folder / TEXT("times.csv")));
		}
		UE_LOG(LogTemp, Display, TEXT("Film: done, %d pictures in %s"), Taken, *Folder);
	}
	return false;
}

/** The picture just drawn, on the game thread and before the next one begins. */
void FRideFilm::Take(int32 Width, int32 Height, const TArray<FColor>& Pixels)
{
	if (Phase != EPhase::Roll)
	{
		return;
	}
	if (Taken == 0 && (Width != Script.width || Height != Script.height))
	{
		UE_LOG(LogTemp, Warning, TEXT("Film: the pictures are %dx%d, and the script asks for %dx%d"), Width, Height, Script.width, Script.height);
	}
	const FString File = Folder / FString::Printf(TEXT("%06d.png"), Taken++);
	++(*Writing);
	AsyncTask(ENamedThreads::AnyBackgroundThreadNormalTask, [File, Width, Height, Copy = Pixels, Busy = Writing, Lost = Failed]() mutable
	{
		for (FColor& Pixel : Copy)
		{
			Pixel.A = 255;
		}
		TArray64<uint8> Png;
		FImageUtils::PNGCompressImageArray(Width, Height, TArrayView64<const FColor>(Copy.GetData(), Copy.Num()), Png);
		if (Png.IsEmpty() || !FFileHelper::SaveArrayToFile(Png, *File))
		{
			++(*Lost);
		}
		--(*Busy);
	});
}
