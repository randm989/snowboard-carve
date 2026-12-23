#include "OpeningFilm.h"

#include "GameFramework/Actor.h"
#include "MediaPlayer.h"
#include "MediaSoundComponent.h"
#include "MediaTexture.h"
#include "Misc/Paths.h"
#include "TextureResource.h"

bool UOpeningFilm::Start()
{
	const FString File = FPaths::ConvertRelativePathToFull(FPaths::ProjectContentDir() / TEXT("Movies/Opening.mp4"));
	if (!FPaths::FileExists(File))
	{
		UE_LOG(LogTemp, Log, TEXT("No opening film at %s"), *File);
		return false;
	}
	Player = NewObject<UMediaPlayer>(this);
	Player->PlayOnOpen = true;
	Player->SetLooping(false);

	Picture = NewObject<UMediaTexture>(this);
	Picture->SetMediaPlayer(Player);
	Picture->UpdateResource();

	Voice = NewObject<UMediaSoundComponent>(GetOwner());
	Voice->SetMediaPlayer(Player);
	Voice->bAllowSpatialization = false;
	Voice->RegisterComponent();
	Voice->Start();

	if (!Player->OpenFile(File))
	{
		UE_LOG(LogTemp, Error, TEXT("Could not open %s"), *File);
		PutAway();
		return false;
	}
	return true;
}

void UOpeningFilm::PutAway()
{
	if (Player)
	{
		Player->Close();
	}
	if (Voice)
	{
		Voice->Stop();
		Voice->DestroyComponent();
	}
	Player = nullptr;
	Picture = nullptr;
	Voice = nullptr;
}

double UOpeningFilm::GetSecondsLeft() const
{
	if (!Player || !Player->IsPlaying())
	{
		return -1.0;
	}
	const double Now = Player->GetTime().GetTotalSeconds(), Whole = Player->GetDuration().GetTotalSeconds();
	return Now > 0.0 && Whole > 0.0 ? FMath::Max(0.0, Whole - Now) : -1.0;
}

void UOpeningFilm::SetVolume(float Volume)
{
	if (Voice)
	{
		Voice->SetVolumeMultiplier(Volume);
	}
}

const FTexture* UOpeningFilm::GetPicture(double& OutAspect) const
{
	if (!Player || !Picture || Player->GetTime() <= FTimespan::Zero() || Picture->GetWidth() < 16 || Picture->GetHeight() < 16)
	{
		return nullptr;
	}
	OutAspect = static_cast<double>(Picture->GetWidth()) / Picture->GetHeight();
	return Picture->GetResource();
}
