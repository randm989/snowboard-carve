#pragma once

#include "CoreMinimal.h"
#include "Film.h"

#include <atomic>

/**
 * Films a kept ride for a script, one picture at a time and however long each takes, then closes the game.
 * -film=FILE names the script. BoardSim/core/Film.h says what to show, Film/README.md how to write one, and
 * ARiderPawn moves the rider. The pictures go to Saved/Films/<clip>, and Film/film.py makes a video of them.
 */
class FRideFilm
{
public:
	/** Whether this start of the game is for filming. Nothing of the player's is written then. */
	static bool IsOn();
	/** And whether it films the game being played by a script, not a kept ride. */
	static bool IsPlay();
	/** Writes a ride to Saved/Rides on another thread, and throws the oldest away. Short ones are not kept. */
	static void Keep(TUniquePtr<board::RideLog> Ride, bool bWait);

	/** Reads the script and its ride. False, with the reason in the log, if either is no good. */
	bool Open();
	/** Once the ride's course stands. A script that plays has none. */
	bool Plan(const board::Course* Course);
	/** The rides of the friends, in the order of the script. */
	std::vector<board::RideLog> Others;
	/** Whether this time came by in the step to this picture. */
	bool Passed(double At) const { return At > Time - Step && At <= Time; }
	/** For adding the sound of play: what of the ride and which recorded words this picture shows. */
	void NotePlay(double Ride, int32 Serial, const FString& Clip);
	/** A ride that was played, beside the pictures. */
	void SavePlayed(const board::RideLog& Ride);
	~FRideFilm();

	/** Goes on to the next picture. False once all are taken and written. */
	bool Next();
	/** s of the ride that go by before this picture. 0 while time stands still. */
	double GetStep() const { return Step; }
	/** Where the ride is now. */
	double GetTime() const { return Time; }
	bool IsRolling() const { return Phase == EPhase::Roll; }
	/** The camera for this picture. */
	board::FilmScript::View GetView() const { return Script.view(Phase == EPhase::Roll ? static_cast<size_t>(Picture) : 0); }

	board::FilmScript Script;
	board::RideLog Log;

private:
	enum class EPhase
	{
		RunUp,	// the ride up to the start of the clip, unseen, for its tracks and flying snow
		Settle, // until every shader and texture is there
		Roll,
		Write
	};
	bool Read(FString File, board::RideLog& To) const;
	void Fail(const FString& Why) const;
	void SetClock(double Seconds) const;
	void Take(int32 Width, int32 Height, const TArray<FColor>& Pixels);

	EPhase Phase = EPhase::RunUp;
	double Time = 0.0, Step = 0.0;
	int32 Picture = -1, Settled = 0, Expected = 0, Taken = 0;
	double WaitingSince = 0.0;
	FString Folder;
	FString Heard = TEXT("picture,part,ride,line,clip\n"); // of play
	int32 Part = 0;
	FDelegateHandle Shutter;
	TSharedRef<std::atomic<int32>> Writing = MakeShared<std::atomic<int32>>(0), Failed = MakeShared<std::atomic<int32>>(0); // on other threads
};
