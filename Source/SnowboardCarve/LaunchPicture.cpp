#include "LaunchPicture.h"

#include "Engine/GameEngine.h"
#include "Engine/GameViewportClient.h"
#include "GameUi.h"
#include "GenericPlatform/GenericWindow.h"
#include "HAL/PlatformMisc.h"
#include "Misc/Paths.h"
#include "Widgets/SWindow.h"

#if PLATFORM_WINDOWS
#include "Windows/AllowWindowsPlatformTypes.h"
#include <windows.h>
#include <shellapi.h>
#include <shlobj.h>
#include <propsys.h>
#include "Windows/HideWindowsPlatformTypes.h"
#undef near // windows.h makes these words vanish from every file compiled after this one
#undef far

namespace
{
	/** The program is UnrealEditor.exe, so Windows would show Unreal's icon and group the game with the editor. */
	void ShowAsOurs(HWND Window)
	{
		const FString Icon = FPaths::ConvertRelativePathToFull(FPaths::ProjectDir() / TEXT("Build/Windows/Application.ico"));
		if (!FPaths::FileExists(Icon))
		{
			return; // a packaged game has the icon in its program
		}
		for (const int32 Kind : { ICON_BIG, ICON_SMALL })
		{
			const int32 Size = GetSystemMetricsForDpi(Kind == ICON_BIG ? SM_CXICON : SM_CXSMICON, GetDpiForWindow(Window));
			if (const HANDLE Image = LoadImageW(nullptr, *Icon, IMAGE_ICON, Size, Size, LR_LOADFROMFILE))
			{
				SendMessageW(Window, WM_SETICON, Kind, reinterpret_cast<LPARAM>(Image));
			}
		}

		// Its own button in the taskbar, shared with the picture's. If it is pinned there, it starts Heelside.exe.
		IPropertyStore* Store = nullptr;
		if (FAILED(SHGetPropertyStoreForWindow(Window, IID_PPV_ARGS(&Store))))
		{
			return;
		}
		const auto Set = [Store](DWORD Number, const FString& Value)
		{
			// The System.AppUserModel properties.
			const PROPERTYKEY Key = { { 0x9F4C2855, 0x9F79, 0x4B39, { 0xA8, 0xD0, 0xE1, 0xD4, 0x2D, 0xE1, 0xD5, 0xF3 } }, Number };
			PROPVARIANT Text = {};
			Text.vt = VT_LPWSTR;
			Text.pwszVal = const_cast<LPWSTR>(*Value); // copied by SetValue
			Store->SetValue(Key, Text);
		};
		FString Starter = FPaths::ConvertRelativePathToFull(FPaths::ProjectDir() / TEXT("Heelside.exe"));
		if (FPaths::FileExists(Starter))
		{
			FPaths::MakePlatformFilename(Starter);
			Set(2, TEXT("\"") + Starter + TEXT("\"")); // RelaunchCommand
			Set(3, Starter + TEXT(",0")); // RelaunchIconResource
			Set(4, UTF8_TO_TCHAR(ui::gameName)); // RelaunchDisplayNameResource
		}
		Set(5, TEXT("Heelside.Game")); // ID, as in Launch/Heelside.cs
		Store->Commit();
		Store->Release();
	}
}
#endif

void LaunchPicture::DressWindow()
{
	UGameViewportClient::OnViewportCreated().AddLambda([]
	{
		// The viewport is put into the window later, so the viewport's own GetWindow() finds none yet.
		const UGameEngine* Game = Cast<UGameEngine>(GEngine);
		const TSharedPtr<SWindow> Window = Game ? Game->GameViewportWindow.Pin() : nullptr;
		if (!Window)
		{
			return;
		}
		Window->SetTitle(FText::FromString(UTF8_TO_TCHAR(ui::gameName)));
#if PLATFORM_WINDOWS
		if (const TSharedPtr<FGenericWindow> Native = Window->GetNativeWindow())
		{
			ShowAsOurs(static_cast<HWND>(Native->GetOSWindowHandle()));
		}
#endif
	});
}

void LaunchPicture::PutAway()
{
#if PLATFORM_WINDOWS
	const FString Name = FPlatformMisc::GetEnvironmentVariable(TEXT("HEELSIDE_PICTURE"));
	if (Name.IsEmpty())
	{
		return;
	}
	if (const HANDLE Shown = OpenEventW(EVENT_MODIFY_STATE, false, *Name))
	{
		SetEvent(Shown);
		CloseHandle(Shown);
	}
#endif
}
