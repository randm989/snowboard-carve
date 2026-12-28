#include "LevelFolder.h"

#include "Async/Async.h"
#include "HAL/FileManager.h"
#include "LevelFile.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

FLevelFolder::~FLevelFolder()
{
	bStop = true;
	if (Trying.IsValid())
	{
		Trying.Wait();
	}
}

FString FLevelFolder::Folder() { return FPaths::Combine(FPaths::ProjectDir(), TEXT("Levels")); }

FString FLevelFolder::ReportOf(const FString& Name) { return Folder() / Name + TEXT(".report.md"); }

FString FLevelFolder::ReportFor(int32 Number) const
{
	const board::OwnLevel* Level = board::ownLevel(static_cast<board::CourseId>(Number - 1));
	const FFile* Found = Files.FindByPredicate([&](const FFile& One) { return Level && board::LevelFile::keyOf(TCHAR_TO_UTF8(*One.Name)) == Level->key; });
	return Found ? TEXT("Levels/") + Found->Name + TEXT(".report.md") : FString(TEXT("the Levels folder"));
}

TArray<int32> FLevelFolder::Read()
{
	TArray<int32> Changed;
	TArray<FString> Found;
	IFileManager::Get().FindFiles(Found, *(Folder() / TEXT("*.json")), true, false);
	Found.Sort();
	for (int32 Index = Files.Num() - 1; Index >= 0; --Index)
	{
		if (!Found.Contains(Files[Index].Name + TEXT(".json")))
		{
			board::LevelFile::takeAway(TCHAR_TO_UTF8(*Files[Index].Name));
			Files.RemoveAt(Index);
		}
	}
	for (const FString& File : Found)
	{
		const FString Path = Folder() / File, Name = FPaths::GetBaseFilename(File);
		const FFileStatData Now = IFileManager::Get().GetStatData(*Path);
		FFile* Known = Files.FindByPredicate([&](const FFile& One) { return One.Name == Name; });
		if (Known && Known->Saved == Now.ModificationTime && Known->Size == Now.FileSize)
		{
			continue;
		}
		FString Text;
		if (Now.FileSize > static_cast<int64>(board::LevelFile::biggest))
		{
			Text = FString::ChrN(static_cast<int32>(board::LevelFile::biggest) + 1, TEXT(' ')); // the reader says what is wrong with that
		}
		else if (!FFileHelper::LoadFileToString(Text, *Path, FFileHelper::EHashOptions::None, FILEREAD_AllowWrite | FILEREAD_Silent))
		{
			continue; // an editor is still at it. The next look finds it
		}
		if (!Known)
		{
			Known = &Files.AddDefaulted_GetRef();
			Known->Name = Name;
		}
		Known->Saved = Now.ModificationTime;
		Known->Size = Now.FileSize;
		const board::CourseId Id = board::LevelFile::give(TCHAR_TO_UTF8(*Name), TCHAR_TO_UTF8(*Text));
		Changed.Add(static_cast<int32>(Id) + 1);
		board::OwnLevel& Level = *board::ownLevels()[static_cast<int32>(Id) - board::firstOwn];
		Known->bToTry = true;
		for (const std::string& Wrong : Level.wrong)
		{
			UE_LOG(LogTemp, Warning, TEXT("Levels/%s: %s"), *File, UTF8_TO_TCHAR(Wrong.c_str()));
		}
		// A report from an earlier start still holds. Its verdict is the third line.
		TArray<FString> Report;
		if (Level.good() && IFileManager::Get().GetTimeStamp(*ReportOf(Name)) > Now.ModificationTime && FFileHelper::LoadFileToStringArray(Report, *ReportOf(Name))
			&& Report.Num() > 2 && Report[2].EndsWith(TEXT(".")) && !Report[2].StartsWith(TEXT("The game")))
		{
			Level.verdict = TCHAR_TO_UTF8(*Report[2].LeftChop(1));
			Known->bToTry = false;
		}
	}
	return Changed;
}

TArray<int32> FLevelFolder::Watch(double DeltaSeconds)
{
	TArray<int32> Changed;
	Since += DeltaSeconds;
	if (Since >= 1.0)
	{
		Since = 0.0;
		Changed = Read();
	}
	if (Trying.IsValid() && Trying.IsReady())
	{
		const board::LevelCheck Check = Trying.Get();
		Trying = TFuture<board::LevelCheck>();
		Tried->verdict = Check.verdict;
		const auto& All = board::ownLevels();
		if (std::find(All.begin(), All.end(), Tried) != All.end()) // not saved again meanwhile
		{
			FFileHelper::SaveStringToFile(FString(UTF8_TO_TCHAR(Check.report.c_str())), *ReportOf(TriedName), FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
		}
		Tried.reset();
	}
	if (!Trying.IsValid())
	{
		TryNext();
	}
	return Changed;
}

void FLevelFolder::TryNext()
{
	for (FFile& File : Files)
	{
		if (File.bToTry)
		{
			File.bToTry = false;
			const std::string Key = board::LevelFile::keyOf(TCHAR_TO_UTF8(*File.Name));
			for (const std::shared_ptr<board::OwnLevel>& Level : board::ownLevels())
			{
				if (Level->key == Key)
				{
					Tried = Level;
				}
			}
			if (Tried)
			{
				TriedName = File.Name;
				Trying = Async(EAsyncExecution::Thread, [this, Level = Tried] { return board::LevelCheck::of(*Level, [this] { return bStop.load(); }); });
				return;
			}
		}
	}
}
