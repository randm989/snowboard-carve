#include "RideTogether.h"

#include "HAL/PlatformProcess.h"
#include "HAL/PlatformTime.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "NearbyLink.h"
#include "SteamLink.h"

FRideTogether::FRideTogether()
{
	const TCHAR* Line = FCommandLine::Get();
	bNearby = FParse::Param(Line, TEXT("nearby")) || FParse::Value(Line, TEXT("nearby="), NearbyExtra);
	if (!FParse::Value(Line, TEXT("name="), Name))
	{
		Name = FPlatformProcess::ComputerName();
	}
	FString Start;
	FParse::Value(Line, TEXT("friends="), Start);
	bHostAtOnce = Start == TEXT("host");
	bJoinAtOnce = Start == TEXT("join");
	FString Lobby;
	if (FParse::Value(Line, TEXT("+connect_lobby "), Lobby))
	{
		FromSteam = FCString::Strtoui64(*Lobby, nullptr, 10);
	}
}

FRideTogether::~FRideTogether()
{
	Session.leave(); // while there is still a link to say goodbye through
}

void FRideTogether::Say(const FString& Words)
{
	Session.note = TCHAR_TO_UTF8(*Words);
	Session.noted = FPlatformTime::Seconds();
}

void FRideTogether::Update(bool bAtFriends, bool bStacked)
{
	const FSplitScreen::ENews News = Split.Update(bStacked);
	bShown |= News == FSplitScreen::ENews::Shown;
	if (News == FSplitScreen::ENews::Over)
	{
		Junction.near_ = nullptr; // gone with the other half
		EndSplit();
	}
	Junction.near_ = Split.GetLink();
	Junction.through = Junction.far && Session.stage() == board::Together::Joined ? FarHost : 0;
	if (board::Pair* Pair = Split.GetPair(); Pair && Split.GetHalf() == 1)
	{
		Pair->far = Junction.through != 0 ? 1 : 0;
		Session.close = Junction.through != 0 ? 0 : board::Pair::partner;
	}
	if (Split.GetHalf() == 2)
	{
		UpdateSecond();
	}
	else if (bNearby)
	{
		UpdateNearby(bAtFriends);
	}
	else
	{
		UpdateSteam(bAtFriends);
	}
	Session.step(FPlatformTime::Seconds());
	if (Split.GetHalf() != 2 && Session.hostAddress() != 0)
	{
		FarHost = Session.hostAddress(); // somebody else may host now
	}
	ShowPeople();
	Log();
}

/** The second half goes wherever the first one is, and asks again whenever that has ended. */
void FRideTogether::UpdateSecond()
{
	const double Now = FPlatformTime::Seconds();
	View.ready = true;
	View.hint.clear();
	if (Session.stage() != board::Together::Alone)
	{
		return;
	}
	Session.note.clear(); // a change of host is no news here
	if (Junction.near_ && Now - KnockedAt > 0.5)
	{
		KnockedAt = Now;
		Session.close = Split.GetPair()->far ? 0 : board::Pair::partner; // through a host far away it takes as long as for anybody
		Session.join(Junction, board::Pair::partner, "Player 2", Now);
	}
}

void FRideTogether::StartSplit(int32 CourseNumber, int64 Pad)
{
	Split.Start(CourseNumber, Pad);
	Junction.near_ = Split.GetLink();
	if (Split.GetHalf() != 1)
	{
		Say(TEXT("Windows wouldn't start a second game"));
	}
}

void FRideTogether::EndSplit()
{
	Session.part(board::Pair::partner);
	Split.End();
	Junction.near_ = nullptr;
	Session.close = 0;
	bShown = false;
	if (bHomely)
	{
		Leave();
	}
}

void FRideTogether::HostSplit(int32 CourseNumber, const board::Course& Course)
{
	Junction.far = nullptr;
	bHomely = true;
	Session.close = board::Pair::partner;
	Session.host(Junction, "Player 1", CourseNumber, Course, FPlatformTime::Seconds());
}

