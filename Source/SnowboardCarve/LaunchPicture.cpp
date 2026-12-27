#include "LaunchPicture.h"

#include "Engine/GameEngine.h"
#include "Engine/GameViewportClient.h"
#include "GameUi.h"
#include "HAL/PlatformMisc.h"
#include "Widgets/SWindow.h"

#if PLATFORM_WINDOWS
#include "Windows/AllowWindowsPlatformTypes.h"
#include <windows.h>
#include "Windows/HideWindowsPlatformTypes.h"
#undef near // windows.h makes these words vanish from every file compiled after this one
#undef far

namespace
{
	/** The event whose name Launch/Heelside.cs has put in an environment variable, or null once that program has closed it. */
	HANDLE OpenNamed(const TCHAR* Variable)
	{
		const FString Name = FPlatformMisc::GetEnvironmentVariable(Variable);
		return Name.IsEmpty() ? nullptr : OpenEventW(EVENT_MODIFY_STATE, false, *Name);
	}

	void SetNamed(const TCHAR* Variable)
	{
		if (const HANDLE Event = OpenNamed(Variable))
		{
			SetEvent(Event);
			CloseHandle(Event);
		}
	}
}
#endif

void LaunchPicture::NameWindow()
{
	UGameViewportClient::OnViewportCreated().AddLambda([]
	{
		// The viewport is put into the window later, so the viewport's own GetWindow() finds none yet.
		const UGameEngine* Game = Cast<UGameEngine>(GEngine);
		const TSharedPtr<SWindow> Window = Game ? Game->GameViewportWindow.Pin() : nullptr;
		if (Window)
		{
			Window->SetTitle(FText::FromString(UTF8_TO_TCHAR(ui::gameName)));
		}
	});
}

void LaunchPicture::PutAway()
{
#if PLATFORM_WINDOWS
	SetNamed(TEXT("HEELSIDE_PICTURE"));
#endif
}

bool LaunchPicture::HasFilm()
{
#if PLATFORM_WINDOWS
	if (const HANDLE Event = OpenNamed(TEXT("HEELSIDE_FILM")))
	{
		CloseHandle(Event);
		return true;
	}
#endif
	return false;
}

void LaunchPicture::SkipFilm()
{
#if PLATFORM_WINDOWS
	SetNamed(TEXT("HEELSIDE_FILM"));
#endif
}
