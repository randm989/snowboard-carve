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
	enum class EMake
	{
		PS5,
		PS4,
		Switch
	};
	/** What is known of one before it is used. */
	struct FKind
	{
		FString Path;
		int64 Id = 0;
		EMake Make = EMake::PS5;
		bool bWireless = false;
		bool bAnswers = false; // Windows says something about it
		int32 InSize = 0, OutSize = 0, AskSize = 0; // of the longest report, which is what Windows wants to be given
	};
	static constexpr int32 Longest = 1024;

	HANDLE File = INVALID_HANDLE_VALUE;
	OVERLAPPED Reading = {}, Writing = {};
	uint8 In[Longest] = {}, Out[Longest] = {}, Last[dualsense::outputSize] = {};
	bool bReading = false, bWriting = false, bFull = false;
	const FKind Has;
	switchpad::Talk Talk;
	uint32 Count = 0;
	double HeardAt = 0.0, SaidAt = 0.0;

	FDevice(HANDLE InFile, const FKind& InKind) : File(InFile), Has(InKind), Talk(InKind.bWireless)
	{
		Reading.hEvent = CreateEventW(nullptr, 1, 0, nullptr);
		Writing.hEvent = CreateEventW(nullptr, 1, 0, nullptr);
		if (Has.bWireless && Has.Make != EMake::Switch)
		{
			uint8 Ask[Longest] = {dualsense::askMore}; // what it answers does not matter, only that it was asked
			if (!HidD_GetFeature(File, Ask, static_cast<ULONG>(Has.AskSize)))
			{
				UE_LOG(LogTemp, Display, TEXT("The controller was not asked for full reports (error %u)"), static_cast<uint32>(GetLastError()));
			}
		}
		HeardAt = FPlatformTime::Seconds();
	}

	~FDevice()
	{
		CancelIoEx(File, nullptr);
		DWORD Bytes = 0;
		if (bReading)
		{
			GetOverlappedResult(File, &Reading, &Bytes, 1); // the buffers must outlive the transfers
		}
		if (bWriting)
		{
			GetOverlappedResult(File, &Writing, &Bytes, 1);
		}
		CloseHandle(Reading.hEvent);
		CloseHandle(Writing.hEvent);
		CloseHandle(File);
	}

	const TCHAR* GetName() const
	{
		return Has.Make == EMake::PS5 ? TEXT("PS5") : Has.Make == EMake::PS4 ? TEXT("PS4") : TEXT("Switch Pro");
	}

	bool StartRead()
	{
		bReading = ReadFile(File, In, static_cast<DWORD>(Has.InSize), nullptr, &Reading) || GetLastError() == ERROR_IO_PENDING;
		return bReading;
	}

	bool Parse(int32 Size, dualsense::Pad& Pad)
	{
		if (Has.Make == EMake::Switch)
		{
			return Talk.read(In, Size, Pad);
		}
		const bool bOlder = Has.Make == EMake::PS4;
		if (!Has.bWireless)
		{
			return dualsense::read(In, Size, Pad, bOlder);
		}
		bool bIsFull = false;
		const bool bGood = dualsense::readWireless(In, Size, Pad, bOlder, bIsFull);
		if (bIsFull && !bFull)
		{
			UE_LOG(LogTemp, Display, TEXT("The controller sends full reports"));
		}
		bFull |= bIsFull;
		return bGood;
	}

	/** False once the controller is gone. */
	template <class FTake> bool ReadAll(FTake&& Take)
	{
		for (int32 Index = 0; Index < 64; ++Index)
		{
			DWORD Bytes = 0;
			if (!GetOverlappedResult(File, &Reading, &Bytes, 0))
			{
				if (GetLastError() == ERROR_IO_INCOMPLETE)
				{
					return true;
				}
				bReading = false;
				return false;
			}
			HeardAt = FPlatformTime::Seconds();
			Take(static_cast<int32>(Bytes));
			if (!StartRead())
			{
				return false;
			}
		}
		return true;
	}

	/** Out of reach, though Windows has not given it up yet. Full reports come all the time, also while nobody touches it. */
	bool IsSilent() const
	{
		return Has.bWireless && (bFull || Has.Make == EMake::Switch) && FPlatformTime::Seconds() - HeardAt > 0.5;
	}

	bool IsWriting()
	{
		DWORD Bytes = 0;
		bWriting = bWriting && !GetOverlappedResult(File, &Writing, &Bytes, 0) && GetLastError() == ERROR_IO_INCOMPLETE;
		return bWriting;
	}

	/** Sends what is in Out. */
	void Send()
	{
		bWriting = WriteFile(File, Out, static_cast<DWORD>(Has.OutSize), nullptr, &Writing) || GetLastError() == ERROR_IO_PENDING;
	}

	/** Skipped while the last write is still going; the caller sends the newest state every frame. */
	void Say(const board::TriggerForce& Left, const board::TriggerForce& Right, double Heavy, double Light, int32 Player)
	{
		if (IsWriting())
		{
			return;
		}
		const double Now = FPlatformTime::Seconds();
		if (Has.Make == EMake::Switch)
		{
			FMemory::Memzero(Out);
			if (Talk.next(Now, Heavy, Light, FMath::Max(1, Player), Out))
			{
				Send();
			}
			return;
		}
		const bool bOlder = Has.Make == EMake::PS4;
		uint8 Report[dualsense::outputSize] = {};
		if (bOlder)
		{
			dualsense::writeOlder(Heavy, Light, Report);
		}
		else
		{
			dualsense::write(Left, Right, Heavy, Light, Report);
			if (Player > 0)
			{
				dualsense::number(Player, Report);
			}
		}
		// Over the air a lost word would leave it shaking, or still, so it is told again now and then while it shakes.
		const bool bAgain = Has.bWireless && (Heavy > 0.0 || Light > 0.0) && Now - SaidAt > 1.0;
		if (FMemory::Memcmp(Last, Report, sizeof(Last)) == 0 && !bAgain)
		{
			return;
		}
		FMemory::Memcpy(Last, Report, sizeof(Last));
		SaidAt = Now;
		FMemory::Memzero(Out);
		if (Has.bWireless)
		{
			dualsense::wrap(Report, bOlder, Count++, Out);
		}
		else
		{
			FMemory::Memcpy(Out, Report, bOlder ? dualsense::olderOutputSize : dualsense::outputSize);
		}
		Send();
	}

	static HANDLE Open(const FString& Path)
	{
		return CreateFileW(*Path, GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, FILE_FLAG_OVERLAPPED, nullptr);
	}

	/** Every one that is there, those on a cable first. One that is on a cable and in the air too is only there once. */
	static TArray<FKind> Find()
	{
		TArray<FKind> All;
		GUID Hid;
		HidD_GetHidGuid(&Hid);
		ULONG Length = 0;
		if (CM_Get_Device_Interface_List_SizeW(&Length, &Hid, nullptr, CM_GET_DEVICE_INTERFACE_LIST_PRESENT) != CR_SUCCESS || Length < 2)
		{
			return All;
		}
		TArray<WCHAR> Paths; // one after another, with an empty one at the end
		Paths.SetNumZeroed(Length);
		if (CM_Get_Device_Interface_ListW(&Hid, nullptr, Paths.GetData(), Length, CM_GET_DEVICE_INTERFACE_LIST_PRESENT) != CR_SUCCESS)
		{
			return All;
		}
		for (const bool bWireless : {false, true})
		{
			for (const WCHAR* Path = Paths.GetData(); *Path; Path += wcslen(Path) + 1)
			{
				FKind Kind;
				Kind.Path = Path;
				if (Kind.Path.Contains(TEXT("vid&")) == bWireless && Name(Kind))
				{
					if (const HANDLE Opened = Open(Kind.Path); Opened != INVALID_HANDLE_VALUE)
					{
						if (Measure(Opened, Kind) && !All.ContainsByPredicate([&](const FKind& Other) { return Other.Id == Kind.Id; }))
						{
							All.Add(Kind);
						}
						CloseHandle(Opened);
					}
				}
			}
		}
		return All;
	}

