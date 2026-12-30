#include "LiveEdit.h"

#include "HAL/FileManager.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "UnrealClient.h"

FString FLiveEdit::Folder() { return FPaths::ConvertRelativePathToFull(FPaths::ProjectDir() / TEXT("Saved/Live")); }

bool FLiveEdit::IsOn()
{
#if UE_BUILD_SHIPPING
	return false;
#else
	return FParse::Param(FCommandLine::Get(), TEXT("live"));
#endif
}

FLiveEdit::FLiveEdit()
{
	IFileManager::Get().MakeDirectory(*Folder(), true);
	IFileManager::Get().Delete(*(Folder() / TEXT("talk")), false, false, true);
}

FLiveEdit::~FLiveEdit() { Hold(false); }

void FLiveEdit::Tell(const std::string& Words)
{
	FFileHelper::SaveStringToFile(FString(UTF8_TO_TCHAR(Words.c_str())), *(Folder() / TEXT("here.md")), FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
	Looking = 3; // a new hill needs a picture or two to be drawn in full
}

void FLiveEdit::Hold(bool bNow)
{
	if (bNow == bHeld)
	{
		return;
	}
	bHeld = bNow;
	const FString File = Folder() / TEXT("talk");
	if (bNow)
	{
		FFileHelper::SaveStringToFile(FString(TEXT("1")), *File);
	}
	else
	{
		IFileManager::Get().Delete(*File, false, false, true);
	}
}

void FLiveEdit::Result(const std::string& Words)
{
	FFileHelper::SaveStringToFile(FString(UTF8_TO_TCHAR(Words.c_str())), *(Folder() / TEXT("result.txt")), FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
}

void FLiveEdit::Update(double DeltaSeconds)
{
	if (Looking > 0 && --Looking == 1)
	{
		FScreenshotRequest::RequestScreenshot(Folder() / TEXT("here.png"), false, false); // of the picture that is drawn next
	}
	Since += DeltaSeconds;
	if (Since < 0.1)
	{
		return;
	}
	Since = 0.0;
	const FString File = Folder() / TEXT("say.txt");
	const FFileStatData Now = IFileManager::Get().GetStatData(*File);
	bHeard = Now.bIsValid && (FDateTime::UtcNow() - Now.ModificationTime).GetTotalSeconds() < 8.0;
	FString Text;
	if (bHeard && FFileHelper::LoadFileToString(Text, *File, FFileHelper::EHashOptions::None, FILEREAD_AllowWrite | FILEREAD_Silent))
	{
		Line.clear();
		for (const TCHAR Letter : Text.Left(260).TrimStartAndEnd())
		{
			Line += Letter == TEXT('[') || Letter == TEXT(']') ? ' ' : Letter >= 32 && Letter < 127 ? static_cast<char>(Letter) : Letter < 32 ? ' ' : '-';
		}
	}
}
