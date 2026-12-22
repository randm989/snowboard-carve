#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "RideHUD.generated.h"

/** Gauges for lean, foot weight and balance, plus the reason for the last fall. */
UCLASS()
class ARideHUD : public AHUD
{
	GENERATED_BODY()

public:
	virtual void DrawHUD() override;
};
