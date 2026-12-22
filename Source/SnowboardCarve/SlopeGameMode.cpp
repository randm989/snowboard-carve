#include "SlopeGameMode.h"

#include "Engine/World.h"
#include "RideHUD.h"
#include "RiderPawn.h"
#include "TestSlope.h"

ASlopeGameMode::ASlopeGameMode()
{
	DefaultPawnClass = ARiderPawn::StaticClass();
	HUDClass = ARideHUD::StaticClass();
}

void ASlopeGameMode::StartPlay()
{
	GetWorld()->SpawnActor<ATestSlope>();
	Super::StartPlay();
}
