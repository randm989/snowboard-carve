#pragma once

#include "CoreMinimal.h"
#include "DualSensePad.h"
#include "PadSeats.h"
#include "Pair.h"
#include "Tasks/Task.h"

/**
 * A second player on this computer. Their half of the screen is another copy of the game, started here and joined to
 * this one through BoardSim/core/Pair.h, so each player has their own camera, menus and pace, and the two use different
 * cores. This class starts and ends it, lays the two windows side by side and hands out the controls. Windows only.
 */
class FSplitScreen
{
public:
	FSplitScreen();
	~FSplitScreen();

	static bool CanStart();
	/** 0 with the screen to itself, 1 for the copy that was started first, and 2 for the one beside it. */
	int32 GetHalf() const { return Half; }
	/** Starts the other half. It takes a while to load, and this one goes on meanwhile. Whoever splits keeps the controller Pad. */
	void Start(int32 CourseNumber, int64 Pad = 0);
	/** The other half goes, and this one gets its window back. In the second half it closes the game. */
	void End();

	enum class ENews
	{
		None,
		Shown, // both halves are there now
		Over   // the other half is gone
	};
	/** Once a frame. */
	ENews Update(bool bStacked);
	/** The second half has a picture worth showing. */
	void SetReady();
	void SwapControls();
	/** Neither player has anything to do but watch, so the first half takes the whole screen, in front of the second. Only the first half says so. */
	void SetWhole(bool bWanted);
	/** This half lies behind the other now, and nobody sees it. */
	bool IsHidden() const { return Half == 2 && bShown && Pair->whole; }
	bool IsWhole() const { return Half && Pair->whole; }
	bool IsStacked() const { return Half && Pair->stacked; }
	board::Ears* GetEars() const { return Half && bShown ? &Pair->ears : nullptr; }

	board::Pair* GetPair() const { return Pair; }
	board::PairLink* GetLink() const { return Link.Get(); }
	/** The second half is still loading. */
	bool IsWaking() const { return Half == 1 && !bShown; }
	/** The first player's controller is gone, or was never there. */
	bool LacksControls() const { return Half == 1 && bShown && Pair->halves[0].device == board::Pair::Nothing; }
	/** Each half has a controller. */
	bool CanSwap() const { return Half && Pair->halves[0].device >= 0 && Pair->halves[1].device >= 0; }
	/** Which controller this half has, or what it had until they are counted, as FDualSensePad::Choose takes it, or less than 0 for none. */
	int64 GetPad() const { return Half == 1 && !bCounted ? FDualSensePad::First : Half ? Pair->halves[Half - 1].device.load() : int64(board::Pair::Nothing); }
	uint64 GetOtherWindow() const { return Half ? Pair->halves[2 - Half].window.load() : 0; }

private:
	void ShareControls();
	void Arrange();
	bool IsOtherRunning() const;
	void LetGo();

	struct FWindows;
	TUniquePtr<FWindows> Windows;
	board::Pair* Pair = nullptr; // lies in Windows' memory
	TUniquePtr<board::PairLink> Link;
	FProcHandle Other;
	UE::Tasks::TTask<TArray<int64>> Looking; // for controllers
	board::PadSeats Seats;
	double AskedAt = -100.0, WholeAt = -100.0;
	double ArrangedAt = 0.0, LayTook = 0.0, WholeChangedAt = 0.0; // for the log
	uint32 WholeWas = 0;
	uint32 Swaps = 0;
	int32 Half = 0;
	bool bShown = false, bCounted = false; // the controllers, that is
	int32 Mode = 0; // of the window before it was split, an EWindowMode
};
