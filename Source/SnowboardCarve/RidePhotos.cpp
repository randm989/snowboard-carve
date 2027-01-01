#include "RidePhotos.h"

#include "Async/Async.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/Texture2D.h"
#include "Engine/TextureRenderTarget2D.h"
#include "GameUi.h"
#include "GenericPlatform/GenericWindow.h"
#include "HAL/FileManager.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformTime.h"
#include "ImageUtils.h"
#include "Misc/DateTime.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "TextureResource.h"
#include "Ui.h"
#include "Widgets/SWindow.h"

#if PLATFORM_WINDOWS
#include "Windows/AllowWindowsPlatformTypes.h"
THIRD_PARTY_INCLUDES_START
#include <shlobj.h>
#include <shobjidl.h>
THIRD_PARTY_INCLUDES_END
#include "Windows/HideWindowsPlatformTypes.h"
#undef near
#undef far
#endif

namespace
{
	TAutoConsoleVariable<int32> CVarPhotoSize(TEXT("ride.PhotoSize"), 1440, TEXT("How many pixels high the photographers' pictures are. Larger ones hold up the ride for longer as they are taken."));

#if PLATFORM_WINDOWS
	/** The window in which Windows lets somebody pick a folder. Returns when it is closed, and with nothing if that was without picking one. */
	FString PickFolder(void* Owner, const FString& Start)
	{
		FString Picked;
		if (FAILED(CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE)))
		{
			return Picked;
		}
		IFileOpenDialog* Dialog = nullptr;
		if (SUCCEEDED(CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&Dialog))))
		{
			FILEOPENDIALOGOPTIONS Options = 0;
			Dialog->GetOptions(&Options);
			Dialog->SetOptions(Options | FOS_PICKFOLDERS | FOS_FORCEFILESYSTEM | FOS_PATHMUSTEXIST | FOS_NOCHANGEDIR);
			Dialog->SetTitle(TEXT("Where do you want to keep your photos?"));
			IShellItem* Item = nullptr;
			if (!Start.IsEmpty() && SUCCEEDED(SHCreateItemFromParsingName(*Start.Replace(TEXT("/"), TEXT("\\")), nullptr, IID_PPV_ARGS(&Item))))
			{
				Dialog->SetFolder(Item);
				Item->Release();
				Item = nullptr;
			}
			if (SUCCEEDED(Dialog->Show(static_cast<HWND>(Owner))) && SUCCEEDED(Dialog->GetResult(&Item)))
			{
				PWSTR Path = nullptr;
				if (SUCCEEDED(Item->GetDisplayName(SIGDN_FILESYSPATH, &Path)))
				{
					Picked = Path;
				}
				CoTaskMemFree(Path);
				Item->Release();
			}
			Dialog->Release();
		}
		CoUninitialize();
		return Picked;
	}
#endif
}

URidePhotos::URidePhotos()
{
	bCaptureEveryFrame = false;
	bCaptureOnMovement = false;
	bAlwaysPersistRenderingState = true; // without it the engine leaves every post process material out, and so the ink
	CaptureSource = ESceneCaptureSource::SCS_FinalColorLDR;
	SetAbsolute(true, true, true);
}

void URidePhotos::Clear()
{
	for (int32 Index = 0; Index < Prints.Num(); ++Index)
	{
		ui::paintings().erase(board::Photo::painting(static_cast<size_t>(Index)));
	}
	Prints.Reset();
	Pixels.Reset();
	Waiting = INDEX_NONE;
	if (*State != EState::Asking)
	{
		*State = EState::None;
	}
}

void URidePhotos::Take(const board::Photo& Photo, int32 Number, const FPostProcessSettings& Look)
{
	const double Began = FPlatformTime::Seconds();
	const int32 Height = FMath::Clamp(CVarPhotoSize.GetValueOnGameThread(), 256, 4096), Width = FMath::RoundToInt32(Height * Photo.shape);
	while (Negatives.Num() <= Number)
	{
		Negatives.Add(nullptr);
	}
	TObjectPtr<UTextureRenderTarget2D>& Negative = Negatives[Number];
	if (!Negative || Negative->SizeX != Width || Negative->SizeY != Height)
	{
		Negative = NewObject<UTextureRenderTarget2D>(this);
		Negative->ClearColor = FLinearColor::Black;
		Negative->TargetGamma = 2.2f; // as a screen
		Negative->InitCustomFormat(static_cast<uint32>(Width), static_cast<uint32>(Height), PF_B8G8R8A8, true); // the ink writes what a screen shows, so nothing may turn it into light
		Negative->UpdateResourceImmediate(true);
	}
	const FVector Eye = FVector(Photo.eye.x, Photo.eye.y, Photo.eye.z) * 100.0, Aim = FVector(Photo.target.x, Photo.target.y, Photo.target.z) * 100.0;
	SetWorldLocationAndRotation(Eye, (Aim - Eye).Rotation());
	FOVAngle = static_cast<float>(FMath::RadiansToDegrees(2.0 * FMath::Atan(FMath::Tan(FMath::DegreesToRadians(Photo.fov) / 2.0) * Photo.shape))); // from side to side
	PostProcessSettings = Look;
	PostProcessBlendWeight = 1.0f;
	TextureTarget = Negative;
	bCameraCutThisFrame = true; // nothing of the last one may shine through
	CaptureScene();
	while (Prints.Num() <= Number)
	{
		Prints.Add(nullptr);
		Pixels.AddDefaulted();
	}
	Prints[Number] = nullptr;
	UE_LOG(LogTemp, Display, TEXT("Photo %d taken, %dx%d, %.1f ms of the game's own time."), Number + 1, Width, Height, 1000.0 * (FPlatformTime::Seconds() - Began));
}

