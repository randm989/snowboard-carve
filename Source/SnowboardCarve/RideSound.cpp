#include "RideSound.h"

#include "AudioDevice.h"
#include "Components/AudioComponent.h"
#include "Engine/AssetManager.h"
#include "Engine/StreamableManager.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "LoadTime.h"
#include "Misc/PackageName.h"
#include "RideMeasure.h"
#include "Scenes.h"
#include "SceneryActor.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundSubmix.h"
#include "Sound/SoundWave.h"
#include "SpaceSound.h"

namespace
{
	// Balances the loops against each other, as on the browser page.
	constexpr float Gains[board::SoundFeel::LoopCount] = {0.9f, 1.2f, 1.2f, 1.0f, 1.0f, 1.0f, 0.42f, 1.0f, 0.9f, 0.8f, 0.7f, 0.3f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f};

	/** The sound, or the one of the same name in Content/SoundPicked, which is kept out of the public repository. */
	USoundBase* Load(const TSoftObjectPtr<USoundBase>& Chosen)
	{
		const FString Name = Chosen.GetAssetName(), Package = TEXT("/Game/SoundPicked/") + Name;
		if (!Name.IsEmpty() && FPackageName::DoesPackageExist(Package))
		{
			if (USoundBase* Picked = LoadObject<USoundBase>(nullptr, *(Package + TEXT(".") + Name)))
			{
				return Picked;
			}
		}
		return Chosen.LoadSynchronous();
	}

	/** Readies a sound to run for ever, silent or not. */
	USoundBase* LoadLoop(const TSoftObjectPtr<USoundBase>& Chosen)
	{
		USoundBase* Made = Load(Chosen);
		if (Made)
		{
			Made->VirtualizationMode = EVirtualizationMode::PlayWhenSilent; // or it would stop at zero volume
			if (USoundWave* Wave = Cast<USoundWave>(Made))
			{
				Wave->bLooping = true;
			}
		}
		return Made;
	}

	/** A line somebody can say, imported by Sound/import_sounds.py. */
	FSoftObjectPath Recording(const std::string& Clip)
	{
		FString Name = UTF8_TO_TCHAR(Clip.c_str());
		Name[0] = FChar::ToUpper(Name[0]);
		return FSoftObjectPath(TEXT("/Game/SoundPicked/Voices/") + Name + TEXT(".") + Name);
	}

	FSoftObjectPath Recording(int32 Line, int32 Voice)
	{
		return Recording(board::Voices::clip(Line, Voice));
	}
}

