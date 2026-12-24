#pragma once

#include "CoreMinimal.h"
#include "Sound/SoundEffectSubmix.h"
#include "Space.h"
#include "SpaceSound.generated.h"

/** How the place around the ride answers, from board::Space. */
USTRUCT()
struct FSubmixEffectSpaceSettings
{
	GENERATED_BODY()

	board::SpaceEffect::Setting Now;
};

/** Runs board::SpaceEffect on whatever is sent to its submix, so that the game and the browser page sound the same. */
class FSubmixEffectSpace : public FSoundEffectSubmix
{
public:
	virtual void Init(const FSoundEffectSubmixInitData& InitData) override;
	virtual void OnProcessAudio(const FSoundEffectSubmixInputData& In, FSoundEffectSubmixOutputData& Out) override;
	virtual void OnPresetChanged() override;

private:
	board::SpaceEffect Effect;
	TArray<float> Mono, Left, Right;
};

UCLASS()
class USubmixEffectSpacePreset : public USoundEffectSubmixPreset
{
	GENERATED_BODY()

public:
	EFFECT_PRESET_METHODS(SubmixEffectSpace)

	/** Once a frame. */
	void Follow(const board::Space& Space);

	UPROPERTY() FSubmixEffectSpaceSettings Settings;
};
