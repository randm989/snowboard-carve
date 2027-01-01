#pragma once

#include "CoreMinimal.h"
#include "Update.h"

class IHttpRequest;

/**
 * Looks once, at the start, whether a newer version is out, fetches its installer when the player asks for it and
 * runs that. Only in a packaged game: one that runs in Unreal is brought up to date in other ways. An installer that
 * is run by hand waits for the game to close too, and knows by this that it is still there.
 */
class FGameUpdate
{
public:
	explicit FGameUpdate(bool bLook);
	~FGameUpdate();

	const board::Update& Get() const { return News; }
	/** The player's word for the next step. True when the installer has been started and the game has to close. */
	bool Proceed();

private:
	void Look();
	void Fetch();
	FString GetFile() const;

	board::Update News;
	TSharedPtr<IHttpRequest, ESPMode::ThreadSafe> Request;
	TSharedRef<bool> Here = MakeShared<bool>(true); // answers that come after this has gone find it out here
	void* Running = nullptr;
};