void URideSoundPlayer::BeginPlay()
{
	Super::BeginPlay();
	const FLoadTime Time(TEXT("the sounds"));
	const URideSound* Set = GetDefault<URideSound>();
	OpenSpace();
	const TSoftObjectPtr<USoundBase>* Chosen[] = {&Set->Glide, &Set->Hold, &Set->Scrub, &Set->Slipping, &Set->Biting, &Set->Hard, &Set->Wind, &Set->Powder, &Set->Dragging, &Set->Sinking, &Set->Sweeping, &Set->Rush, &Set->Skim, &Set->Slice, &Set->Waxed, &Set->Whet, &Set->Grind, &Set->Weight};
	static_assert(UE_ARRAY_COUNT(Chosen) == board::SoundFeel::LoopCount, "one sound for each loop");
	for (const TSoftObjectPtr<USoundBase>* Sound : Chosen)
	{
		UAudioComponent* Loop = nullptr;
		if (USoundBase* Made = LoadLoop(*Sound))
		{
			Loop = UGameplayStatics::CreateSound2D(this, Made, 0.0f, 1.0f, 0.0f, nullptr, false, false);
		}
		if (Loop)
		{
			Loop->Play();
		}
		Loops.Add(Loop);
	}
	for (const TSoftObjectPtr<USoundBase>* Hit : {&Set->Caught, &Set->Landed, &Set->Puffed, &Set->Clapped, &Set->Washed, &Set->Thrown, &Set->Slammed, &Set->Crumpled, &Set->Knocked, &Set->Crossed, &Set->Patted, &Set->Knelt, &Set->Setdown, &Set->Plumped})
	{
		Hits.Add(Load(*Hit));
	}
	check(Hits.Num() == board::SoundFeel::HitCount);

	Sideways = NewObject<USoundAttenuation>(this);
	Sideways->Attenuation.bAttenuate = false;
	Sideways->Attenuation.bSpatialize = true;
	for (const TSoftObjectPtr<USoundBase>* Bed : {&Set->Breeze, &Set->Pines, &Set->Lift, &Set->Quake, &Set->Hum})
	{
		UAudioComponent* Loop = nullptr;
		if (USoundBase* Made = LoadLoop(*Bed))
		{
			if (Bed == &Set->Lift)
			{
				Loop = UGameplayStatics::SpawnSoundAtLocation(this, Made, FVector::ZeroVector, FRotator::ZeroRotator, 0.0f, 1.0f, 0.0f, Sideways, nullptr, false);
			}
			else
			{
				Loop = UGameplayStatics::SpawnSound2D(this, Made, 0.0f, 1.0f, 0.0f, nullptr, false, false);
			}
		}
		Beds.Add(Loop);
	}
	const TSoftObjectPtr<USoundBase>* Moving[] = {&Set->Passing, &Set->Passing, &Set->Passing, &Set->Engine, &Set->Treads};
	static_assert(UE_ARRAY_COUNT(Moving) == board::Ambience::passers + 2, "one sound for each");
	for (int32 Index = 0; Index < UE_ARRAY_COUNT(Moving); ++Index)
	{
		UAudioComponent* Loop = nullptr;
		if (USoundBase* Made = LoadLoop(*Moving[Index]))
		{
			// Each starts at its own point, or two riders side by side would sound like one.
			Loop = UGameplayStatics::SpawnSoundAtLocation(this, Made, FVector::ZeroVector, FRotator::ZeroRotator, 0.0f, 1.0f, Index * 1.3f, Sideways, nullptr, false);
		}
		if (Loop)
		{
			Loop->SetLowPassFilterEnabled(true);
			SendToSpace(Loop, board::Space::sendOther);
		}
		Passers.Add(Loop);
	}
	for (const TSoftObjectPtr<USoundBase>* Voice : {&Set->Rumble, &Set->Creak, &Set->Peck, &Set->Bell, &Set->Clack, &Set->Sift, &Set->Tumbled, &Set->Thumped, &Set->Boom})
	{
		Voices.Add(Voice->LoadSynchronous());
	}
	Letter = Set->Blip.LoadSynchronous();
	check(Beds.Num() == board::Ambience::BedCount && Voices.Num() == board::Ambience::VoiceCount);

	TArray<FSoftObjectPath> Lines;
	for (int32 Line = 0; Line < board::voiceLineCount; ++Line)
	{
		for (int32 Voice = 0; Voice < board::voicesEach; ++Voice)
		{
			const FSoftObjectPath Path = Recording(Line, Voice);
			if (FPackageName::DoesPackageExist(Path.GetLongPackageName()))
			{
				Lines.Add(Path);
			}
		}
	}
	if (Lines.Num() > 0)
	{
		Recordings = UAssetManager::GetStreamableManager().RequestAsyncLoad(Lines); // in the background, so that nobody's first word holds up the ride
	}
}

