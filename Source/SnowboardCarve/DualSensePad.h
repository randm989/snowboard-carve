#pragma once

#include "CoreMinimal.h"
#include "DualSense.h"

/**
 * A PS5 or PS4 controller on a USB cable, read and driven directly because Unreal does not see one
 * on Windows. Finds it whenever it is plugged in. Does nothing on other platforms.
 */
class FDualSensePad
{
public:
	FDualSensePad();
	~FDualSensePad();

	/** Takes in everything the controller has sent since the last call. */
	void Read(double DeltaSeconds);
	void Send(const board::TriggerForce& Left, const board::TriggerForce& Right, double Heavy, double Light);
	/** Lets the triggers go slack and lets go of the controller. */
	void Close();

	bool IsConnected() const;
	const dualsense::Pad& Get() const { return Pad; }
	bool WasJustPressed(dualsense::Button Button) const { return (Pressed & Button) != 0; }

private:
	struct FDevice;
	TUniquePtr<FDevice> Device;
	dualsense::Pad Pad;
	uint32 Pressed = 0;
	double Wait = 0.0; // s until the next look for a controller
};
