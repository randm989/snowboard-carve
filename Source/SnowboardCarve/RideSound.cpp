#include "RideSound.h"

#include "Components/AudioComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundWave.h"

namespace
{
	// Balances the loops against each other, as on the browser page.
	constexpr float Gains[board::SoundFeel::LoopCount] = {0.9f, 1.2f, 1.2f, 1.0f, 1.0f, 1.0f, 0.35f};
}

void URideSoundPlayer::BeginPlay()
{
	Super::BeginPlay();
	const URideSound* Set = GetDefault<URideSound>();
	const TSoftObjectPtr<USoundBase>* Chosen[] = {&Set->Glide, &Set->Hold, &Set->Scrub, &Set->Slipping, &Set->Biting, &Set->Hard, &Set->Wind};
	static_assert(UE_ARRAY_COUNT(Chosen) == board::SoundFeel::LoopCount, "one sound for each loop");
	for (const TSoftObjectPtr<USoundBase>* Sound : Chosen)
	{
		UAudioComponent* Loop = nullptr;
		if (USoundBase* Made = Sound->LoadSynchronous())
		{
			Made->VirtualizationMode = EVirtualizationMode::PlayWhenSilent; // or it would stop at zero volume
			if (USoundWave* Wave = Cast<USoundWave>(Made))
			{
				Wave->bLooping = true;
			}
			Loop = UGameplayStatics::CreateSound2D(this, Made, 0.0f, 1.0f, 0.0f, nullptr, false, false);
		}
		if (Loop)
		{
			Loop->Play();
		}
		Loops.Add(Loop);
	}
	Hits = {Set->Caught.LoadSynchronous(), Set->Landed.LoadSynchronous(), Set->Fell.LoadSynchronous()};
}

void URideSoundPlayer::Reset()
{
	Feel.reset();
	Caught = Landed = Fell = 0.0;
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

void URideSoundPlayer::Step(const board::State& State, const board::Surface& Under, double DeltaSeconds)
{
	Feel.update(State, Under, DeltaSeconds);
	Caught = FMath::Max(Caught, Feel.caught);
	Landed = FMath::Max(Landed, Feel.landed);
	Fell = FMath::Max(Fell, Feel.fell);
}

void URideSoundPlayer::Play()
{
	const float Volume = bMuted ? 0.0f : GetDefault<URideSound>()->Volume * Loudness;
	for (int32 Index = 0; Index < Loops.Num(); ++Index)
	{
		if (UAudioComponent* Loop = Loops[Index])
		{
			Loop->SetVolumeMultiplier(static_cast<float>(Feel.level[Index]) * Gains[Index] * Volume);
			Loop->SetPitchMultiplier(Index == board::SoundFeel::Wind ? 1.0f : static_cast<float>(Feel.pitch));
		}
	}
	if (bMuted)
	{
		EndHits();
	}
	Ringing.RemoveAll([](const TWeakObjectPtr<UAudioComponent>& Hit) { return !Hit.IsValid(); });
	const double Sizes[] = {Caught, Landed, Fell};
	for (int32 Index = 0; Index < Hits.Num(); ++Index)
	{
		if (Hits[Index] && Sizes[Index] > 0.0 && Volume > 0.0f)
		{
			Ringing.Add(UGameplayStatics::SpawnSound2D(this, Hits[Index], static_cast<float>(Sizes[Index]) * Volume));
		}
	}
	Caught = Landed = Fell = 0.0;
}