void URidePhotos::Develop()
{
	const int32 Number = Prints.IndexOfByPredicate([](const TObjectPtr<UTexture2D>& Print) { return Print == nullptr; });
	if (Number == INDEX_NONE || !Negatives.IsValidIndex(Number) || !Negatives[Number])
	{
		return;
	}
	const int32 Width = Negatives[Number]->SizeX, Height = Negatives[Number]->SizeY;
	TArray<FColor>& Colors = Pixels[Number];
	FTextureRenderTargetResource* From = Negatives[Number]->GameThread_GetRenderTargetResource();
	UTexture2D* Print = UTexture2D::CreateTransient(Width, Height, PF_B8G8R8A8);
	if (!Print)
	{
		return;
	}
	if (!From || !From->ReadPixels(Colors, FReadSurfaceDataFlags(RCM_UNorm)) || Colors.Num() != Width * Height)
	{
		UE_LOG(LogTemp, Warning, TEXT("Could not read photo %d back."), Number + 1);
		Colors.Init(FColor(216, 204, 184), Width * Height); // blank paper
	}
	for (FColor& Pixel : Colors)
	{
		Pixel.A = 255;
	}
	Print->SRGB = true;
	Print->Filter = TF_Bilinear;
	Print->AddressX = Print->AddressY = TA_Clamp;
	FTexture2DMipMap& Mip = Print->GetPlatformData()->Mips[0];
	FMemory::Memcpy(Mip.BulkData.Lock(LOCK_READ_WRITE), Colors.GetData(), static_cast<SIZE_T>(Colors.Num()) * sizeof(FColor));
	Mip.BulkData.Unlock();
	Print->UpdateResource();
	Prints[Number] = Print;
	ui::paintings()[board::Photo::painting(static_cast<size_t>(Number))] = static_cast<double>(Width) / Height;
}

const FTexture* URidePhotos::Find(const FString& Name) const
{
	for (int32 Index = 0; Index < Prints.Num(); ++Index)
	{
		if (Prints[Index] && Name == UTF8_TO_TCHAR(board::Photo::painting(static_cast<size_t>(Index)).c_str()))
		{
			return Prints[Index]->GetResource();
		}
	}
	return nullptr;
}

bool URidePhotos::CanPick()
{
	return PLATFORM_WINDOWS != 0;
}

void URidePhotos::Pick(const FString& Folder)
{
#if PLATFORM_WINDOWS
	if (*State == EState::Asking)
	{
		return;
	}
	void* Owner = nullptr;
	if (GEngine && GEngine->GameViewport)
	{
		if (const TSharedPtr<SWindow> Window = GEngine->GameViewport->GetWindow(); Window && Window->GetNativeWindow())
		{
			Owner = Window->GetNativeWindow()->GetOSWindowHandle();
		}
	}
	*State = EState::Asking;
	Answer = Async(EAsyncExecution::Thread, [Owner, Folder] { return PickFolder(Owner, Folder); }); // the game goes on drawing behind it
#endif
}

bool URidePhotos::TakeAnswer(FString& Folder)
{
	if (!Answer.IsValid() || !Answer.IsReady())
	{
		return false;
	}
	Folder = Answer.Get();
	Answer.Reset();
	const int32 Number = Waiting;
	Waiting = INDEX_NONE;
	*State = Folder.IsEmpty() && Number != INDEX_NONE ? EState::Refused : EState::None;
	if (!Folder.IsEmpty() && Number != INDEX_NONE)
	{
		Save(Number, WaitingLevel, Folder);
	}
	return !Folder.IsEmpty();
}

void URidePhotos::Save(int32 Number, const FString& Level, const FString& Folder)
{
	if (!Prints.IsValidIndex(Number) || !Prints[Number] || *State == EState::Asking)
	{
		return;
	}
	if (Folder.IsEmpty() || !IFileManager::Get().DirectoryExists(*Folder))
	{
		Waiting = Number;
		WaitingLevel = Level;
		Pick(FString());
		return;
	}
	Place = UTF8_TO_TCHAR(ui::GameUi::folderName(TCHAR_TO_UTF8(*Folder)).c_str());
	const FString File = Folder / FPaths::MakeValidFileName(FString::Printf(TEXT("%s %s (%d).png"), *Level, *FDateTime::Now().ToString(TEXT("%Y-%m-%d %H.%M.%S")), Number + 1));
	*State = EState::Writing;
	AsyncTask(ENamedThreads::AnyBackgroundThreadNormalTask, [File, Width = Prints[Number]->GetSizeX(), Height = Prints[Number]->GetSizeY(), Copy = Pixels[Number], Told = State]
	{
		TArray64<uint8> Png;
		FImageUtils::PNGCompressImageArray(Width, Height, TArrayView64<const FColor>(Copy.GetData(), Copy.Num()), Png);
		const bool bWritten = !Png.IsEmpty() && FFileHelper::SaveArrayToFile(Png, *File); // makes the folder too
		UE_LOG(LogTemp, Display, TEXT("Photo %s %s"), bWritten ? TEXT("saved as") : TEXT("could not be saved as"), *File);
		*Told = bWritten ? EState::Written : EState::Failed;
	});
}

std::string URidePhotos::GetLine() const
{
	switch (State->load())
	{
	case EState::Writing: return "Saving...";
	case EState::Asking: return "Pick a folder in the window that just opened";
	case EState::Refused: return "Not saved. It needs a folder first";
	case EState::Written: return "Saved in " + std::string(TCHAR_TO_UTF8(*Place));
	case EState::Failed: return "Couldn't save it. Is the disk full?";
	default: return {};
	}
}
