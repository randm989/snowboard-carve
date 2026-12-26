#pragma once

#include "CoreMinimal.h"
#include "HAL/PlatformTime.h"

/** Writes to the log how long the game stood still for something, once this goes out of scope. */
class FLoadTime
{
public:
	explicit FLoadTime(const TCHAR* InWhat) : What(InWhat), Began(FPlatformTime::Seconds()) {}
	~FLoadTime()
	{
		UE_LOG(LogTemp, Display, TEXT("Loading: %.0f ms for %s"), (FPlatformTime::Seconds() - Began) * 1000.0, What);
	}

private:
	const TCHAR* What;
	double Began;
};
