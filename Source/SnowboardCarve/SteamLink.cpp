#include "SteamLink.h"

#if PLATFORM_WINDOWS

#include "HAL/PlatformMisc.h"
#include "SteamSharedModule.h"
#include "Together.h"

namespace
{
	// Valve's own example game, which anybody may test with. Replace it with the game's own once it has one.
	const TCHAR* TestAppId = TEXT("480");
	constexpr int32 Channel = 0;
	// What the code is kept under. Others test with Valve's game too, so it says whose it is.
	const char* CodeKey = "heelside_code";
	const TCHAR* NoConnection = TEXT("Steam couldn't connect you");
}

TUniquePtr<FSteamLink> FSteamLink::Open()
{
	if (!FSteamSharedModule::IsAvailable() || !FSteamSharedModule::Get().AreSteamDllsLoaded())
	{
		return nullptr;
	}
	// Steam sets these when it starts a game itself. Otherwise it has to be told which game this is.
	if (FPlatformMisc::GetEnvironmentVariable(TEXT("SteamAppId")).IsEmpty())
	{
		FPlatformMisc::SetEnvironmentVar(TEXT("SteamAppId"), TestAppId);
		FPlatformMisc::SetEnvironmentVar(TEXT("SteamGameId"), TestAppId);
	}
	const TSharedPtr<FSteamClientInstanceHandler> Client = FSteamSharedModule::Get().ObtainSteamClientInstanceHandle();
	if (!Client.IsValid() || !Client->IsInitialized() || !SteamUser() || !SteamFriends() || !SteamMatchmaking() || !SteamNetworkingMessages() || !SteamNetworkingUtils())
	{
		return nullptr;
	}
	TUniquePtr<FSteamLink> Link(new FSteamLink());
	Link->Client = Client;
	SteamNetworkingUtils()->InitRelayNetworkAccess(); // takes a few seconds, so before anybody waits for it
	return Link;
}

FSteamLink::~FSteamLink()
{
	LeaveLobby();
}

void FSteamLink::Update()
{
	SteamAPI_RunCallbacks();
	Knocking.RemoveAll([this](const SteamNetworkingIdentity& Who)
	{
		return IsMember(Who.GetSteamID()) && SteamNetworkingMessages()->AcceptSessionWithUser(Who);
	});
}

void FSteamLink::send(uint64_t To, const board::Bytes& Packet)
{
	if (To == everybody)
	{
		return;
	}
	SteamNetworkingIdentity Who;
	Who.SetSteamID64(To);
	SteamNetworkingMessages()->SendMessageToUser(Who, Packet.data(), static_cast<uint32>(Packet.size()), k_nSteamNetworkingSend_UnreliableNoNagle | k_nSteamNetworkingSend_AutoRestartBrokenSession, Channel);
}

bool FSteamLink::receive(uint64_t& From, board::Bytes& Packet)
{
	SteamNetworkingMessage_t* Message = nullptr;
	while (SteamNetworkingMessages()->ReceiveMessagesOnChannel(Channel, &Message, 1) > 0)
	{
		From = Message->m_identityPeer.GetSteamID64();
		const uint8* Data = static_cast<const uint8*>(Message->m_pData);
		const bool bGood = From != 0 && Message->m_cbSize > 0 && Message->m_cbSize <= 4096;
		if (bGood)
		{
			Packet.assign(Data, Data + Message->m_cbSize);
		}
		Message->Release();
		if (bGood)
		{
			return true;
		}
	}
	return false;
}

FString FSteamLink::GetName() const
{
	return UTF8_TO_TCHAR(SteamFriends()->GetPersonaName());
}

TArray<FSteamLink::FPerson> FSteamLink::GetFriends() const
{
	TArray<FPerson> Found;
	const int32 Count = SteamFriends()->GetFriendCount(k_EFriendFlagImmediate);
	for (int32 Index = 0; Index < Count; ++Index)
	{
		const CSteamID Friend = SteamFriends()->GetFriendByIndex(Index, k_EFriendFlagImmediate);
		FriendGameInfo_t Game;
		if (SteamFriends()->GetFriendGamePlayed(Friend, &Game) && Game.m_gameID.AppID() == SteamUtils()->GetAppID() && !IsMember(Friend))
		{
			Found.Add({Friend.ConvertToUint64(), UTF8_TO_TCHAR(SteamFriends()->GetFriendPersonaName(Friend))});
		}
	}
	return Found;
}

void FSteamLink::OpenLobby()
{
	LeaveLobby();
	Creating.Set(SteamMatchmaking()->CreateLobby(k_ELobbyTypeInvisible, board::Together::seats), this, &FSteamLink::OnCreated);
}

void FSteamLink::EnterLobby(uint64 Which)
{
	LeaveLobby();
	Invitations.RemoveAll([Which](const FInvitation& Each) { return Each.Lobby == Which; });
	Entering.Set(SteamMatchmaking()->JoinLobby(CSteamID(Which)), this, &FSteamLink::OnEntered);
}

