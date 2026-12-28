#include "DualSensePad.h"

#if PLATFORM_WINDOWS

#include "Windows/AllowWindowsPlatformTypes.h"
#include <windows.h>
#include <cfgmgr32.h>
#include <hidsdi.h>
#include "PairWindows.h"
#include "Windows/HideWindowsPlatformTypes.h"
#undef near // windows.h makes these words vanish from every file compiled after this one
#undef far

/** Reads and writes run in the background, so the game never waits for the controller. */
struct FDualSensePad::FDevice
{
	HANDLE File = INVALID_HANDLE_VALUE;
	OVERLAPPED Reading = {}, Writing = {};
	uint8 In[dualsense::inputSize] = {}, Out[dualsense::outputSize] = {};
	bool bReading = false, bWriting = false;
	const bool bOlder; // a PS4 controller

	FDevice(HANDLE InFile, bool bInOlder) : File(InFile), bOlder(bInOlder)
	{
		Reading.hEvent = CreateEventW(nullptr, 1, 0, nullptr);
		Writing.hEvent = CreateEventW(nullptr, 1, 0, nullptr);
	}

	~FDevice()
	{
		CancelIoEx(File, nullptr);
		DWORD Count = 0;
		if (bReading)
		{
			GetOverlappedResult(File, &Reading, &Count, 1); // the buffers must outlive the transfers
		}
		if (bWriting)
		{
			GetOverlappedResult(File, &Writing, &Count, 1);
		}
		CloseHandle(Reading.hEvent);
		CloseHandle(Writing.hEvent);
		CloseHandle(File);
	}

	bool StartRead()
	{
		bReading = ReadFile(File, In, sizeof(In), nullptr, &Reading) || GetLastError() == ERROR_IO_PENDING;
		return bReading;
	}

	/** False once the controller is gone. */
	template <class FTake> bool ReadAll(FTake&& Take)
	{
		for (int32 Index = 0; Index < 64; ++Index)
		{
			DWORD Count = 0;
			if (!GetOverlappedResult(File, &Reading, &Count, 0))
			{
				if (GetLastError() == ERROR_IO_INCOMPLETE)
				{
					return true;
				}
				bReading = false;
				return false;
			}
			Take(In, static_cast<int32>(Count));
			if (!StartRead())
			{
				return false;
			}
		}
		return true;
	}

	/** Skipped while the last write is still going; the caller sends the newest state every frame. */
	void Write(const uint8* Report)
	{
		DWORD Count = 0;
		if (bWriting && !GetOverlappedResult(File, &Writing, &Count, 0) && GetLastError() == ERROR_IO_INCOMPLETE)
		{
			return;
		}
		bWriting = false;
		if (FMemory::Memcmp(Out, Report, sizeof(Out)) != 0)
		{
			FMemory::Memcpy(Out, Report, sizeof(Out));
			bWriting = WriteFile(File, Out, static_cast<DWORD>(bOlder ? dualsense::olderOutputSize : dualsense::outputSize), nullptr, &Writing) || GetLastError() == ERROR_IO_PENDING;
		}
	}

	/** The one with this number, or with less than 0 the first. Skipped counts those before it. */
	static HANDLE Open(int32 Number, bool& bIsOlder, int32& Skipped)
	{
		Skipped = 0;
		GUID Hid;
		HidD_GetHidGuid(&Hid);
		ULONG Length = 0;
		if (CM_Get_Device_Interface_List_SizeW(&Length, &Hid, nullptr, CM_GET_DEVICE_INTERFACE_LIST_PRESENT) != CR_SUCCESS || Length < 2)
		{
			return INVALID_HANDLE_VALUE;
		}
		TArray<WCHAR> Paths; // one after another, with an empty one at the end
		Paths.SetNumZeroed(Length);
		if (CM_Get_Device_Interface_ListW(&Hid, nullptr, Paths.GetData(), Length, CM_GET_DEVICE_INTERFACE_LIST_PRESENT) != CR_SUCCESS)
		{
			return INVALID_HANDLE_VALUE;
		}
		for (const WCHAR* Path = Paths.GetData(); *Path; Path += wcslen(Path) + 1)
		{
			if (!FCString::Stristr(Path, TEXT("vid_054c")))
			{
				continue; // opening every device in turn could stall a frame; the path names its maker, here Sony
			}
			const HANDLE File = CreateFileW(Path, GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, FILE_FLAG_OVERLAPPED, nullptr);
			if (File == INVALID_HANDLE_VALUE)
			{
				continue;
			}
			if (IsPad(File, Path, bIsOlder) && (Number < 0 || Skipped++ == Number))
			{
				return File;
			}
			CloseHandle(File);
		}
		return INVALID_HANDLE_VALUE;
	}

