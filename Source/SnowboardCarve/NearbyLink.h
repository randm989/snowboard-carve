#pragma once

#include "CoreMinimal.h"
#include "SocketSubsystem.h"
#include "Sockets.h"
#include "Wire.h"

/** Packets between computers on the same network, for trying things out without Steam. An address is the IP and the port, in one number. */
class FNearbyLink : public board::Link
{
public:
	static constexpr int32 HostPort = 47787;

	/** Null if the port is taken. A port of 0 takes any. Extra is one more IP to look for hosts at, for networks that do not pass a call to everybody on. */
	static TUniquePtr<FNearbyLink> Open(int32 Port, const FString& Extra);

	virtual void send(uint64_t To, const board::Bytes& Packet) override;
	virtual bool receive(uint64_t& From, board::Bytes& Packet) override;

private:
	void SendTo(uint32 Ip, int32 Port, const board::Bytes& Packet);

	FUniqueSocket Socket;
	TSharedPtr<FInternetAddr> Other; // used again for every packet
	uint32 ExtraIp = 0;
};
