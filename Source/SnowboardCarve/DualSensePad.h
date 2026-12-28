#pragma once

#include "CoreMinimal.h"
#include "DualSense.h"

/**
 * A PS5 or PS4 controller on a USB cable, read and driven directly because Unreal does not see one
 * on Windows. Finds it whenever it is plugged in. Does nothing on other platforms.
 *
 * With a split screen each half has a controller of its own, which may also be an Xbox one. That comes in as the same
 * buttons, so nothing else has to know. Without one, Xbox controllers are left to Unreal.
 */
class FDualSensePad
{
public:
	FDualSensePad();
	~FDualSensePad();

	static constexpr int32 First = -100;
	/** Every controller there is, for Choose. Opens them all, so call it in the background. */
	static TArray<int32> List();
	/** One of List(), First for whichever PlayStation one is found, or any other number below 0 for none. */
	void Choose(int32 InWhich);
	/** The window of the other half. The controller works while either is in front. */
	void SetBeside(uint64 Window) { Beside = Window; }

	/** Takes in everything the controller has sent since the last call. */
	void Read(double DeltaSeconds);
	void Send(const board::TriggerForce& Left, const board::TriggerForce& Right, double Heavy, double Light);
	/** Lets the triggers go slack and lets go of the controller. */
	void Close();

	bool IsConnected() const;
	bool IsPlayStation() const { return IsConnected() && Which < Xbox; }
	const dualsense::Pad& Get() const { return Pad; }
	bool WasJustPressed(dualsense::Button Button) const { return (Pressed & Button) != 0; }

private:
	static constexpr int32 Xbox = 16; // and up; below are PlayStation ones
	bool IsGameInFront() const;
	void ReadXbox(double DeltaSeconds);
	/** Time to look for one that is missing. */
	bool IsLookDue(double DeltaSeconds);

	struct FDevice;
	TUniquePtr<FDevice> Device;
	dualsense::Pad Pad;
	uint32 Pressed = 0;
	int32 Which = First;
	uint64 Beside = 0;
	bool bXbox = false;	// one is chosen and connected
	double Shaken = 0.0; // how hard it was last told to shake
	double Wait = 0.0; // s until the next look for a controller
};
