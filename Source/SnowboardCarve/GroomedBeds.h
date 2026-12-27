#pragma once

#include "CoreMinimal.h"
#include "Groomer.h"

/**
 * Where each corner of a piece of snow lies on a groomed run, as board::Groomer::Bed, for the three texture coordinates that
 * M_Snow reads: metres across, in quarters, and the rest of it; the share of half the width, and how much of a run it is; how far
 * down its stretch. Texture coordinates may be kept in half precision, which holds quarters exactly.
 */
struct FGroomedBeds
{
	TArray<FVector2D> Across, Share, Along;

	void Reserve(int32 Count)
	{
		Across.Reserve(Count);
		Share.Reserve(Count);
		Along.Reserve(Count);
	}
	void Add(double X, double Y)
	{
		const board::Groomer::Bed Bed = board::groomedRuns().bed(X, Y);
		const double Quarters = FMath::RoundToDouble(Bed.across * 4.0) / 4.0;
		Across.Emplace(Quarters, Bed.across - Quarters);
		Share.Emplace(Bed.share, Bed.groomed);
		Along.Emplace(Bed.along, 0.0);
	}
	/** For filling corners in any order, by several threads: SetNum first, then Set or Copy for each. */
	void SetNum(int32 Count)
	{
		Across.SetNumUninitialized(Count);
		Share.SetNumUninitialized(Count);
		Along.SetNumUninitialized(Count);
	}
	void Set(int32 Corner, double X, double Y)
	{
		FGroomedBeds One;
		One.Add(X, Y);
		Copy(Corner, One, 0);
	}
	void Copy(int32 Corner, const FGroomedBeds& From, int32 Old)
	{
		Across[Corner] = From.Across[Old];
		Share[Corner] = From.Share[Old];
		Along[Corner] = From.Along[Old];
	}
	/** The same as another corner. */
	void Repeat(int32 Corner)
	{
		Across.Add(FVector2D(Across[Corner]));
		Share.Add(FVector2D(Share[Corner]));
		Along.Add(FVector2D(Along[Corner]));
	}
};
