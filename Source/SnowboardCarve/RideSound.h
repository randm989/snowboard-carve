#pragma once

#include "Ambience.h"
#include "Components/ActorComponent.h"
#include "CoreMinimal.h"
#include "Ears.h"
#include "Engine/DeveloperSettings.h"
#include "Music.h"
#include "SoundFeel.h"
#include "Voices.h"
#include "RideSound.generated.h"

class AScenery;
class UAudioComponent;
struct FStreamableHandle;
class USoundAttenuation;
class USoundBase;
class USoundSubmix;
class USubmixEffectSpacePreset;

/** Every sound in the game, in Project Settings > Game > Ride Sound. Swap in a better recording here. */
UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "Ride Sound"))
class URideSound : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	/** Loudness of what other people say, against everything else. */
	UPROPERTY(Config, EditAnywhere, Category = "Sound", meta = (ClampMin = 0, ClampMax = 2)) float Talk = 1.0f;
	/** Loudness of everything. */
	UPROPERTY(Config, EditAnywhere, Category = "Sound", meta = (ClampMin = 0, ClampMax = 2)) float Volume = 0.8f;

	UPROPERTY(Config, EditAnywhere, Category = "What the board is doing") TSoftObjectPtr<USoundBase> Glide;
	UPROPERTY(Config, EditAnywhere, Category = "What the board is doing") TSoftObjectPtr<USoundBase> Hold;
	UPROPERTY(Config, EditAnywhere, Category = "What the board is doing") TSoftObjectPtr<USoundBase> Scrub;
	/** Deep snow, in place of gliding and holding. */
	UPROPERTY(Config, EditAnywhere, Category = "What the board is doing") TSoftObjectPtr<USoundBase> Powder;
	/** A fallen body sliding or rolling. */
	UPROPERTY(Config, EditAnywhere, Category = "What the board is doing") TSoftObjectPtr<USoundBase> Dragging;
	/** Deep snow packing down as the board goes deeper into it. */
	UPROPERTY(Config, EditAnywhere, Category = "What the board is doing") TSoftObjectPtr<USoundBase> Sinking;
	/** The tail swung round the front foot. */
	UPROPERTY(Config, EditAnywhere, Category = "What the board is doing") TSoftObjectPtr<USoundBase> Sweeping;
	/** Wood and rock. */
	UPROPERTY(Config, EditAnywhere, Category = "What the board is doing") TSoftObjectPtr<USoundBase> Hard;
	UPROPERTY(Config, EditAnywhere, Category = "What the board is doing") TSoftObjectPtr<USoundBase> Wind;
	/** The higher part of the wind, which comes in as the ride gets fast. */
	UPROPERTY(Config, EditAnywhere, Category = "What the board is doing") TSoftObjectPtr<USoundBase> Rush;
	/** Ice under a flat board, and under an edge. */
	UPROPERTY(Config, EditAnywhere, Category = "What the board is doing") TSoftObjectPtr<USoundBase> Skim;
	UPROPERTY(Config, EditAnywhere, Category = "What the board is doing") TSoftObjectPtr<USoundBase> Slice;
	/** A box or a rail under a flat board, under an edge, and under one pressed hard. */
	UPROPERTY(Config, EditAnywhere, Category = "What the board is doing") TSoftObjectPtr<USoundBase> Waxed;
	UPROPERTY(Config, EditAnywhere, Category = "What the board is doing") TSoftObjectPtr<USoundBase> Whet;
	UPROPERTY(Config, EditAnywhere, Category = "What the board is doing") TSoftObjectPtr<USoundBase> Grind;
	/** The bass that comes back with the board after a pump that was timed well. */
	UPROPERTY(Config, EditAnywhere, Category = "What the board is doing") TSoftObjectPtr<USoundBase> Weight;

	/** Leaning further than the edge holds. */
	UPROPERTY(Config, EditAnywhere, Category = "Warnings") TSoftObjectPtr<USoundBase> Slipping;
	/** The edge pushing harder than the lean can match. */
	UPROPERTY(Config, EditAnywhere, Category = "Warnings") TSoftObjectPtr<USoundBase> Biting;

	UPROPERTY(Config, EditAnywhere, Category = "Hits") TSoftObjectPtr<USoundBase> Caught;
	/** Landings on packed snow, deep snow, and ice or metal. */
	UPROPERTY(Config, EditAnywhere, Category = "Hits") TSoftObjectPtr<USoundBase> Landed;
	UPROPERTY(Config, EditAnywhere, Category = "Hits") TSoftObjectPtr<USoundBase> Puffed;
	UPROPERTY(Config, EditAnywhere, Category = "Hits") TSoftObjectPtr<USoundBase> Clapped;

	/** A track in the snow going by under the board. */
	UPROPERTY(Config, EditAnywhere, Category = "Hits") TSoftObjectPtr<USoundBase> Crossed;
	/** A hand, a knee and the board of a fallen rider meeting the snow, tumbling or getting up. */
	UPROPERTY(Config, EditAnywhere, Category = "Hits") TSoftObjectPtr<USoundBase> Patted;
	UPROPERTY(Config, EditAnywhere, Category = "Hits") TSoftObjectPtr<USoundBase> Knelt;
	UPROPERTY(Config, EditAnywhere, Category = "Hits") TSoftObjectPtr<USoundBase> Setdown;
	/** A landing stomped well, on top of the landing itself. */
	UPROPERTY(Config, EditAnywhere, Category = "Hits") TSoftObjectPtr<USoundBase> Plumped;

	/** One for each kind of fall, in the order of board::Fall. */
	UPROPERTY(Config, EditAnywhere, Category = "Falls") TSoftObjectPtr<USoundBase> Washed;
	UPROPERTY(Config, EditAnywhere, Category = "Falls") TSoftObjectPtr<USoundBase> Thrown;
	UPROPERTY(Config, EditAnywhere, Category = "Falls") TSoftObjectPtr<USoundBase> Slammed;
	UPROPERTY(Config, EditAnywhere, Category = "Falls") TSoftObjectPtr<USoundBase> Crumpled;
	UPROPERTY(Config, EditAnywhere, Category = "Falls") TSoftObjectPtr<USoundBase> Knocked;

	/** Small birds taking off, a lump of snow landing, and a bird calling far away. All quiet. */
	UPROPERTY(Config, EditAnywhere, Category = "Beside the run") TSoftObjectPtr<USoundBase> Flutter;
	UPROPERTY(Config, EditAnywhere, Category = "Beside the run") TSoftObjectPtr<USoundBase> Flump;
	UPROPERTY(Config, EditAnywhere, Category = "Beside the run") TSoftObjectPtr<USoundBase> Call;
	/** Dynamite going off. The only loud one here. */
	UPROPERTY(Config, EditAnywhere, Category = "Beside the run") TSoftObjectPtr<USoundBase> Blast;
	/** A trunk that gives way all at once, and its crown stopping dead. */
	UPROPERTY(Config, EditAnywhere, Category = "Beside the run") TSoftObjectPtr<USoundBase> Snapped;

	/** Wind in the open and in the trees, and the lift. Looped. */
	UPROPERTY(Config, EditAnywhere, Category = "The mountain") TSoftObjectPtr<USoundBase> Breeze;
	UPROPERTY(Config, EditAnywhere, Category = "The mountain") TSoftObjectPtr<USoundBase> Pines;
	UPROPERTY(Config, EditAnywhere, Category = "The mountain") TSoftObjectPtr<USoundBase> Lift;
	/** Land that changes its shape: the ground shaking for as long as it lasts, looped, and the blow it begins with. */
	UPROPERTY(Config, EditAnywhere, Category = "The mountain") TSoftObjectPtr<USoundBase> Quake;
	UPROPERTY(Config, EditAnywhere, Category = "The mountain") TSoftObjectPtr<USoundBase> Boom;
	/** What is in a pocket, heard more clearly near old tracks. Looped. */
	UPROPERTY(Config, EditAnywhere, Category = "The mountain") TSoftObjectPtr<USoundBase> Hum;
	/** Far-off sounds: snow sliding, a trunk creaking, a woodpecker, a bell, and a chair passing a tower. */
	UPROPERTY(Config, EditAnywhere, Category = "The mountain") TSoftObjectPtr<USoundBase> Rumble;
	UPROPERTY(Config, EditAnywhere, Category = "The mountain") TSoftObjectPtr<USoundBase> Creak;
	UPROPERTY(Config, EditAnywhere, Category = "The mountain") TSoftObjectPtr<USoundBase> Peck;
	UPROPERTY(Config, EditAnywhere, Category = "The mountain") TSoftObjectPtr<USoundBase> Bell;
	UPROPERTY(Config, EditAnywhere, Category = "The mountain") TSoftObjectPtr<USoundBase> Clack;

	/** A little snow sliding off a branch close by. */
	UPROPERTY(Config, EditAnywhere, Category = "The mountain") TSoftObjectPtr<USoundBase> Sift;

	/** Somebody else's board, looped, and somebody else falling and landing. */
	UPROPERTY(Config, EditAnywhere, Category = "Other people") TSoftObjectPtr<USoundBase> Passing;
	UPROPERTY(Config, EditAnywhere, Category = "Other people") TSoftObjectPtr<USoundBase> Tumbled;
	UPROPERTY(Config, EditAnywhere, Category = "Other people") TSoftObjectPtr<USoundBase> Thumped;

	/** Snowcats at work, looped: their engines, heard from far off, and their tracks and tillers, close to. */
	UPROPERTY(Config, EditAnywhere, Category = "Other people") TSoftObjectPtr<USoundBase> Engine;
	UPROPERTY(Config, EditAnywhere, Category = "Other people") TSoftObjectPtr<USoundBase> Treads;

	/** One letter of somebody's words in a scene. */
	UPROPERTY(Config, EditAnywhere, Category = "Other people") TSoftObjectPtr<USoundBase> Blip;

	/** Loudness of the music, against everything else. The tunes are in Content/SoundPicked, by the names in board::Music. */
	UPROPERTY(Config, EditAnywhere, Category = "Sound", meta = (ClampMin = 0, ClampMax = 3)) float Tunes = 1.0f;
};

