#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "SlopeGameMode.generated.h"

/** Puts a test course in an empty map and gives the player a rider. */
UCLASS()
class ASlopeGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	ASlopeGameMode();
	virtual void StartPlay() override;
};
