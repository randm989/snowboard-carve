#pragma once

#include "CoreMinimal.h"

/** The game's side of Launch/Heelside.cs, the picture shown while Unreal loads. HeelsideWindow gives the icon. */
namespace LaunchPicture
{
	/** Gives the game's window our name as soon as it is known. Call while the module starts. */
	void NameWindow();
	/** Tells the picture that the game has drawn, so it can go. Does nothing without a picture. */
	void PutAway();
}