	/** Once Steam runs in this game, Windows answers nothing about a controller any more, though it still reads. Then its path has to do. */
	static bool IsPad(HANDLE File, const WCHAR* Path, bool& bIsOlder)
	{
		HIDD_ATTRIBUTES Who = {};
		Who.Size = sizeof(Who);
		const bool bAnswers = HidD_GetAttributes(File, &Who) != 0;
		if (!bAnswers)
		{
			const WCHAR* Product = FCString::Stristr(Path, TEXT("vid_054c&pid_")); // written like this for one on a cable
			Who.VendorID = Product ? dualsense::vendor : 0;
			Who.ProductID = Product ? static_cast<USHORT>(FCString::Strtoi(Product + 13, nullptr, 16)) : 0;
		}
		if (Who.VendorID != dualsense::vendor)
		{
			return false;
		}
		bIsOlder = Who.ProductID == dualsense::olderProducts[0] || Who.ProductID == dualsense::olderProducts[1];
		if (!bIsOlder && Who.ProductID != dualsense::products[0] && Who.ProductID != dualsense::products[1])
		{
			return false;
		}
		if (!bAnswers)
		{
			return true;
		}
		PHIDP_PREPARSED_DATA Data = nullptr;
		if (!HidD_GetPreparsedData(File, &Data))
		{
			return false;
		}
		HIDP_CAPS Caps = {};
		const bool bRead = HidP_GetCaps(Data, &Caps) == HIDP_STATUS_SUCCESS;
		HidD_FreePreparsedData(Data);
		return bRead && Caps.InputReportByteLength == dualsense::inputSize && Caps.OutputReportByteLength == (bIsOlder ? dualsense::olderOutputSize : dualsense::outputSize); // on a cable
	}
};

/** The controller answers whoever asks, so leave it alone while another window is in front. */
bool FDualSensePad::IsGameInFront() const
{
	DWORD Process = 0;
	GetWindowThreadProcessId(GetForegroundWindow(), &Process);
	return Process == GetCurrentProcessId() || pairwindows::isInFront(Beside);
}

TArray<int32> FDualSensePad::List()
{
	TArray<int32> All;
	bool bOlder = false;
	int32 Count = 0;
	FDevice::Open(MAX_int32, bOlder, Count); // finds none, but counts them
	for (int32 Index = 0; Index < FMath::Min(Count, Xbox); ++Index)
	{
		All.Add(Index);
	}
	pairwindows::Pad Any;
	for (int32 Index = 0; Index < XUSER_MAX_COUNT; ++Index)
	{
		if (pairwindows::readPad(Index, Any))
		{
			All.Add(Xbox + Index);
		}
	}
	return All;
}

bool FDualSensePad::IsLookDue(double DeltaSeconds)
{
	static pairwindows::Lookout Lookout;
	const bool bJustChosen = Wait == 0.0;
	Wait -= DeltaSeconds;
	if (Wait > 0.0)
	{
		return false;
	}
	Wait = 2.0;
	const bool bDue = Lookout.due(FPlatformTime::Seconds());
	return bDue || bJustChosen;
}

void FDualSensePad::ReadXbox(double DeltaSeconds)
{
	pairwindows::Pad Now;
	if (!bXbox && !IsLookDue(DeltaSeconds))
	{
		return; // asking after one that is not there takes Windows long
	}
	const uint32 Before = Pad.buttons;
	Pad = dualsense::Pad();
	bXbox = pairwindows::readPad(Which - Xbox, Now);
	if (!bXbox)
	{
		return;
	}
	if (!IsGameInFront())
	{
		return;
	}
	Pad.leftX = Now.LeftX;
	Pad.leftY = -Now.LeftY; // down is positive there
	Pad.rightX = Now.RightX;
	Pad.rightY = -Now.RightY;
	Pad.l2 = Now.LeftTrigger;
	Pad.r2 = Now.RightTrigger;
	constexpr uint32 Same[][2] = {{XINPUT_GAMEPAD_A, dualsense::Cross}, {XINPUT_GAMEPAD_B, dualsense::Circle}, {XINPUT_GAMEPAD_X, dualsense::Square}, {XINPUT_GAMEPAD_Y, dualsense::Triangle},
		{XINPUT_GAMEPAD_DPAD_UP, dualsense::Up}, {XINPUT_GAMEPAD_DPAD_DOWN, dualsense::Down}, {XINPUT_GAMEPAD_DPAD_LEFT, dualsense::Left}, {XINPUT_GAMEPAD_DPAD_RIGHT, dualsense::Right}, {XINPUT_GAMEPAD_START, dualsense::Options}, {XINPUT_GAMEPAD_BACK, dualsense::Create},
		{XINPUT_GAMEPAD_LEFT_SHOULDER, dualsense::L1}, {XINPUT_GAMEPAD_RIGHT_SHOULDER, dualsense::R1}};
	for (const auto& Each : Same)
	{
		Pad.buttons |= Now.Buttons & Each[0] ? Each[1] : 0u;
	}
	Pressed = Pad.buttons & ~Before;
}

