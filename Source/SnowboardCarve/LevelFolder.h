#pragma once

#include "Async/Future.h"
#include "CoreMinimal.h"
#include "LevelCheck.h"
#include <algorithm>
#include <atomic>
#include <memory>

/**
 * The levels that are files: every .json file in the project's Levels folder (LevelFile.h reads them). Those that players made, and the game's own runs
 * that are files too. A file that is saved
 * while the game runs is read again within a second. Scripted riders then try it on another thread, and what they found is
 * written beside it as <name>.report.md. A level is only numbers and words, so nobody's level can run anything.
 */
class FLevelFolder
{
public:
	~FLevelFolder();

	/** Everything that is new or changed since the last time. The levels' numbers, whether they can be ridden or not. */
	TArray<int32> Read();
	/** Call once a frame while the game is played. The same as Read, but looks at the folder only once a second, and sends the scripted riders out. */
	TArray<int32> Watch(double DeltaSeconds);

	/** Where to read what is wrong with a level, as a player finds it: Levels/sawmill.report.md. */
	FString ReportFor(int32 Number) const;
	/** The level's own file, in the same way. */
	FString FileOf(int32 Number) const { return ReportFor(Number).Replace(TEXT(".report.md"), TEXT(".json")); }

private:
	struct FFile
	{
		FString Name; // without .json
		FDateTime Saved;
		int64 Size = -1;
		bool bToTry = false;
	};
	static FString Folder();
	static FString ReportOf(const FString& Name);
	void TryNext();
	/** The 3D models that lie beside the levels. Levels that use one that changed are read again. */
	void ReadModels();

	TArray<FFile> Files;
	TArray<FFile> Models; // with .obj
	double Since = 0.0;
	std::atomic<bool> bStop{false};
	std::shared_ptr<board::OwnLevel> Tried; // the one the scripted riders are on
	FString TriedName;
	TFuture<board::LevelCheck> Trying;
};
