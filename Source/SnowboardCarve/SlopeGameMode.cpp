#include "SlopeGameMode.h"

#include "Engine/World.h"
#include "RideHUD.h"
#include "RiderPawn.h"
#include "TestCourse.h"

ASlopeGameMode::ASlopeGameMode()
{
	DefaultPawnClass = ARiderPawn::StaticClass();
	HUDClass = ARideHUD::StaticClass();
}

void ASlopeGameMode::StartPlay()
{
	GetWorld()->SpawnActor<ATestCourse>();
	Super::StartPlay();
}
