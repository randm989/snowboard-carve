// What a split screen asks of Windows: memory that both copies of the game see, their windows and Xbox controllers.
// Nothing of Unreal is in here, so that any Windows compiler can check it (.github/windows-compile.ps1).
#pragma once
#include <cstdint>
#include <cstddef>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <xinput.h>
#include <cstdio>
#undef near // windows.h makes these words vanish from every file compiled after this one
#undef far

namespace pairwindows
{
	/** Memory by a name, gone once both copies have let go of it. Fresh memory is all zeros. */
	class Memory
	{
	public:
		Memory() = default;
		Memory(const Memory&) = delete;
		Memory& operator=(const Memory&) = delete;
		~Memory() { close(); }

		/** Named after the first copy's process. */
		void* open(uint32_t Process, size_t Size, bool bMake)
		{
			close();
			wchar_t Name[64];
			swprintf(Name, 64, L"Local\\Heelside.%u", static_cast<unsigned>(Process));
			File = bMake ? CreateFileMappingW(INVALID_HANDLE_VALUE, nullptr, PAGE_READWRITE, 0, static_cast<DWORD>(Size), Name) : OpenFileMappingW(FILE_MAP_ALL_ACCESS, FALSE, Name);
			View = File ? MapViewOfFile(File, FILE_MAP_ALL_ACCESS, 0, 0, Size) : nullptr;
			if (!View)
			{
				close();
			}
			return View;
		}
		void close()
		{
			if (View)
			{
				UnmapViewOfFile(View);
			}
			if (File)
			{
				CloseHandle(File);
			}
			View = nullptr;
			File = nullptr;
		}

	private:
		HANDLE File = nullptr;
		void* View = nullptr;
	};

	inline HWND windowOf(uint64_t Number) { return reinterpret_cast<HWND>(static_cast<uintptr_t>(Number)); }
	inline uint64_t numberOf(HWND Window) { return static_cast<uint64_t>(reinterpret_cast<uintptr_t>(Window)); }

	inline bool isInFront(uint64_t Window) { return Window != 0 && GetForegroundWindow() == windowOf(Window); }
	/** Only the copy that is in front can hand that on. */
	inline void bringToFront(uint64_t Window) { SetForegroundWindow(windowOf(Window)); }
	/** While one copy starts, its window must not take the keyboard from the other. */
	inline void keepInFront(bool bKeep) { LockSetForegroundWindow(bKeep ? LSFW_LOCK : LSFW_UNLOCK); }

	/** How a window was, to put it back. */
	struct Was
	{
		LONG_PTR Style = 0;
		RECT At = {};
		bool bKept = false;
	};

	/** What the picture takes up on the desktop now, without the frame. */
	inline bool pictureOf(uint64_t Window, int& X, int& Y, int& Wide, int& Tall)
	{
		RECT Inner = {};
		POINT Corner = {};
		if (!GetClientRect(windowOf(Window), &Inner) || !ClientToScreen(windowOf(Window), &Corner) || Inner.right < 2 || Inner.bottom < 2)
		{
			return false;
		}
		X = Corner.x;
		Y = Corner.y;
		Wide = Inner.right;
		Tall = Inner.bottom;
		return true;
	}

	/** Without a frame and exactly there, above other windows or not. Cheap when it already is. */
	inline void lay(uint64_t Number, int X, int Y, int Wide, int Tall, bool bAbove, Was* Before)
	{
		const HWND Window = windowOf(Number);
		if (!Number || IsIconic(Window))
		{
			return; // the player has put it away
		}
		const LONG_PTR Style = GetWindowLongPtrW(Window, GWL_STYLE);
		RECT At = {};
		GetWindowRect(Window, &At);
		if (Before && !Before->bKept)
		{
			Before->Style = Style;
			Before->At = At;
			Before->bKept = true;
		}
		constexpr LONG_PTR Frame = WS_CAPTION | WS_THICKFRAME | WS_BORDER | WS_DLGFRAME;
		const bool bFramed = (Style & Frame) != 0;
		const bool bThere = At.left == X && At.top == Y && At.right - At.left == Wide && At.bottom - At.top == Tall;
		const bool bIsAbove = (GetWindowLongPtrW(Window, GWL_EXSTYLE) & WS_EX_TOPMOST) != 0;
		if (!bFramed && bThere && bIsAbove == bAbove)
		{
			return;
		}
		if (bFramed)
		{
			SetWindowLongPtrW(Window, GWL_STYLE, Style & ~Frame);
		}
		SetWindowPos(Window, bAbove ? HWND_TOPMOST : HWND_NOTOPMOST, X, Y, Wide, Tall, SWP_NOACTIVATE | SWP_FRAMECHANGED | SWP_SHOWWINDOW);
	}