private:
	/** The path says who made it, so that nothing else has to be opened: vid_054c&pid_0ce6 on a cable, vid&0002054c_pid&0ce6 over Bluetooth. */
	static bool Name(FKind& Kind)
	{
		const FString Path = Kind.Path.ToLower();
		Kind.bWireless = Path.Contains(TEXT("vid&"));
		const int32 Vendor = Path.Find(Kind.bWireless ? TEXT("vid&") : TEXT("vid_")), Product = Path.Find(Kind.bWireless ? TEXT("pid&") : TEXT("pid_"));
		if (Vendor == INDEX_NONE || Product == INDEX_NONE)
		{
			return false;
		}
		const int32 By = FCString::Strtoi(*Path.Mid(Vendor + (Kind.bWireless ? 8 : 4), 4), nullptr, 16);
		const int32 Is = FCString::Strtoi(*Path.Mid(Product + 4, 4), nullptr, 16);
		if (By == switchpad::vendor && Is == switchpad::product)
		{
			Kind.Make = EMake::Switch;
			return true;
		}
		const bool bOlder = Is == dualsense::olderProducts[0] || Is == dualsense::olderProducts[1];
		Kind.Make = bOlder ? EMake::PS4 : EMake::PS5;
		return By == dualsense::vendor && (bOlder || Is == dualsense::products[0] || Is == dualsense::products[1]);
	}

	/** How long its reports are, and which one it is. Once Steam runs in this game, Windows answers nothing about a controller any more, though it still reads. */
	static bool Measure(HANDLE Opened, FKind& Kind)
	{
		const bool bSwitch = Kind.Make == EMake::Switch;
		PHIDP_PREPARSED_DATA Data = nullptr;
		if (HidD_GetPreparsedData(Opened, &Data))
		{
			HIDP_CAPS Caps = {};
			Kind.bAnswers = HidP_GetCaps(Data, &Caps) == HIDP_STATUS_SUCCESS;
			HidD_FreePreparsedData(Data);
			Kind.InSize = Caps.InputReportByteLength;
			Kind.OutSize = Caps.OutputReportByteLength;
			Kind.AskSize = Caps.FeatureReportByteLength;
		}
		if (!Kind.bAnswers)
		{
			Kind.InSize = Kind.bWireless ? (bSwitch ? 362 : Kind.Make == EMake::PS4 ? 547 : 78) : 64;
			Kind.OutSize = Kind.bWireless ? (bSwitch ? 49 : 547) : bSwitch ? 64 : Kind.Make == EMake::PS4 ? dualsense::olderOutputSize : dualsense::outputSize;
		}
		Kind.AskSize = FMath::Clamp(Kind.AskSize, 64, Longest);
		const int32 Least = Kind.bWireless ? (bSwitch ? 49 : dualsense::wirelessSize) : bSwitch ? switchpad::reportSize : Kind.Make == EMake::PS4 ? dualsense::olderOutputSize : dualsense::outputSize;
		if (Kind.InSize < 49 || Kind.InSize > Longest || Kind.OutSize < Least || Kind.OutSize > Longest)
		{
			UE_LOG(LogTemp, Display, TEXT("Passed over a controller with reports of %d and %d bytes: %s"), Kind.InSize, Kind.OutSize, *Kind.Path);
			return false;
		}
		Kind.Id = Identify(Opened, Kind);
		return true;
	}

	/** Its own address, the same on a cable and over Bluetooth. Else a number made of its path, which is the same wherever it stays plugged in. */
	static int64 Identify(HANDLE Opened, const FKind& Kind)
	{
		uint64 Address = 0;
		if (Kind.bWireless)
		{
			WCHAR Serial[64] = {};
			if (HidD_GetSerialNumberString(Opened, Serial, sizeof(Serial) - sizeof(WCHAR)))
			{
				Address = FCString::Strtoui64(Serial, nullptr, 16);
			}
		}
		else if (Kind.Make != EMake::Switch)
		{
			uint8 Ask[Longest] = {static_cast<uint8>(Kind.Make == EMake::PS4 ? 0x12 : 0x09)};
			for (int32 Try = 0; Try < 3 && Address == 0; ++Try)
			{
				if (HidD_GetFeature(Opened, Ask, static_cast<ULONG>(Kind.AskSize)))
				{
					for (int32 Byte = 6; Byte > 0; --Byte)
					{
						Address = Address << 8 | Ask[Byte];
					}
				}
			}
		}
		constexpr uint64 Mask = (1ull << 48) - 1;
		if ((Address & Mask) != 0)
		{
			return static_cast<int64>((Address & Mask) | 1ull << 48);
		}
		uint64 Hash = 1469598103934665603ull;
		for (const TCHAR Letter : Kind.Path.ToLower())
		{
			Hash = (Hash ^ static_cast<uint64>(Letter)) * 1099511628211ull;
		}
		return static_cast<int64>((Hash & Mask) | 1ull << 49);
	}
};

