#pragma once

#include "CoreMinimal.h"
#include <string>

/**
 * Only with -live, for development: the game's end of talking to Claude about the level that is being ridden. The other end is
 * Launch/Talk.cs, which listens, asks Claude and says what came of it. They share the folder Saved/Live:
 *   here.md, here.png   where the rider is and what they see, from the game at every pause and after every change
 *   talk                there for as long as the button is held
 *   result.txt          "ok", or what is wrong with the level that was just saved
 *   say.txt             what to show the player. Written every second or two, so that an old one means that nobody listens
 */
class FLiveEdit
{
public:
	FLiveEdit();
	~FLiveEdit();
	static bool IsOn();

	/** Hands over where the rider is, and asks for a picture of it. */
	void Tell(const std::string& Words);
	/** True for the frame that the picture is taken from: the menus stay out of that one. */
	bool IsLooking() const { return Looking > 0; }
	void Hold(bool bNow);
	void Result(const std::string& Words);
	/** Call once a frame. */
	void Update(double DeltaSeconds);
	/** Whether the other end is there, and what it says. Only letters that the menus can show. */
	bool IsHeard() const { return bHeard; }
	const std::string& GetLine() const { return Line; }

private:
	static FString Folder();
	int32 Looking = 0;
	double Since = 0.0;
	bool bHeld = false, bHeard = false;
	std::string Line;
};