void FDualSensePad::Read(double DeltaSeconds)
{
	Pressed = 0;
	if (Which >= Xbox)
	{
		ReadXbox(DeltaSeconds);
		return;
	}
	if (Which < 0 && Which != First)
	{
		return;
	}
	if (!Device)
	{
		if (!IsLookDue(DeltaSeconds))
		{
			return;
		}
		bool bOlder = false;
		int32 Skipped = 0;
		const HANDLE File = FDevice::Open(Which, bOlder, Skipped);
		if (File == INVALID_HANDLE_VALUE)
		{
			return;
		}
		Device = MakeUnique<FDevice>(File, bOlder);
		if (!Device->StartRead())
		{
			Device.Reset();
			return;
		}
		UE_LOG(LogTemp, Display, TEXT("%s controller connected"), bOlder ? TEXT("PS4") : TEXT("PS5"));
	}
	const bool bThere = Device->ReadAll([this](const uint8* Report, int32 Size)
	{
		const uint32 Before = Pad.buttons;
		if (dualsense::read(Report, Size, Pad, Device->bOlder))
		{
			Pressed |= Pad.buttons & ~Before;
		}
	});
	if (!bThere)
	{
		UE_LOG(LogTemp, Display, TEXT("PlayStation controller disconnected"));
		Device.Reset();
	}
	if (!bThere || !IsGameInFront())
	{
		Pad = dualsense::Pad();
		Pressed = 0;
	}
}

void FDualSensePad::Send(const board::TriggerForce& Left, const board::TriggerForce& Right, double Heavy, double Light)
{
	if (bXbox)
	{
		const bool bFront = IsGameInFront();
		const double Hard = bFront ? Heavy + 2.0 * Light : 0.0;
		if (Hard != Shaken) // each time takes Windows a moment
		{
			Shaken = Hard;
			pairwindows::shakePad(Which - Xbox, bFront ? Heavy : 0.0, bFront ? Light : 0.0);
		}
	}
	if (Device)
	{
		uint8 Report[dualsense::outputSize] = {};
		const bool bFront = IsGameInFront();
		if (Device->bOlder)
		{
			dualsense::writeOlder(bFront ? Heavy : 0.0, bFront ? Light : 0.0, Report);
		}
		else
		{
			dualsense::write(bFront ? Left : board::TriggerForce(), bFront ? Right : board::TriggerForce(), bFront ? Heavy : 0.0, bFront ? Light : 0.0, Report);
		}
		Device->Write(Report);
	}
}

void FDualSensePad::Close()
{
	if (bXbox && Shaken != 0.0)
	{
		pairwindows::shakePad(Which - Xbox, 0.0, 0.0);
	}
	bXbox = false;
	Shaken = 0.0;
	if (Device)
	{
		uint8 Report[dualsense::outputSize] = {};
		if (Device->bOlder)
		{
			dualsense::writeOlder(0.0, 0.0, Report);
		}
		else
		{
			dualsense::write({}, {}, 0.0, 0.0, Report);
		}
		WaitForSingleObject(Device->Writing.hEvent, Device->bWriting ? 100 : 0);
		Device->Write(Report);
		WaitForSingleObject(Device->Writing.hEvent, Device->bWriting ? 100 : 0);
		Device.Reset();
	}
}

#else

struct FDualSensePad::FDevice {};
void FDualSensePad::Read(double) {}
void FDualSensePad::Send(const board::TriggerForce&, const board::TriggerForce&, double, double) {}
void FDualSensePad::Close() {}
TArray<int32> FDualSensePad::List() { return {}; }

#endif

FDualSensePad::FDualSensePad() = default;
FDualSensePad::~FDualSensePad() { Close(); }
bool FDualSensePad::IsConnected() const { return Device.IsValid() || bXbox; }

void FDualSensePad::Choose(int32 InWhich)
{
	if (InWhich != Which)
	{
		Close();
		Which = InWhich;
		Wait = 0.0;
		Pad = dualsense::Pad();
		Pressed = 0;
	}
}