void URideSoundPlayer::Speak(const board::Voices& Talk, bool bInMenu)
{
	const bool bHush = Talk.stopped != Stopped;
	// Two halves of a screen may both hear the same people. The nearer one has them speak, and the other drops the line.
	double Away = 1e9;
	bool bTalks = false;
	for (int32 Index = 0; Index < board::Voices::slotCount; ++Index)
	{
		const board::Voices::Slot& Slot = Talk.slots[Index];
		bAsking[Index] = (bAsking[Index] || Slot.serial != Spoken[Index]) && Slot.left > 0.0 && !bHush && !bInMenu;
		if (bAsking[Index] || (Speaking[Index].IsValid() && Speaking[Index]->IsPlaying() && !bHush && !bInMenu))
		{
			bTalks = true;
			Away = FMath::Min(Away, Slot.away);
		}
	}
	Listener.ask(bTalks, Away);
	const board::Listener::Floor Floor = Listener.floor();
	Stopped = Talk.stopped;
	const float Volume = bInMenu ? 0.0f : GetVolume() * GetDefault<URideSound>()->Talk * static_cast<float>(board::Voices::gain);
	for (int32 Index = 0; Index < board::Voices::slotCount; ++Index)
	{
		const board::Voices::Slot& Slot = Talk.slots[Index];
		const bool bNew = Slot.serial != Spoken[Index];
		Spoken[Index] = Slot.serial;
		if ((bHush || bNew) && Speaking[Index].IsValid())
		{
			Speaking[Index]->FadeOut(0.1f, 0.0f);
			Speaking[Index].Reset();
		}
		const float Loud = static_cast<float>(Slot.loud) * Volume;
		const bool bStarts = bAsking[Index] && Floor == board::Listener::Mine;
		bAsking[Index] = bAsking[Index] && Floor == board::Listener::Wait;
		if (bStarts && Loud > 0.0f)
		{
			if (USoundBase* Line = Cast<USoundBase>(Recording(Slot.line, Slot.voice).ResolveObject()))
			{
				Speaking[Index] = UGameplayStatics::SpawnSoundAtLocation(this, Line, Beside(Slot.pan), FRotator::ZeroRotator, Loud, static_cast<float>(Slot.pitch), 0.0f, Sideways);
				SendToSpace(Speaking[Index].Get());
			}
		}
		if (UAudioComponent* Voice = Speaking[Index].Get())
		{
			Voice->SetVolumeMultiplier(FMath::Max(Loud, 0.001f)); // a sound at nothing at all is ended
			Voice->SetWorldLocation(Beside(Slot.pan));
			Voice->SetLowPassFilterEnabled(true);
			Voice->SetLowPassFilterFrequency(static_cast<float>(Slot.cutoff));
		}
	}
}

void URideSoundPlayer::EndPlay(const EEndPlayReason::Type Reason)
{
	if (Space)
	{
		if (FAudioDevice* Device = GetWorld()->GetAudioDeviceRaw())
		{
			Device->UnregisterSoundSubmix(Space, true);
		}
		Space = nullptr;
	}
	Super::EndPlay(Reason);
}

void URideSoundPlayer::OpenSpace()
{
	FAudioDevice* Device = GetWorld()->GetAudioDeviceRaw();
	if (!Device)
	{
		return; // running without sound
	}
	Answers = NewObject<USubmixEffectSpacePreset>(this);
	Space = NewObject<USoundSubmix>(this);
	Space->bAutoDisable = false; // or a ring would be cut off as soon as the sound that made it ends
	Space->SubmixEffectChain.Add(Answers);
	Device->RegisterSoundSubmix(Space, true);
}

void URideSoundPlayer::SendToSpace(UAudioComponent* Heard, float Share)
{
	if (Heard && Space)
	{
		Heard->SetSubmixSend(Space, Share);
	}
}

void URideSoundPlayer::Surround(const board::Course& Course, const AScenery& InScenery)
{
	Scenery = &InScenery;
	Around = MakeUnique<board::Ambience>(Course, Scenery->GetAround());
}

void URideSoundPlayer::Forget()
{
	Around.Reset();
	Scenery = nullptr;
}

void URideSoundPlayer::Blow(double Gust, double Rattle)
{
	if (Around)
	{
		Around->gust = Gust;
		Around->rattle = Rattle;
	}
}

void URideSoundPlayer::Hear(std::vector<board::Other> Others)
{
	if (Around)
	{
		Around->hear(std::move(Others));
	}
}

void URideSoundPlayer::HearEngines(std::vector<board::Engine> Cats)
{
	if (Around)
	{
		Around->hearEngines(std::move(Cats));
	}
}

void URideSoundPlayer::Reset()
{
	Feel.reset();
	for (double& Size : Loudest)
	{
		Size = 0.0;
	}
	EndHits();
}

