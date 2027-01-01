#pragma once

#include "CoreMinimal.h"
#include "GameUi.h"
#include "SplitScreen.h"
#include "Together.h"
#include <utility>

class FNearbyLink;
class FSteamLink;

/**
 * Riding with friends as the menu sees it: who is about, who asks, and carrying out what the player picks.
 * Goes through Steam, which is not touched until the player opens the Friends menu. With -nearby on the
 * command line it stays on the home network instead. For trying that out, -friends=host opens the hill at
 * once and -friends=join goes to the first one found.
 *
 * Whoever has the other half of a split screen is one more friend, only on a way of their own (SplitScreen.h). Their
 * hill stands open from the moment the screen is split, to them alone until the player opens it to others as well.
 */
class FRideTogether
{
public:
	FRideTogether();
	~FRideTogether();

	/** Once a frame, before the menus. */
	void Update(bool bAtFriends, bool bStacked);
	const ui::FriendsView& GetView() const { return View; }
	/** Where the friends are as last drawn, for the names over their heads. */
	void Locate();

	/** The hill the player is on is opened to friends. */
	void Host(int32 CourseNumber, const board::Course& Course);
	void Join(uint64 Who);
	void JoinCode(int32 Code);
	void Invite(uint64 Who);
	void Leave();

	/** -friends=host was asked for. */
	bool HostsAtOnce() const { return bNearby && bHostAtOnce; }
	/** -friends=join was asked for, and no host has been found yet. */
	bool JoinsAtOnce() const { return (bNearby && bJoinAtOnce) || (Split.GetHalf() == 2 && Session.stage() == board::Together::Alone); }

	/** Gives half of the screen to a second player. */
	void StartSplit(int32 CourseNumber, int64 Pad);
	void EndSplit();
	/** The screen is split and there is no hill for the two to share yet, so HostSplit has to be called. */
	bool NeedsHost() const { return Split.GetHalf() == 1 && Session.stage() == board::Together::Alone && !bEntering; }
	/** Only the two at this screen ride together. They have the same files, so a level that a player made will do. */
	bool IsHomely() const { return bHomely; }
	void HostSplit(int32 CourseNumber, const board::Course& Course);
	/** Once, when both halves can be seen. */
	bool TakeShown() { return std::exchange(bShown, false); }
	FSplitScreen Split;

	board::Together Session;

private:
	void Say(const FString& Words);
	void UpdateNearby(bool bAtFriends);
	void UpdateSteam(bool bAtFriends);
	void UpdateSecond();
	/** The next session is with people elsewhere. */
	void GoFar(board::Link* Link, uint64 Host);
	void ShowPeople();
	/** The player rides with nobody from elsewhere. */
	bool IsSolo() const { return Session.stage() == board::Together::Alone || bHomely; }
	void Log();

	ui::FriendsView View;
	board::Junction Junction; // every session goes through this one
	TUniquePtr<FNearbyLink> Nearby;
#if PLATFORM_WINDOWS
	TUniquePtr<FSteamLink> Steam;
#endif
	TArray<uint64> Asked;
	FString NearbyExtra; // one more IP to look at
	FString Name;		 // on the home network
	uint64 FarHost = 0;	 // whose guest the player is, or is about to be
	uint64 FromSteam = 0; // the lobby that Steam started the game for
	double SteamTried = -100.0, ListedAt = -100.0, LoggedAt = -100.0, KnockedAt = -100.0;
	bool bHostAtOnce = false, bJoinAtOnce = false;
	bool bNearby = false;
	bool bHomely = false; // hosting for the other half of the screen only
	bool bShown = false;
	bool bEntering = false; // on the way into a lobby
};