	inline void putAbove(uint64_t Window, bool bAbove) { SetWindowPos(windowOf(Window), bAbove ? HWND_TOPMOST : HWND_NOTOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE); }

	inline void putBack(uint64_t Number, Was& Before)
	{
		if (Before.bKept)
		{
			SetWindowLongPtrW(windowOf(Number), GWL_STYLE, Before.Style);
			SetWindowPos(windowOf(Number), HWND_NOTOPMOST, Before.At.left, Before.At.top, Before.At.right - Before.At.left, Before.At.bottom - Before.At.top, SWP_FRAMECHANGED | SWP_SHOWWINDOW);
			Before = Was();
		}
	}

	/** Another number once something was plugged in or out. Quick, unlike looking for controllers, which can hold up a whole picture. */
	inline uint64_t plugged()
	{
		RAWINPUTDEVICELIST List[128];
		UINT Room = 128;
		const UINT Count = GetRawInputDeviceList(List, &Room, sizeof(RAWINPUTDEVICELIST));
		uint64_t Sum = 1469598103934665603ull;
		for (UINT Index = 0; Count != static_cast<UINT>(-1) && Index < Count; ++Index)
		{
			Sum = (Sum ^ static_cast<uint64_t>(reinterpret_cast<uintptr_t>(List[Index].hDevice))) * 1099511628211ull;
		}
		return Sum;
	}
	/** When to look for controllers again: soon after something changed, else only now and then. Asked at most every 2 s. */
	class Lookout
	{
	public:
		bool due(double Now)
		{
			if (Now - Asked < 2.0)
			{
				return false;
			}
			Asked = Now;
			const uint64_t Is = plugged();
			// Twice after a change, as a controller may take a moment before it answers.
			Again = Is != Was ? 2 : Again;
			Was = Is;
			if (Again <= 0 && Now - Looked < 30.0)
			{
				return false;
			}
			--Again;
			Looked = Now;
			return true;
		}

	private:
		double Asked = -100.0, Looked = -100.0;
		uint64_t Was = 0;
		int Again = 0;
	};

	/** An Xbox controller, or anything that says it is one. Sticks as Windows gives them, -1..1 with up positive. */
	struct Pad
	{
		double LeftX = 0, LeftY = 0, RightX = 0, RightY = 0, LeftTrigger = 0, RightTrigger = 0;
		uint32_t Buttons = 0; // XINPUT_GAMEPAD_A and so on
	};
	inline bool readPad(int Number, Pad& Out)
	{
		XINPUT_STATE State = {};
		if (Number < 0 || Number >= XUSER_MAX_COUNT || XInputGetState(static_cast<DWORD>(Number), &State) != ERROR_SUCCESS)
		{
			return false;
		}
		const XINPUT_GAMEPAD& Now = State.Gamepad;
		const auto Stick = [](SHORT V) { return V < 0 ? V / 32768.0 : V / 32767.0; };
		Out.LeftX = Stick(Now.sThumbLX);
		Out.LeftY = Stick(Now.sThumbLY);
		Out.RightX = Stick(Now.sThumbRX);
		Out.RightY = Stick(Now.sThumbRY);
		Out.LeftTrigger = Now.bLeftTrigger / 255.0;
		Out.RightTrigger = Now.bRightTrigger / 255.0;
		Out.Buttons = Now.wButtons;
		return true;
	}
	inline void shakePad(int Number, double Heavy, double Light)
	{
		const auto Motor = [](double V) { return static_cast<WORD>((V < 0 ? 0 : V > 1 ? 1 : V) * 65535.0); };
		XINPUT_VIBRATION Shake = {Motor(Heavy), Motor(Light)};
		XInputSetState(static_cast<DWORD>(Number), &Shake);
	}
}
#endif