/** The controller answers whoever asks, so leave it alone while another window is in front. */
bool FDualSensePad::IsGameInFront() const
{
	DWORD Process = 0;
	GetWindowThreadProcessId(GetForegroundWindow(), &Process);
	return Process == GetCurrentProcessId() || pairwindows::isInFront(Beside);
}

TArray<int64> FDualSensePad::List()
{
	TArray<int64> All;
	for (const FDevice::FKind& Kind : FDevice::Find())
	{
		All.Add(Kind.Id);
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
	bXbox = pairwindows::readPad(static_cast<int32>(Which - Xbox), Now);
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
	if (IsXbox())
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
		for (const FDevice::FKind& Kind : FDevice::Find())
		{
			if (Which != First && Which != Kind.Id)
			{
				continue;
			}
			if (const HANDLE File = FDevice::Open(Kind.Path); File != INVALID_HANDLE_VALUE)
			{
				Device = MakeUnique<FDevice>(File, Kind);
				if (Device->StartRead())
				{
					break;
				}
				Device.Reset();
			}
		}
		if (!Device)
		{
			return;
		}
		UE_LOG(LogTemp, Display, TEXT("%s controller connected%s, reports of %d and %d bytes%s"), Device->GetName(), Device->Has.bWireless ? TEXT(" over Bluetooth") : TEXT(""),
			Device->Has.InSize, Device->Has.OutSize, Device->Has.bAnswers ? TEXT("") : TEXT(", guessed"));
	}
	const bool bThere = Device->ReadAll([this](int32 Size)
	{
		const uint32 Before = Pad.buttons;
		if (Device->Parse(Size, Pad))
		{
			Pressed |= Pad.buttons & ~Before;
		}
	});
	if (!bThere)
	{
		UE_LOG(LogTemp, Display, TEXT("Controller disconnected"));
		Device.Reset();
	}
	if (!bThere || Device->IsSilent() || !IsGameInFront())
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
			pairwindows::shakePad(static_cast<int32>(Which - Xbox), bFront ? Heavy : 0.0, bFront ? Light : 0.0);
		}
	}
	if (Device)
	{
		const bool bFront = IsGameInFront();
		Device->Say(bFront ? Left : board::TriggerForce(), bFront ? Right : board::TriggerForce(), bFront ? Heavy : 0.0, bFront ? Light : 0.0, Player);
	}
}

