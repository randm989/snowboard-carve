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

void FRideTogether::Update(bool bAtFriends)
{
	if (bNearby)
	{
		UpdateNearby(bAtFriends);
	}
	else
	{
		UpdateSteam(bAtFriends);
	}
	Session.step(FPlatformTime::Seconds());
	ShowPeople();
	Log();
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
	if (Session.stage() != board::Together::Alone)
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
	View.hint = Nearby || !bLooking ? "On the home network. Friends who have opened their hill show up here."
		: "Windows does not let the game onto the home network, so friends cannot be found.";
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
		View.hint = "Friends meet through Steam. Start Steam and this will wake up by itself.";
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
	View.ready = true;
	if (Steam->Chosen != 0)
	{
		const uint64 Lobby = Steam->Chosen;
		Steam->Chosen = 0;
		Join(Lobby);
	}
	if (const uint64 Host = Steam->TakeHost())
	{
		bEntering = false;
		Session.join(*Steam, Host, TCHAR_TO_UTF8(*Steam->GetName()), Now);
	}
	if (Steam->TakeFailure())
	{
		Leave();
		Say(TEXT("Steam could not bring you together"));
	}
	if (Session.stage() == board::Together::Alone && !bEntering && Steam->IsInLobby())
	{
		Steam->LeaveLobby(); // the session ended by itself
	}
	if (!bAtFriends || Now - ListedAt < 1.0)
	{
		return;
	}
	ListedAt = Now;
	View.asking.clear();
	for (const FSteamLink::FInvitation& Each : Steam->Invitations)
	{
		View.asking.push_back({Each.Lobby, board::Together::clean(TCHAR_TO_UTF8(*Each.Name))});
	}
	View.around.clear();
	if (Session.stage() == board::Together::Hosting)
	{
		for (const FSteamLink::FPerson& Each : Steam->GetFriends())
		{
			View.around.push_back({Each.Id, board::Together::clean(TCHAR_TO_UTF8(*Each.Name)), Asked.Contains(Each.Id)});
		}
	}
	View.hint = Session.stage() == board::Together::Hosting ? "Steam friends show up here once they have opened this menu too."
		: Session.stage() == board::Together::Alone ? "Leave this menu open while a friend asks you along." : "";
#else
	View.ready = false;
	View.hint = "Friends meet through Steam, which this version does not have.";
#endif
}

void FRideTogether::ShowPeople()
{
	View.stage = bEntering ? static_cast<int>(ui::FriendsView::Joining) : static_cast<int>(Session.stage());
	View.here.clear();
	View.color = Session.color();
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
		View.hint = "This hill is not quite the same as the host's. Do you both have the same version of the game?";
	}
	const double Since = FPlatformTime::Seconds() - Session.noted;
	View.news = Session.note;
	View.newsStrength = FMath::Clamp(5.0 - Since, 0.0, 1.0);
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
			Say(TEXT("Windows would not open a way in for friends"));
			return;
		}
		Session.host(*Nearby, TCHAR_TO_UTF8(*Name), CourseNumber, Course, Now);
	}
#if PLATFORM_WINDOWS
	else if (Steam)
	{
		Steam->OpenLobby();
		Session.host(*Steam, TCHAR_TO_UTF8(*Steam->GetName()), CourseNumber, Course, Now);
	}
#endif
	ListedAt = -100.0;
}

void FRideTogether::Join(uint64 Who)
{
	if (bNearby)
	{
		if (Nearby)
		{
			Session.join(*Nearby, Who, TCHAR_TO_UTF8(*Name), FPlatformTime::Seconds());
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
	Asked.Reset();
	bEntering = false;
	Nearby.Reset(); // the next one may need another port
	View.asking.clear();
	View.around.clear();
	ListedAt = -100.0;
#if PLATFORM_WINDOWS
	if (Steam)
	{
		Steam->LeaveLobby();
	}
#endif
}