void URideSoundPlayer::EndHits()
{
	for (const TWeakObjectPtr<UAudioComponent>& Hit : Ringing)
	{
		if (Hit.IsValid())
		{
			Hit->FadeOut(0.05f, 0.0f);
		}
	}
	Ringing.Reset();
}

void URideSoundPlayer::Step(const board::State& State, const board::Surface& Under, double Rut, double DeltaSeconds)
{
	Feel.update(State, Under, DeltaSeconds, Rut);
	for (int32 Index = 0; Index < board::SoundFeel::HitCount; ++Index)
	{
		Loudest[Index] = FMath::Max(Loudest[Index], Feel.hit[Index]);
	}
}

void URideSoundPlayer::Play(const board::State& State, double Music, bool bInMenu, bool bWait, double DeltaSeconds)
{
	const FTimedWork Timed(EWork::Sound);
	// While a line of a scene is heard, the hill and the wind make room for it. What the board tells the rider stays as it is.
	const bool bTold = (bToldBeside || (Telling.IsValid() && Telling->IsPlaying())) && !bInMenu;
	MakesRoom = FMath::Lerp(bTold ? 1.0f : 0.0f, MakesRoom, FMath::Exp(-static_cast<float>(DeltaSeconds) / (bTold ? 0.12f : 0.5f)));
	Listener.hear(board::Ears::Wind, bInMenu ? 0.0 : Feel.level[board::SoundFeel::Wind]);
	Listener.hear(board::Ears::Rush, bInMenu ? 0.0 : Feel.level[board::SoundFeel::Rush]);
	PlayAround(State, bInMenu, DeltaSeconds);
	PlayMusic(State, Music, bInMenu, bWait, DeltaSeconds);
	const float Volume = bInMenu ? 0.0f : GetVolume();
	const auto OwnPart = [this](int32 Of) { return static_cast<float>(Of == board::SoundFeel::Wind ? Listener.gain(board::Ears::Wind) : Of == board::SoundFeel::Rush ? Listener.gain(board::Ears::Rush) : 1.0); };
	for (int32 Index = 0; Index < Loops.Num(); ++Index)
	{
		if (UAudioComponent* Loop = Loops[Index])
		{
			const bool bAir = Index == board::SoundFeel::Wind || Index == board::SoundFeel::Rush;
			Loop->SetVolumeMultiplier(static_cast<float>(Feel.level[Index]) * Gains[Index] * (bAir ? 1.0f - 0.5f * MakesRoom : 1.0f) * OwnPart(Index) * Volume);
			Loop->SetPitchMultiplier(static_cast<float>(Feel.pitchOf(Index)));
			const float Share = Around ? static_cast<float>(Around->space.send(static_cast<board::SoundFeel::Loop>(Index))) : 0.0f;
			if (FMath::Abs(Share - Shares[Index]) > 0.01f)
			{
				Shares[Index] = Share;
				SendToSpace(Loop, Share);
			}
		}
	}
	Ringing.RemoveAll([](const TWeakObjectPtr<UAudioComponent>& Hit) { return !Hit.IsValid(); });
	for (int32 Index = 0; Index < Hits.Num(); ++Index)
	{
		if (Hits[Index] && Loudest[Index] > 0.0 && Volume > 0.0f)
		{
			// Tracks, hands and knees come several in a row, and no two sound the same. Nor do two crashes.
			const float Pitch = Index < board::SoundFeel::Collided ? 1.0f : FMath::FRandRange(0.92f, 1.08f);
			UAudioComponent* Hit = UGameplayStatics::SpawnSound2D(this, Hits[Index], static_cast<float>(Loudest[Index]) * Volume, Pitch);
			SendToSpace(Hit, static_cast<float>(board::Space::send(static_cast<board::SoundFeel::Hit>(Index))));
			Ringing.Add(Hit);
		}
		Loudest[Index] = 0.0;
	}
}

