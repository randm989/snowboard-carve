#pragma once

#include "BoardSim.h"
#include "CoreMinimal.h"
#include "Lessons.h"
#include "Pilot.h"

class ATestCourse;
class UMaterialInterface;
class UPrimitiveComponent;

/** The parts of a frame that the game itself works out, for FTimedWork. */
enum class EWork : uint8 { Ride, Snow, People, Pose, Life, Sound, Camera, DrawPeople, DrawSnow, Menus, Count };

/** Adds the time until it goes out of scope to one part of the frame. Does nothing unless the game was started with -measure, or with -trace=cpu, which shows it by name. */
class FTimedWork
{
public:
	explicit FTimedWork(EWork InWork);
	~FTimedWork();

private:
	EWork Work;
	uint64 Began;
};

/**
 * Finds out what a frame's time goes to. Start the game with -measure -course=N. A scripted rider rides to a few spots down
 * the run. At each the world stands still, and one thing after another is taken out of the picture and put back, many
 * times over, each compared with the pictures just before and after it. So a graphics chip that changes its speed does no harm.
 * The table goes to Saved/Measure and the log, then the game closes. How to read it: MEASURE.md.
 */
class FRideMeasure
{
public:
	static bool IsOn();

	explicit FRideMeasure(ATestCourse& InCourse);
	~FRideMeasure();

	/** Where the rider is to be put now, once for every spot. */
	bool Wants(board::LessonStart& Start);
	/** What the scripted rider does in this step of the ride. */
	board::Input Ride(const board::State& State, double StepSeconds);
	/** Call once a frame. True while the world is to stand still. */
	bool Next(const board::State& State);
	bool IsOver() const { return bOver; }

private:
	struct FPart
	{
		FString Name;
		TFunction<void(bool)> Out; // takes it out of the picture, or puts it back
		int32 Skip = 8;			   // pictures until the times are about it
	};
	struct FTimes
	{
		double Graphics = 0.0, Render = 0.0, Game = 0.0, Whole = 0.0; // ms
	};
	void AddParts();
	void AddHidden(const TCHAR* Name, const TArray<FName>& Tags);
	void AddSetting(const FString& Name, const FString& Value);
	/** Copies of a model that stand further off than Metres are left out: the most that a simpler far shape could save. */
	void AddNearOnly(const TCHAR* Name, FName Tag, int32 Metres);
	TArray<UPrimitiveComponent*> Find(FName Tag) const;
	static FTimes Now();
	void NoteSlow(const board::State& State);
	void Report();

	ATestCourse& Course;
	TUniquePtr<board::Pilot> Pilot;
	TArray<FPart> Parts;
	TArray<TArray<TArray<FTimes>>> Saved; // for each part and spot, what taking it out saves, once a round
	TArray<TArray<FTimes>> Usual;		  // for each spot, the whole picture, once a turn
	TArray<FTimes> Ridden;				  // every frame of the rides between the spots
	TArray<TPair<double, FString>> Slow;  // those that took long, and a line about each
	TArray<double> Reached;				  // how far down the spots were, m
	TMap<TWeakObjectPtr<UPrimitiveComponent>, TArray<TWeakObjectPtr<UMaterialInterface>>> Painted; // what stood in the materials' places
	int32 Spot = 0, Round = 0, Turn = 0, Picture = 0, StepsLeft = 0;
	double Waited = 0.0;
	bool bPlaced = false, bOver = false;
	FTimes Sum, Before;
};