void FRideTogether::Log()
{
	const double Now = FPlatformTime::Seconds();
	if (Session.stage() == board::Together::Alone || Now - LoggedAt < 5.0)
	{
		return;
	}
	LoggedAt = Now;
	int32 Seen = 0;
	double Late = 0.0;
	for (const auto& Each : Session.company.members())
	{
		Seen += Each.second.ride.here() ? 1 : 0;
		Late = FMath::Max(Late, Each.second.ride.delay());
	}
	UE_LOG(LogTemp, Display, TEXT("Riding together: stage %d, hill %d, %d here, %d in sight, drawn up to %.0f ms behind, %u rides pressed"),
		static_cast<int32>(Session.stage()), Session.course(), static_cast<int32>(Session.people().size()), Seen, Late * 1000.0, Session.pressed());
}

void FRideTogether::UpdateNearby(bool bAtFriends)
{
	if (!IsSolo())
	{
		return;
	}
	const bool bLooking = bAtFriends || bJoinAtOnce;
	if (!Nearby && bLooking)
	{
		Nearby = FNearbyLink::Open(0, NearbyExtra);
	}
	if (Nearby && bLooking)
	{
		Session.look(*Nearby, FPlatformTime::Seconds());
	}
	View.ready = true;
	View.hint = Nearby || !bLooking ? "On your local network. Friends with an open hill will show up here."
		: "Windows is blocking local network access, so you won't see friends nearby.";
	View.asking.clear();
	for (const board::Together::Near& Each : Session.nearby())
	{
		View.asking.push_back({Each.address, Each.name});
	}
	if (bJoinAtOnce && !View.asking.empty())
	{
		bJoinAtOnce = false;
		Join(View.asking.front().id);
	}
}

void FRideTogether::UpdateSteam(bool bAtFriends)
{
#if PLATFORM_WINDOWS
	const double Now = FPlatformTime::Seconds();
	if (!Steam)
	{
		View.ready = false;
		View.hint = "Friends connect through Steam. Start Steam and this sorts itself out.";
		if ((!bAtFriends && FromSteam == 0) || Now - SteamTried < 5.0)
		{
			return;
		}
		SteamTried = Now;
		Steam = FSteamLink::Open();
		if (!Steam)
		{
			FromSteam = 0;
			return;
		}
		Steam->Chosen = FromSteam;
		FromSteam = 0;
	}
	Steam->Update();
	View.ready = View.codes = true;
	if (Steam->Chosen != 0)
	{
		const uint64 Lobby = Steam->Chosen;
		Steam->Chosen = 0;
		Join(Lobby);
	}
	if (const uint64 Host = Steam->TakeHost())
	{
		bEntering = false;
		GoFar(Steam.Get(), Host);
		Session.join(Junction, Host, TCHAR_TO_UTF8(*Steam->GetName()), Now);
	}
	if (const FString Failure = Steam->TakeFailure(); !Failure.IsEmpty())
	{
		Leave();
		Say(Failure);
	}
	if (IsSolo() && !bEntering && Steam->IsInLobby())
	{
		Steam->LeaveLobby(); // the session ended by itself
	}
	if (!bAtFriends || Now - ListedAt < 1.0)
	{
		return;
	}
	ListedAt = Now;
	View.code = bHomely ? "" : TCHAR_TO_UTF8(*Steam->GetCode());
	View.asking.clear();
	for (const FSteamLink::FInvitation& Each : Steam->Invitations)
	{
		View.asking.push_back({Each.Lobby, board::Together::clean(TCHAR_TO_UTF8(*Each.Name))});
	}
	View.around.clear();
	if (Session.stage() == board::Together::Hosting && !bHomely)
	{
		for (const FSteamLink::FPerson& Each : Steam->GetFriends())
		{
			View.around.push_back({Each.Id, board::Together::clean(TCHAR_TO_UTF8(*Each.Name)), Asked.Contains(Each.Id)});
		}
	}
	View.hint = IsSolo() ? "Keep this open while waiting for an invite."
		: Session.stage() == board::Together::Hosting ? "Steam friends show up here once they're in this menu too." : "";
#else
	View.ready = false;
	View.hint = "Multiplayer runs on Steam, which isn't available in this version.";
#endif
}

