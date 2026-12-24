#pragma once

#include "CoreMinimal.h"

/** The game's side of Launch/Heelside.cs, the picture shown while Unreal loads. */
namespace LaunchPicture
{
	/** Gives the game's window our name and icon as soon as there is one. Call while the module starts. */
	void DressWindow();
	/** Tells the picture that the game has drawn, so it can go. Does nothing without a picture. */
	void PutAway();
}
