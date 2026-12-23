#pragma once

#include "Components/ActorComponent.h"
#include "CoreMinimal.h"
#include "OpeningFilm.generated.h"

class FTexture;
class UMediaPlayer;
class UMediaSoundComponent;
class UMediaTexture;

/**
 * Plays Content/Movies/Opening.mp4, which stays out of the public repository. To change the film,
 * replace the file. Without it the game starts at the title. ui::GameUi decides when it ends.
 */
UCLASS()
class UOpeningFilm : public UActorComponent
{
	GENERATED_BODY()

public:
	/** False if there is no film. */
	bool Start();
	void PutAway();
	bool IsOut() const { return Player != nullptr; }
	/** -1 until it runs, and once it has stopped. */
	double GetSecondsLeft() const;
	void SetVolume(float Volume);
	/** The picture and its width / height. Null until there is one. */
	const FTexture* GetPicture(double& OutAspect) const;

private:
	UPROPERTY() TObjectPtr<UMediaPlayer> Player;
	UPROPERTY() TObjectPtr<UMediaTexture> Picture;
	UPROPERTY() TObjectPtr<UMediaSoundComponent> Voice;
};