void FRideTogether::ShowPeople()
{
	View.stage = bEntering ? static_cast<int>(ui::FriendsView::Joining) : static_cast<int>(Session.stage());
	View.half = Split.GetHalf();
	View.stacked = Split.IsStacked();
	View.whole = Split.IsWhole();
	View.canSplit = View.half == 0 && FSplitScreen::CanStart();
	View.canSwap = Split.CanSwap();
	View.waking = Split.IsWaking();
	View.homely = bHomely;
	View.here.clear();
	View.color = Session.color();
	View.asks = Session.asks();
	const board::Together::Plan& Next = Session.plan();
	View.plan = {Next.number, Next.errand, Next.ready, Next.all, Next.said, FPlatformTime::Seconds() - Next.since};
	for (const board::Together::Person& Each : Session.people())
	{
		if (Each.id != Session.me())
		{
			ui::FriendsView::Person Friend{static_cast<uint64_t>(Each.id), Each.name};
			Friend.color = Each.color;
			View.here.push_back(Friend);
		}
	}
	Locate();
	if (Session.wrongHill())
	{
		View.hint = "Your hill doesn't match the host's. Are you both running the same game version?";
	}
	const double Since = FPlatformTime::Seconds() - Session.noted;
	View.news = Session.note;
	View.newsStrength = FMath::Clamp(5.0 - Since, 0.0, 1.0);
	if (View.waking || Split.LacksControls())
	{
		View.news = View.waking ? "The other half is loading" : "Player 1 needs a controller. Turn one on or plug it in";
		View.newsStrength = 1.0;
	}
}

void FRideTogether::Locate()
{
	for (ui::FriendsView::Person& Friend : View.here)
	{
		Friend.seen = Session.company.spot(static_cast<int>(Friend.id), Friend.head, Friend.there);
	}
}

void FRideTogether::Host(int32 CourseNumber, const board::Course& Course)
{
	Leave();
	const double Now = FPlatformTime::Seconds();
	if (bNearby)
	{
		Nearby = FNearbyLink::OpenHost(NearbyExtra);
		if (!Nearby)
		{
			Say(TEXT("Windows blocked incoming connections"));
			return;
		}
		GoFar(Nearby.Get(), 0);
		Session.host(Junction, TCHAR_TO_UTF8(*Name), CourseNumber, Course, Now);
	}
#if PLATFORM_WINDOWS
	else if (Steam)
	{
		Steam->OpenLobby();
		GoFar(Steam.Get(), 0);
		Session.host(Junction, TCHAR_TO_UTF8(*Steam->GetName()), CourseNumber, Course, Now);
	}
#endif
	ListedAt = -100.0;
}

void FRideTogether::GoFar(board::Link* Link, uint64 Host)
{
	Session.leave(); // the old way is still there to say goodbye through
	Junction.far = Link;
	FarHost = Host;
	bHomely = false;
}

void FRideTogether::Join(uint64 Who)
{
	if (bNearby)
	{
		if (Nearby)
		{
			GoFar(Nearby.Get(), Who);
			Session.join(Junction, Who, TCHAR_TO_UTF8(*Name), FPlatformTime::Seconds());
		}
		return;
	}
#if PLATFORM_WINDOWS
	if (Steam)
	{
		Leave();
		Steam->EnterLobby(Who);
		bEntering = true;
	}
#endif
}

void FRideTogether::JoinCode(int32 Code)
{
#if PLATFORM_WINDOWS
	if (Steam)
	{
		Leave();
		Steam->FindLobby(Code);
		bEntering = true;
	}
#endif
}

void FRideTogether::Invite(uint64 Who)
{
#if PLATFORM_WINDOWS
	if (Steam)
	{
		Steam->Invite(Who);
		Asked.AddUnique(Who);
		ListedAt = -100.0;
	}
#endif
}

void FRideTogether::Leave()
{
	Session.leave();
	Junction.far = nullptr;
	Junction.through = 0;
	bHomely = false;
	Asked.Reset();
	bEntering = false;
	Nearby.Reset(); // the next one may need another port
	View.asking.clear();
	View.around.clear();
	View.code.clear();
	ListedAt = -100.0;
#if PLATFORM_WINDOWS
	if (Steam)
	{
		Steam->LeaveLobby();
	}
#endif
}
