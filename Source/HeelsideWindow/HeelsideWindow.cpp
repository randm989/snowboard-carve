#include "CoreMinimal.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "Modules/ModuleManager.h"

#define WINDOW_IS_UNREALS (PLATFORM_WINDOWS && WITH_EDITOR) // a packaged game has the icon in its program

#if WINDOW_IS_UNREALS
#include "Windows/AllowWindowsPlatformTypes.h"
#include <windows.h>
#include <shellapi.h>
#include <shlobj.h>
#include <propsys.h>
#include "Windows/HideWindowsPlatformTypes.h"

namespace
{
	HHOOK Hook = nullptr;

	/** The program is UnrealEditor.exe, so Windows would show Unreal's icon and group the game with the editor. */
	void ShowAsOurs(HWND Window)
	{
		const FString Icon = FPaths::ConvertRelativePathToFull(FPaths::ProjectDir() / TEXT("Build/Windows/Application.ico"));
		if (!FPaths::FileExists(Icon))
		{
			return;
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
			Set(4, TEXT("Heelside")); // RelaunchDisplayNameResource
		}
		Set(5, TEXT("Heelside.Game")); // ID, as in Launch/Heelside.cs
		Store->Commit();
		Store->Release();
	}

	/** Sees each message that a window of this thread has just handled. */
	LRESULT CALLBACK WindowMade(int Code, WPARAM First, LPARAM Second)
	{
		const CWPRETSTRUCT* Message = reinterpret_cast<const CWPRETSTRUCT*>(Second);
		if (Code == HC_ACTION && Hook && Message->message == WM_CREATE)
		{
			TCHAR Kind[32] = {};
			GetClassNameW(Message->hwnd, Kind, UE_ARRAY_COUNT(Kind));
			if (FCString::Strcmp(Kind, TEXT("UnrealWindow")) == 0) // the first of these is the game's
			{
				UnhookWindowsHookEx(Hook);
				Hook = nullptr;
				ShowAsOurs(Message->hwnd);
			}
		}
		return CallNextHookEx(nullptr, Code, First, Second);
	}
}
#endif

class FHeelsideWindowModule : public IModuleInterface
{
public:
	virtual void StartupModule() override
	{
#if WINDOW_IS_UNREALS
		// Unreal makes the window seconds before it loads the game, and offers nothing to be told of it.
		if (FParse::Param(FCommandLine::Get(), TEXT("game")))
		{
			Hook = SetWindowsHookExW(WH_CALLWNDPROCRET, WindowMade, nullptr, GetCurrentThreadId());
		}
#endif
	}

	virtual void ShutdownModule() override
	{
#if WINDOW_IS_UNREALS
		if (Hook)
		{
			UnhookWindowsHookEx(Hook);
			Hook = nullptr;
		}
#endif
	}
};

IMPLEMENT_MODULE(FHeelsideWindowModule, HeelsideWindow);
