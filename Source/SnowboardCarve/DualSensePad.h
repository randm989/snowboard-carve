#pragma once

#include "CoreMinimal.h"
#include "DualSense.h"
#include "SwitchPad.h"

/**
 * A PS5, PS4 or Switch Pro controller, on a USB cable or over Bluetooth, read and driven directly because Unreal does not
 * see one on Windows. Finds it whenever it is there. Does nothing on other platforms.
 *
 * With a split screen each half has a controller of its own, which may also be an Xbox one. That comes in as the same
 * buttons, so nothing else has to know. Without one, Xbox controllers are left to Unreal.
 */
class FDualSensePad
{
public:
	FDualSensePad();
	~FDualSensePad();

	static constexpr int64 First = -100;
	/** Every controller there is, for Choose. Each keeps its number when it goes and comes back. Opens them all, so call it in the background. */
	static TArray<int64> List();
	/** One of List(), First for whichever is found that is no Xbox one, or any other number below 0 for none. */
	void Choose(int64 InWhich);
	/** The number of the one in use, or 0. */
	int64 GetId() const;
	/** Of a split screen, 1 or 2, which its lights show. 0 leaves them alone. */
	void SetPlayer(int32 InPlayer) { Player = InPlayer; }
	/** The window of the other half. The controller works while either is in front. */
	void SetBeside(uint64 Window) { Beside = Window; }

	/** Takes in everything the controller has sent since the last call. */
	void Read(double DeltaSeconds);
	void Send(const board::TriggerForce& Left, const board::TriggerForce& Right, double Heavy, double Light);
	/** Lets the triggers go slack and lets go of the controller. */
	void Close();

	bool IsConnected() const;
	bool IsPlayStation() const;
	bool IsNintendo() const;
	const dualsense::Pad& Get() const { return Pad; }
	bool WasJustPressed(dualsense::Button Button) const { return (Pressed & Button) != 0; }

private:
	static constexpr int64 Xbox = 16, XboxEnd = 20; // the numbers of Xbox ones; the others have far longer ones
	bool IsXbox() const { return Which >= Xbox && Which < XboxEnd; }
	bool IsGameInFront() const;
	void ReadXbox(double DeltaSeconds);
	/** Time to look for one that is missing. */
	bool IsLookDue(double DeltaSeconds);

	struct FDevice;
	TUniquePtr<FDevice> Device;
	dualsense::Pad Pad;
	uint32 Pressed = 0;
	int64 Which = First;
	int32 Player = 0;
	uint64 Beside = 0;
	bool bXbox = false;	// one is chosen and connected
	double Shaken = 0.0; // how hard it was last told to shake
	double Wait = 0.0; // s until the next look for a controller
};