/**
 * Plays board::SoundFeel, loops that all run the whole time, as loud as the ride makes them, and hits;
 * and board::Ambience, the mountain around the ride.
 */
UCLASS()
class URideSoundPlayer : public UActorComponent
{
	GENERATED_BODY()

public:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

	/** Listens to a new course. Call Forget before the old one goes. */
	void Surround(const board::Course& Course, const AScenery& InScenery);
	void Forget();

	void Reset();
	/** Once a frame, after the pose: what of a fallen rider is on the snow. */
	void Touch(const board::Touching& Touching) { Feel.touch(Touching); }
	/** After each step of the simulation. Rut is board::Snow::jolt. */
	void Step(const board::State& State, const board::Surface& Under, double Rut, double DeltaSeconds);
	/** Once a frame: what is heard of the mountain and of other people is played by one half of a split screen only. Null without one. */
	void Share(board::Ears* Ears, int32 Half) { Listener.share(Ears, Half); }
	/** Everybody else on the hill, before each Play. */
	void Hear(std::vector<board::Other> Others);
	/** A gust over the rider, and trees near them that it shakes, 0 to 1. */
	void Blow(double Gust, double Rattle);
	/** The snowcats at work, the same. */
	void HearEngines(std::vector<board::Engine> Cats);
	/** Once a frame. Behind a menu the board is silent, and the wind and any music go on. No music begins while bWait is set. */
	void Play(const board::State& State, double Music, bool bInMenu, bool bWait, double DeltaSeconds);
	/**
	 * Lets the place answer a sound as well: a tunnel rings, a ravine echoes. Call it once the sound has started.
	 * It goes by the sound's own volume. Share is how much of it goes in; a voice goes in whole.
	 */
	void SendToSpace(UAudioComponent* Heard, float Share = 1.0f);
	/** What the other people are saying. Once a frame, behind a menu too, where they fall silent. */
	void Speak(const board::Voices& Voices, bool bInMenu);
	/** One letter of somebody's words in a scene, at this pitch. */
	void PlayLetter(double Pitch);
	/** Somebody's words in a scene, once a frame. Whenever Serial changes, the last ones stop and Clip starts, if there is one. It waits while bHold is set. */
	void Tell(int32 Serial, const std::string& Clip, bool bHold);
	/** Whether a line in a scene has been imported. Those that have are loaded in the background. */
	static bool HasRecording(const std::string& Clip);
	void LoadScenes();
	/** How hard the ground shakes while the land changes its shape, 0 to 1. */
	double GetShaking() const { return Around ? Around->shaking : 0.0; }
	/** How loud everything is now, settings and mute included. */
	float GetVolume() const { return GetDefault<URideSound>()->Volume * Loudness; }

