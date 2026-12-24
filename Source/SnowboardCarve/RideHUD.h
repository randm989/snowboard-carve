#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "RideHUD.generated.h"

class ARiderPawn;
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
	void DrawFilm(const ARiderPawn& Rider);

	/** Tells the menus which paintings there are. Each is read from its file when it is first shown. */
	void FindPaintings();
	const FTexture* GetPainting(const FString& Name);

	UPROPERTY() TObjectPtr<UTexture2D> Picture;
	UPROPERTY() TMap<FString, TObjectPtr<UTexture2D>> Paintings;
	TMap<FString, FString> PaintingFiles;
};