void URideSoundPlayer::PlayLetter(double Pitch)
{
	if (Letter && GetVolume() > 0.0f)
	{
		UGameplayStatics::PlaySound2D(this, Letter, 0.45f * GetVolume(), static_cast<float>(Pitch));
	}
}

bool URideSoundPlayer::HasRecording(const std::string& Clip)
{
	return !Clip.empty() && FPackageName::DoesPackageExist(Recording(Clip).GetLongPackageName());
}

void URideSoundPlayer::LoadScenes()
{
	TArray<FSoftObjectPath> Lines;
	for (const auto& Line : board::scenes().recorded)
	{
		Lines.Add(Recording(Line.first));
	}
	if (Lines.Num() > 0)
	{
		SceneRecordings = UAssetManager::GetStreamableManager().RequestAsyncLoad(Lines);
	}
}

void URideSoundPlayer::Tell(int32 Serial, const std::string& Clip, bool bHold)
{
	if (Serial != Told)
	{
		Told = Serial;
		if (Telling.IsValid())
		{
			Telling->SetPaused(false);
			Telling->FadeOut(0.1f, 0.0f);
			Telling.Reset();
		}
		if (!Clip.empty())
		{
			if (USoundBase* Line = Cast<USoundBase>(Recording(Clip).TryLoad()))
			{
				Telling = UGameplayStatics::SpawnSound2D(this, Line, FMath::Max(GetVolume() * GetDefault<URideSound>()->Talk, 0.001f));
			}
		}
	}
	if (UAudioComponent* Voice = Telling.Get())
	{
		Voice->SetVolumeMultiplier(FMath::Max(GetVolume() * GetDefault<URideSound>()->Talk, 0.001f)); // a sound at nothing at all is ended
		Voice->SetPaused(bHold);
	}
}

FVector URideSoundPlayer::Beside(double Pan) const
{
	FVector Eye = FVector::ZeroVector;
	FRotator Facing = FRotator::ZeroRotator;
	if (const APlayerController* Player = GetWorld()->GetFirstPlayerController())
	{
		Player->GetPlayerViewPoint(Eye, Facing);
	}
	const FRotationMatrix Axes(Facing);
	return Eye + (Axes.GetScaledAxis(EAxis::Y) * Pan + Axes.GetScaledAxis(EAxis::X) * FMath::Sqrt(FMath::Max(0.0, 1.0 - Pan * Pan))) * 1000.0;
}

void URideSoundPlayer::PlayMusic(const board::State& State, double Wanted, bool bInMenu, bool bWait, double DeltaSeconds)
{
	const double Warning = FMath::Max(Feel.level[board::SoundFeel::Slipping], Feel.level[board::SoundFeel::Biting]);
	Tunes.update(Scenery ? Scenery->GetDaylight() : board::daylights[0], length(State.vel), Warning, Wanted, bInMenu, bWait, DeltaSeconds);
	if (Tune && (Tunes.tune < 0 || Tunes.serial != TunePlaying))
	{
		Tune->Stop();
		Tune = nullptr;
	}
	if (Tunes.tune >= 0 && Tunes.serial != TunePlaying)
	{
		TunePlaying = Tunes.serial;
		FString Name = UTF8_TO_TCHAR(board::Music::piece(Tunes.tune).file);
		Name[0] = FChar::ToUpper(Name[0]);
		const FString Package = TEXT("/Game/SoundPicked/") + Name;
		if (FPackageName::DoesPackageExist(Package)) // there are none in a copy of the public repository
		{
			if (USoundBase* Made = LoadLoop(TSoftObjectPtr<USoundBase>(FSoftObjectPath(Package + TEXT(".") + Name))))
			{
				Tune = UGameplayStatics::SpawnSound2D(this, Made, 0.0f, 1.0f, 0.0f, nullptr, false, false);
			}
		}
	}
	if (Tune)
	{
		Tune->SetVolumeMultiplier(static_cast<float>(Tunes.level * board::Music::gain) * GetDefault<URideSound>()->Tunes * GetVolume() * (1.0f - 0.5f * MakesRoom));
	}
}

