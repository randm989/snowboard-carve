#pragma once

#include "CoreMinimal.h"
#include "Templates/SharedPointer.h"

class FAudioDevice;

/**
 * Keeps the last seconds of the ride as a video in memory, so that one button saves what just happened to Videos\Heelside\Clips.
 * What is kept is the finished picture of the game's window and all of its sound. The picture is copied off the graphics card
 * without waiting for it, and ClipWindows.h does the rest on its own thread. Menus are left out, and only Windows has it so far.
 * ride.Clips=0 in the console stops it, to compare the frame rate.
 */
class FRideClips
{
public:
	FRideClips();
	~FRideClips();

	/** False where this can't be done: not on Windows, or no encoder. */
	bool IsPossible() const;
	/** Once a frame. Seconds are what the player wants kept, 0 for nothing. Another hill begins afresh. bShared: two halves record on one graphics card. */
	void Follow(bool bRiding, int32 Seconds, int32 Hill, bool bShared, FAudioDevice* Device, double DeltaSeconds);
	/** The button. The file is named after the level. */
	void Save(const FString& Level);
	/** What to tell the player about it, and how strongly. */
	const FString& GetLine() const { return Line; }
	double GetStrength() const { return FMath::Clamp(LineLeft * 2.0, 0.0, 1.0); }

private:
	void Say(const FString& Words);

	struct FTape;
	TSharedPtr<FTape, ESPMode::ThreadSafe> Tape;
	FDelegateHandle Shutter;
	uint32 HeardOn = 0; // the audio device that is listened to
	int32 Hill = 0, Seconds = 0;
	FString Line;
	double LineLeft = 0.0;
	double Since = 0.0; // when keeping last stopped, s
	double SaveIn = 0.0; // -saveclip=
};
