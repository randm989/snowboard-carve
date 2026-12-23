#pragma once

#include "CoreMinimal.h"

/**
 * An analog value driven by two keys. A tap moves it a step, holding ramps it, and letting go
 * eases it back, faster from higher up, so a steady tapping rhythm settles at a steady level.
 * Same numbers as the browser page.
 */
struct FKeyAxis
{
	static constexpr double TapSize = 0.1, HoldAfter = 0.1, Ramp = 2.0, Cross = 10.0;

	double Value = 0.0;
	double Held = 0.0;

	void Press(int32 Direction)
	{
		Value = FMath::Clamp(Value + Direction * TapSize, -1.0, 1.0);
		Held = 0.0;
	}

	void Update(bool bNegative, bool bPositive, double DeltaSeconds, double Release, double Quickness = 1.0)
	{
		const int32 Direction = (bPositive ? 1 : 0) - (bNegative ? 1 : 0);
		if (Direction != 0)
		{
			Held += DeltaSeconds;
			if (Held > HoldAfter)
			{
				const double Rate = Value * Direction < 0.0 ? Cross * (Quickness < 1.0 ? 0.5 : 1.0) : Ramp * Quickness; // changing sides is quick
				Value = FMath::Clamp(Value + Direction * Rate * DeltaSeconds, -1.0, 1.0);
			}
			return;
		}
		Value *= FMath::Exp(-Release * DeltaSeconds);
		if (FMath::Abs(Value) < 0.01)
		{
			Value = 0.0;
		}
	}
};