	float Loudness = 1.0f; // 0..1, on top of URideSound::Volume
	bool bToldBeside = false; // the other half of a split screen plays a line of a scene now

private:
	void OpenSpace();
	/** Cuts short any hit still ringing. */
	void EndHits();
	void PlayAround(const board::State& State, bool bInMenu, double DeltaSeconds);
	void PlayMusic(const board::State& State, double Wanted, bool bInMenu, bool bWait, double DeltaSeconds);
	/** Close to the ears, -1 left to 1 right. */
	FVector Beside(double Pan) const;

	board::SoundFeel Feel;
	double Loudest[board::SoundFeel::HitCount] = {}; // of each hit since the last frame
	TUniquePtr<board::Ambience> Around;
	const AScenery* Scenery = nullptr;
	board::Music Tunes;
	board::Listener Listener;
	bool bAsking[board::Voices::slotCount] = {}; // a new line that waits to be let in
	int32 TunePlaying = 0; // board::Music::serial of the one in Tune

	UPROPERTY() TArray<TObjectPtr<UAudioComponent>> Loops; // in the order of SoundFeel::Loop
	UPROPERTY() TArray<TObjectPtr<USoundBase>> Hits;	   // in the order of SoundFeel::Hit
	UPROPERTY() TArray<TObjectPtr<UAudioComponent>> Beds;  // in the order of Ambience::Bed
	UPROPERTY() TArray<TObjectPtr<UAudioComponent>> Passers; // in the order of Ambience::passing, then the snowcats' engines and tracks
	UPROPERTY() TArray<TObjectPtr<USoundBase>> Voices;	   // in the order of Ambience::Voice
	UPROPERTY() TObjectPtr<USoundBase> Letter;
	UPROPERTY() TObjectPtr<UAudioComponent> Tune;
	UPROPERTY() TObjectPtr<USoundAttenuation> Sideways;	   // sets the side a sound comes from, never its loudness
	UPROPERTY() TObjectPtr<USoundSubmix> Space;			   // what is sent here is answered by the place around the ride
	UPROPERTY() TObjectPtr<USubmixEffectSpacePreset> Answers;
	float Shares[board::SoundFeel::LoopCount] = {};		   // how much of each loop goes there now
	TArray<TWeakObjectPtr<UAudioComponent>> Ringing;

	TSharedPtr<FStreamableHandle> Recordings; // keeps every spoken line in memory. There are none in a copy of the public repository
	TWeakObjectPtr<UAudioComponent> Speaking[board::Voices::slotCount];
	int32 Spoken[board::Voices::slotCount] = {}; // serial of the line in each
	int32 Stopped = 0;
	TSharedPtr<FStreamableHandle> SceneRecordings;
	TWeakObjectPtr<UAudioComponent> Telling; // the line of a scene
	float MakesRoom = 0.0f; // 0..1, how far the hill, the wind and the music step back for it
	int32 Told = 0;							 // its serial
};
