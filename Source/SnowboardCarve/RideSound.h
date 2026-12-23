#pragma once

#include "Components/ActorComponent.h"
#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "SoundFeel.h"
#include "RideSound.generated.h"

class UAudioComponent;
class USoundBase;

/** Every sound in the game, in Project Settings > Game > Ride Sound. Swap in a better recording here. */
UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "Ride Sound"))
class URideSound : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	/** Loudness of everything. */
	UPROPERTY(Config, EditAnywhere, Category = "Sound", meta = (ClampMin = 0, ClampMax = 2)) float Volume = 0.8f;

	UPROPERTY(Config, EditAnywhere, Category = "What the board is doing") TSoftObjectPtr<USoundBase> Glide;
	UPROPERTY(Config, EditAnywhere, Category = "What the board is doing") TSoftObjectPtr<USoundBase> Hold;
	UPROPERTY(Config, EditAnywhere, Category = "What the board is doing") TSoftObjectPtr<USoundBase> Scrub;
	/** Ice and metal. */
	UPROPERTY(Config, EditAnywhere, Category = "What the board is doing") TSoftObjectPtr<USoundBase> Hard;
	UPROPERTY(Config, EditAnywhere, Category = "What the board is doing") TSoftObjectPtr<USoundBase> Wind;

	/** Leaning further than the edge holds. */
	UPROPERTY(Config, EditAnywhere, Category = "Warnings") TSoftObjectPtr<USoundBase> Slipping;
	/** The edge pushing harder than the lean can match. */
	UPROPERTY(Config, EditAnywhere, Category = "Warnings") TSoftObjectPtr<USoundBase> Biting;

	UPROPERTY(Config, EditAnywhere, Category = "Hits") TSoftObjectPtr<USoundBase> Caught;
	UPROPERTY(Config, EditAnywhere, Category = "Hits") TSoftObjectPtr<USoundBase> Landed;
	UPROPERTY(Config, EditAnywhere, Category = "Hits") TSoftObjectPtr<USoundBase> Fell;

	/** Small birds taking off, a lump of snow landing, and a bird calling far away. All quiet. */
	UPROPERTY(Config, EditAnywhere, Category = "Beside the run") TSoftObjectPtr<USoundBase> Flutter;
	UPROPERTY(Config, EditAnywhere, Category = "Beside the run") TSoftObjectPtr<USoundBase> Flump;
	UPROPERTY(Config, EditAnywhere, Category = "Beside the run") TSoftObjectPtr<USoundBase> Call;
};

/** Plays board::SoundFeel: loops that all run the whole time, as loud as the ride makes them, and hits. */
UCLASS()
class URideSoundPlayer : public UActorComponent
{
	GENERATED_BODY()

public:
	virtual void BeginPlay() override;

	void Reset();
	/** After each step of the simulation. */
	void Step(const board::State& State, const board::Surface& Under, double DeltaSeconds);
	/** Once a frame. */
	void Play();
	/** How loud everything is now, settings and mute included. */
	float GetVolume() const { return bMuted ? 0.0f : GetDefault<URideSound>()->Volume * Loudness; }

	bool bMuted = false;
	float Loudness = 1.0f; // 0..1, on top of URideSound::Volume

private:
	/** Cuts short any hit still ringing. */
	void EndHits();

	board::SoundFeel Feel;
	double Caught = 0.0, Landed = 0.0, Fell = 0.0; // the loudest of each since the last frame

	UPROPERTY() TArray<TObjectPtr<UAudioComponent>> Loops; // in the order of SoundFeel::Loop
	UPROPERTY() TArray<TObjectPtr<USoundBase>> Hits;	   // caught, landed, fell
	TArray<TWeakObjectPtr<UAudioComponent>> Ringing;
};
