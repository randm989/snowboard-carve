#pragma once

#include "Async/Future.h"
#include "Components/SceneCaptureComponent2D.h"
#include "CoreMinimal.h"
#include "Photos.h"
#include <atomic>
#include <memory>
#include <string>
#include "RidePhotos.generated.h"

class FTexture;
class UTexture2D;
class UTextureRenderTarget2D;

/**
 * The camera of the photographers beside a run. BoardSim/core/Photos.h says when it goes off and where it points. Each picture is one
 * more look at the world, drawn on the graphics card and left there until the run is over: reading it back would hold up the ride.
 * Then the menus show them, and a button puts one in the folder that the player has picked.
 */
UCLASS()
class URidePhotos : public USceneCaptureComponent2D
{
	GENERATED_BODY()

public:
	URidePhotos();

	/** A new run: those of the last one are gone. */
	void Clear();
	/** Takes it now. Whatever turns to the eye has to be turned to this one already. */
	void Take(const board::Photo& Photo, int32 Number, const FPostProcessSettings& Look);
	/** One of those not read back yet, for a moment when a few ms don't matter. */
	void Develop();
	/** Null if the menus don't mean one of these. */
	const FTexture* Find(const FString& Name) const;
	/** Into that folder. Without one, or if it is gone, the player is asked for one first. */
	void Save(int32 Number, const FString& Level, const FString& Folder);
	/** Whether Windows has a window for picking one. */
	static bool CanPick();
	/** Opens that, at the folder picked before if there is one. */
	void Pick(const FString& Folder);
	/** While it is open, nothing that is pressed is meant for the game. */
	bool IsAsking() const { return *State == EState::Asking; }
	/** True once, when they have picked one. A picture that waited for it is saved then. */
	bool TakeAnswer(FString& Folder);
	/** What became of the last one saved. */
	std::string GetLine() const;

private:
	enum class EState : uint8 { None, Asking, Refused, Writing, Written, Failed };

	UPROPERTY() TArray<TObjectPtr<UTextureRenderTarget2D>> Negatives; // kept for the next run
	UPROPERTY() TArray<TObjectPtr<UTexture2D>> Prints;				   // null until developed
	TArray<TArray<FColor>> Pixels;
	TFuture<FString> Answer;
	int32 Waiting = INDEX_NONE; // the picture that waits for it
	FString WaitingLevel, Place;
	std::shared_ptr<std::atomic<EState>> State = std::make_shared<std::atomic<EState>>(EState::None);
};