void FSteamLink::FindLobby(int32 Code)
{
	LeaveLobby();
	SteamMatchmaking()->AddRequestLobbyListStringFilter(CodeKey, TCHAR_TO_UTF8(*FString::Printf(TEXT("%05d"), Code)), k_ELobbyComparisonEqual);
	SteamMatchmaking()->AddRequestLobbyListDistanceFilter(k_ELobbyDistanceFilterWorldwide);
	Finding.Set(SteamMatchmaking()->RequestLobbyList(), this, &FSteamLink::OnFound);
}

FString FSteamLink::GetCode() const
{
	return Lobby.IsValid() ? FString(UTF8_TO_TCHAR(SteamMatchmaking()->GetLobbyData(Lobby, CodeKey))) : FString();
}

void FSteamLink::LeaveLobby()
{
	Creating.Cancel();
	Finding.Cancel();
	Entering.Cancel();
	if (Lobby.IsValid())
	{
		SteamMatchmaking()->LeaveLobby(Lobby);
	}
	Lobby = CSteamID();
	Host = 0;
	Failure.Reset();
	Knocking.Reset();
	ToInvite.Reset();
}

void FSteamLink::Invite(uint64 Friend)
{
	if (Lobby.IsValid())
	{
		SteamMatchmaking()->InviteUserToLobby(Lobby, CSteamID(Friend));
	}
	else
	{
		ToInvite.AddUnique(Friend);
	}
}

uint64 FSteamLink::TakeHost()
{
	const uint64 Found = Host;
	Host = 0;
	return Found;
}

FString FSteamLink::TakeFailure()
{
	return MoveTemp(Failure);
}

bool FSteamLink::IsMember(const CSteamID& Who) const
{
	const int32 Count = Lobby.IsValid() ? SteamMatchmaking()->GetNumLobbyMembers(Lobby) : 0;
	for (int32 Index = 0; Index < Count; ++Index)
	{
		if (SteamMatchmaking()->GetLobbyMemberByIndex(Lobby, Index) == Who)
		{
			return true;
		}
	}
	return false;
}

void FSteamLink::OnCreated(LobbyCreated_t* Result, bool bFailed)
{
	if (bFailed || Result->m_eResult != k_EResultOK)
	{
		UE_LOG(LogTemp, Warning, TEXT("Steam could not make a lobby (%d)."), bFailed ? -1 : static_cast<int32>(Result->m_eResult));
		Failure = NoConnection;
		return;
	}
	Lobby = CSteamID(Result->m_ulSteamIDLobby);
	SteamMatchmaking()->SetLobbyData(Lobby, CodeKey, TCHAR_TO_UTF8(*FString::Printf(TEXT("%05u"), FGuid::NewGuid().A % 100000u)));
	for (const uint64 Friend : ToInvite)
	{
		SteamMatchmaking()->InviteUserToLobby(Lobby, CSteamID(Friend));
	}
	ToInvite.Reset();
}

void FSteamLink::OnEntered(LobbyEnter_t* Result, bool bFailed)
{
	if (bFailed || Result->m_EChatRoomEnterResponse != k_EChatRoomEnterResponseSuccess)
	{
		UE_LOG(LogTemp, Warning, TEXT("Steam did not let us into the lobby (%d)."), bFailed ? -1 : static_cast<int32>(Result->m_EChatRoomEnterResponse));
		Failure = NoConnection;
		return;
	}
	Lobby = CSteamID(Result->m_ulSteamIDLobby);
	Host = SteamMatchmaking()->GetLobbyOwner(Lobby).ConvertToUint64();
}

void FSteamLink::OnFound(LobbyMatchList_t* Result, bool bFailed)
{
	if (bFailed || Result->m_nLobbiesMatching == 0)
	{
		Failure = bFailed ? NoConnection : TEXT("Nobody's hill has that code, or it's full"); // Steam leaves out full ones
		return;
	}
	EnterLobby(SteamMatchmaking()->GetLobbyByIndex(0).ConvertToUint64());
}

void FSteamLink::OnInvited(LobbyInvite_t* Invitation)
{
	if (CGameID(Invitation->m_ulGameID).AppID() != SteamUtils()->GetAppID())
	{
		return;
	}
	const uint64 From = Invitation->m_ulSteamIDUser;
	Invitations.RemoveAll([From](const FInvitation& Each) { return Each.From == From; }); // only the latest still counts
	Invitations.Add({Invitation->m_ulSteamIDLobby, From, UTF8_TO_TCHAR(SteamFriends()->GetFriendPersonaName(CSteamID(From)))});
}

void FSteamLink::OnChosen(GameLobbyJoinRequested_t* Request)
{
	Chosen = Request->m_steamIDLobby.ConvertToUint64();
}

void FSteamLink::OnSession(SteamNetworkingMessagesSessionRequest_t* Request)
{
	const SteamNetworkingIdentity Who = Request->m_identityRemote;
	Knocking.RemoveAll([&Who](const SteamNetworkingIdentity& Each) { return Each == Who; });
	if (Knocking.Num() < 32)
	{
		Knocking.Add(Who); // Update lets them in
	}
}

#endif
