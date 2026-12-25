#pragma once

#include "CoreMinimal.h"

/** The game's side of Launch/Heelside.cs, the picture shown while Unreal loads. HeelsideWindow gives the icon. */
namespace LaunchPicture
{
	/** Gives the game's window our name as soon as it is known. Call while the module starts. */
	void NameWindow();
	/** Tells the picture that the game has drawn, so it can go. Does nothing without a picture. */
	void PutAway();
	/** Whether the picture is playing the opening film, or waits after it for the game to draw. The game holds its title back until this is false. */
	bool HasFilm();
	/** Tells the picture that the player has skipped its film in the game's window. */
	void SkipFilm();
}