void URideSoundPlayer::PlayAround(const board::State& State, bool bInMenu, double DeltaSeconds)
{
	if (!Around)
	{
		return;
	}
	const float Volume = GetVolume() * (1.0f - 0.65f * MakesRoom);
	Around->setLight(Scenery->GetDaylight());
	Around->update(State, Feel, Scenery->GetLiftSeconds(), bInMenu, DeltaSeconds);
	if (Answers)
	{
		Answers->Follow(Around->space);
	}
	static_assert(board::Ears::Breeze == int(board::Ambience::Breeze) && board::Ears::Pines == int(board::Ambience::Pines) && board::Ears::Lift == int(board::Ambience::Lift) && board::Ears::Quake == int(board::Ambience::Quake) && board::Ears::Hum == int(board::Ambience::Hum), "a channel for each bed");
	double Riders = 0.0;
	for (const board::Ambience::Passing& Rider : Around->passing)
	{
		Riders = FMath::Max(Riders, Rider.loud);
	}
	for (int32 Index = 0; Index < board::Ambience::BedCount; ++Index)
	{
		Listener.hear(Index, Around->level[Index]);
	}
	Listener.hear(board::Ears::Others, Riders);
	Listener.hear(board::Ears::Engines, FMath::Max(Around->engines.loud, Around->treads.loud));
	Listener.update(DeltaSeconds);
	for (int32 Index = 0; Index < Beds.Num(); ++Index)
	{
		if (UAudioComponent* Bed = Beds[Index])
		{
			Bed->SetVolumeMultiplier(static_cast<float>(Around->level[Index] * board::Ambience::gain(static_cast<board::Ambience::Bed>(Index)) * Listener.gain(Index)) * Volume);
			Bed->SetLowPassFilterEnabled(true);
			Bed->SetLowPassFilterFrequency(static_cast<float>(Around->cutoff));
			if (Index == board::Ambience::Lift)
			{
				Bed->SetWorldLocation(Beside(Around->liftPan));
			}
		}
	}
	for (int32 Index = 0; Index < Passers.Num(); ++Index)
	{
		if (UAudioComponent* Loop = Passers[Index])
		{
			const int32 Cat = Index - board::Ambience::passers; // below 0 is a rider
			const board::Ambience::Passing& Rider = Cat < 0 ? Around->passing[Index] : Cat == 0 ? Around->engines : Around->treads;
			const double Gain = Cat < 0 ? board::Ambience::passingGain : Cat == 0 ? board::Ambience::engineGain : board::Ambience::treadGain;
			Loop->SetVolumeMultiplier(static_cast<float>(Rider.loud * Gain * Listener.gain(Cat < 0 ? board::Ears::Others : board::Ears::Engines)) * Volume);
			Loop->SetPitchMultiplier(static_cast<float>(Rider.pitch));
			Loop->SetLowPassFilterFrequency(static_cast<float>(Rider.cutoff));
			Loop->SetWorldLocation(Beside(Rider.pan));
		}
	}
	for (const board::Ambience::Heard& Heard : Around->heard)
	{
		const float Loud = static_cast<float>(Heard.loud * board::Ambience::gain(Heard.what)) * Volume;
		const int32 Channel = Heard.what == board::Ambience::Boom ? board::Ears::Quake : Heard.what == board::Ambience::Tumbled || Heard.what == board::Ambience::Thumped ? board::Ears::Others
			: Heard.what == board::Ambience::Clack ? board::Ears::Lift : board::Ears::Breeze;
		if (Voices[Heard.what] && Loud > 0.0f && Listener.owns(Channel))
		{
			UAudioComponent* Voice = UGameplayStatics::SpawnSoundAtLocation(this, Voices[Heard.what], Beside(Heard.pan), FRotator::ZeroRotator, Loud, static_cast<float>(Heard.pitch), 0.0f, Sideways);
			if (Voice)
			{
				Voice->SetLowPassFilterEnabled(true);
				Voice->SetLowPassFilterFrequency(static_cast<float>(Around->cutoff));
				SendToSpace(Voice, board::Space::sendOther);
			}
		}
	}
	Around->heard.clear();
}
