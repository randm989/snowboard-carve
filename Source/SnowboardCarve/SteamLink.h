#pragma once

#include "CoreMinimal.h"
#include "Wire.h"

#if PLATFORM_WINDOWS

THIRD_PARTY_INCLUDES_START
#include "steam/steam_api.h"
#include "steam/isteamnetworkingmessages.h"
#include "steam/isteamnetworkingutils.h"
THIRD_PARTY_INCLUDES_END

class FSteamClientInstanceHandler;

/**
 * Packets between friends through Steam, which finds the way between homes. An address is a SteamID.
 * They meet in a lobby that Steam shows to nobody. Whoever was asked can come, and whoever knows its code.
 */
class FSteamLink : public board::Link
{
public:
	struct FPerson
	{
		uint64 Id = 0;
		FString Name;
	};
	struct FInvitation
	{
		uint64 Lobby = 0;
		uint64 From = 0;
		FString Name;
	};

	/** Null while Steam is not running. */
	static TUniquePtr<FSteamLink> Open();
	virtual ~FSteamLink() override;

	/** Once a frame: Steam's news comes in here. */
	void Update();

	virtual void send(uint64_t To, const board::Bytes& Packet) override;
	virtual bool receive(uint64_t& From, board::Bytes& Packet) override;

	FString GetName() const;
	/** Friends who have the game open now. */
	TArray<FPerson> GetFriends() const;

	void OpenLobby();
	void EnterLobby(uint64 Lobby);
	/** Looks for the lobby with this code and goes in. */
	void FindLobby(int32 Code);
	/** That of the lobby we are in, or empty. */
	FString GetCode() const;
	void LeaveLobby();
	bool IsInLobby() const { return Lobby.IsValid(); }
	void Invite(uint64 Friend);
	/** The host of the lobby that was entered, once. 0 until then. */
	uint64 TakeHost();
	/** Why the lobby could not be made or entered, once. Empty while all is well. */
	FString TakeFailure();

	TArray<FInvitation> Invitations;
	/** A lobby chosen in Steam itself rather than in the game's menu, or 0. The one who reads it sets it back. */
	uint64 Chosen = 0;

private:
	FSteamLink() = default;
	bool IsMember(const CSteamID& Who) const;

	void OnCreated(LobbyCreated_t* Result, bool bFailed);
	void OnEntered(LobbyEnter_t* Result, bool bFailed);
	void OnFound(LobbyMatchList_t* Result, bool bFailed);
	void OnInvited(LobbyInvite_t* Invitation);
	void OnChosen(GameLobbyJoinRequested_t* Request);
	void OnSession(SteamNetworkingMessagesSessionRequest_t* Request);

	TSharedPtr<FSteamClientInstanceHandler> Client; // keeps Steam open. First, so that it goes last
	CCallResult<FSteamLink, LobbyCreated_t> Creating;
	CCallResult<FSteamLink, LobbyEnter_t> Entering;
	CCallResult<FSteamLink, LobbyMatchList_t> Finding;
	CCallback<FSteamLink, LobbyInvite_t> Invited{this, &FSteamLink::OnInvited};
	CCallback<FSteamLink, GameLobbyJoinRequested_t> ChosenThere{this, &FSteamLink::OnChosen};
	CCallback<FSteamLink, SteamNetworkingMessagesSessionRequest_t> Session{this, &FSteamLink::OnSession};
	CSteamID Lobby;
	uint64 Host = 0;
	FString Failure;
	TArray<SteamNetworkingIdentity> Knocking; // who has something to say, and is not known to be in the lobby yet
	TArray<uint64> ToInvite;				  // while the lobby is being made
};

#endif
