#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "RideHUD.generated.h"

class UTexture2D;

/** Puts the menus and gauges from ui::GameUi on the screen, over the finished ink. */
UCLASS()
class ARideHUD : public AHUD
{
	GENERATED_BODY()

public:
	virtual void BeginPlay() override;
	virtual void DrawHUD() override;

private:
	UPROPERTY() TObjectPtr<UTexture2D> Picture;
};
