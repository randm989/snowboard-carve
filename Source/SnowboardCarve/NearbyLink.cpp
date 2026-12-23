#include "NearbyLink.h"

#include "IPAddress.h"

TUniquePtr<FNearbyLink> FNearbyLink::OpenHost(const FString& Extra)
{
	for (const int32 Port : HostPorts)
	{
		if (TUniquePtr<FNearbyLink> Link = Open(Port, Extra))
		{
			UE_LOG(LogTemp, Display, TEXT("Riding together: hosting on port %d"), Port);
			return Link;
		}
		UE_LOG(LogTemp, Display, TEXT("Riding together: port %d cannot be had"), Port);
	}
	UE_LOG(LogTemp, Warning, TEXT("Riding together: no port opens, so nobody can join over the home network"));
	return nullptr;
}

TUniquePtr<FNearbyLink> FNearbyLink::Open(int32 Port, const FString& Extra)
{
	ISocketSubsystem* Sockets = ISocketSubsystem::Get(PLATFORM_SOCKETSUBSYSTEM);
	if (!Sockets)
	{
		return nullptr;
	}
	TUniquePtr<FNearbyLink> Link = MakeUnique<FNearbyLink>();
	Link->Socket = Sockets->CreateUniqueSocket(NAME_DGram, TEXT("Riding together"), FNetworkProtocolTypes::IPv4);
	Link->Other = Sockets->CreateInternetAddr(FNetworkProtocolTypes::IPv4);
	if (!Link->Socket || !Link->Other)
	{
		return nullptr;
	}
	int32 Size = 0;
	Link->Socket->SetReceiveBufferSize(1 << 20, Size); // a hill takes seconds to build, and nobody reads meanwhile
	Link->Socket->SetNonBlocking(true);
	Link->Socket->SetBroadcast(true);
	Link->Other->SetAnyAddress();
	Link->Other->SetPort(Port);
	if (!Link->Socket->Bind(*Link->Other))
	{
		return nullptr;
	}
	bool bValid = false;
	Link->Other->SetIp(*Extra, bValid);
	if (bValid && !Extra.IsEmpty())
	{
		Link->Other->GetIp(Link->ExtraIp);
	}
	return Link;
}

void FNearbyLink::SendTo(uint32 Ip, int32 Port, const board::Bytes& Packet)
{
	Other->SetIp(Ip);
	Other->SetPort(Port);
	int32 Sent = 0;
	Socket->SendTo(Packet.data(), static_cast<int32>(Packet.size()), Sent, *Other);
}

void FNearbyLink::send(uint64_t To, const board::Bytes& Packet)
{
	if (To != everybody)
	{
		SendTo(static_cast<uint32>(To >> 16), static_cast<int32>(To & 0xffff), Packet);
		return;
	}
	for (const int32 Port : HostPorts)
	{
		SendTo(0xffffffff, Port, Packet);
		SendTo(0x7f000001, Port, Packet); // another copy on this computer
		if (ExtraIp != 0)
		{
			SendTo(ExtraIp, Port, Packet);
		}
	}
}

bool FNearbyLink::receive(uint64_t& From, board::Bytes& Packet)
{
	uint32 Waiting = 0;
	// Windows reports a computer that has gone as a failed read, with good packets behind it.
	for (int32 Try = 0; Try < 64 && Socket->HasPendingData(Waiting); ++Try)
	{
		uint8 Data[2048];
		int32 Size = 0;
		if (Socket->RecvFrom(Data, sizeof(Data), Size, *Other) && Size > 0)
		{
			uint32 Ip = 0;
			Other->GetIp(Ip);
			From = static_cast<uint64_t>(Ip) << 16 | static_cast<uint64_t>(Other->GetPort());
			Packet.assign(Data, Data + Size);
			return true;
		}
	}
	return false;
}