void FDualSensePad::Close()
{
	if (bXbox && Shaken != 0.0)
	{
		pairwindows::shakePad(static_cast<int32>(Which - Xbox), 0.0, 0.0);
	}
	bXbox = false;
	Shaken = 0.0;
	if (Device)
	{
		WaitForSingleObject(Device->Writing.hEvent, Device->bWriting ? 100 : 0);
		Device->Say({}, {}, 0.0, 0.0, Player);
		WaitForSingleObject(Device->Writing.hEvent, Device->bWriting ? 100 : 0);
		Device.Reset();
	}
}

int64 FDualSensePad::GetId() const
{
	return Device ? Device->Has.Id : bXbox ? Which : 0;
}

bool FDualSensePad::IsPlayStation() const
{
	return Device && Device->Has.Make != FDevice::EMake::Switch;
}

bool FDualSensePad::IsNintendo() const
{
	return Device && Device->Has.Make == FDevice::EMake::Switch;
}

#else

struct FDualSensePad::FDevice {};
void FDualSensePad::Read(double) {}
void FDualSensePad::Send(const board::TriggerForce&, const board::TriggerForce&, double, double) {}
void FDualSensePad::Close() {}
TArray<int64> FDualSensePad::List() { return {}; }
int64 FDualSensePad::GetId() const { return 0; }
bool FDualSensePad::IsPlayStation() const { return false; }
bool FDualSensePad::IsNintendo() const { return false; }

#endif

FDualSensePad::FDualSensePad() = default;
FDualSensePad::~FDualSensePad() { Close(); }
bool FDualSensePad::IsConnected() const { return Device.IsValid() || bXbox; }

void FDualSensePad::Choose(int64 InWhich)
{
	if (InWhich > 0 && InWhich == GetId())
	{
		Which = InWhich; // the one that First found
	}
	if (InWhich != Which)
	{
		Close();
		Which = InWhich;
		Wait = 0.0;
		Pad = dualsense::Pad();
		Pressed = 0;
	}
}
