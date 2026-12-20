#pragma once
// =============================================================================
// Net/Protocol.h — Format filaire AN2-J04 (aligné sur docs/PROTOCOLE_RESEAU.md)
// Encodage : #pragma pack(push, 1), little-endian (x86_64 / ARM64).
// =============================================================================

#include "Sim/Rules.h"
#include "Sim/Types.h"
#include <cstdint>

namespace nkentseu {
	namespace taxibenskin {
		namespace netproto {

			static constexpr uint16_t kProtoMagic = 0x5442u; // "TB"
			static constexpr uint8_t kProtoVersion = 1u;
			static constexpr uint16_t kDefaultGamePort = 7777u;
			static constexpr uint16_t kDiscoveryPort = 7778u;

			enum class NetMsgType : uint8_t {
				Hello = 1,
				AssignRole = 2,
				MatchStart = 3,
				MatchEnd = 4,
				Input = 5,
				ClaimRequest = 6,
				ClaimResult = 7,
				NegotiateOffer = 8,
				NegotiateResult = 9,
				TripEvent = 10,
				Snapshot = 11,
				HornEvent = 12
			};

#pragma pack(push, 1)

			struct PktHeader {
					uint16_t magic = kProtoMagic;
					uint8_t version = kProtoVersion;
					uint8_t type = 0u;
					uint32_t seq = 0u;
					uint32_t tick = 0u;
			};

			struct PktHello {
					PktHeader header;
					char name[24];
					uint8_t preferredRole; // 0 = Taxi, 1 = Benskin, 2 = Any
			};

			struct PktAssignRole {
					PktHeader header;
					uint8_t slot;          // 0..2
					uint8_t role;          // VehicleRole
					uint32_t matchSeed;
			};

			struct PktMatchStart {
					PktHeader header;
					uint32_t matchSeed;
					uint8_t playerCount;   // 2 (1v1) ou 3 (trinôme)
					float matchDurationSec;
			};

			struct PktMatchEnd {
					PktHeader header;
					uint8_t winnerSlot;    // 0xFF = égalité
					int32_t netScores[sim::kMaxPlayers];
			};

			struct PktInput {
					PktHeader header;
					uint8_t slot;
					float throttle;
					float steer;
					uint8_t flags;         // bit 0 = brake, bit 1 = horn
			};

			struct PktClaimRequest {
					PktHeader header;
					uint8_t slot;
					uint32_t clientId;
			};

			struct PktClaimResult {
					PktHeader header;
					uint32_t clientId;
					uint8_t playerSlot;
					uint8_t approved;      // 0/1
					uint8_t denyReason;    // sim::ClaimDenyReason
					uint32_t stateVersion;
			};

			struct PktNegotiateOffer {
					PktHeader header;
					uint8_t slot;
					uint32_t clientId;
					uint8_t tier;          // sim::OfferTier
			};

			struct PktNegotiateResult {
					PktHeader header;
					uint32_t clientId;
					uint8_t playerSlot;
					uint8_t accepted;      // 0/1
					int32_t fareOrCounter;
					uint32_t stateVersion;
			};

			struct PktTripEvent {
					PktHeader header;
					uint8_t kind;          // sim::TripEventKind
					uint32_t clientId;
					uint8_t playerSlot;
					int32_t amount;
					int32_t tip;
			};

			struct NetVehicleState {
					uint8_t active;
					uint8_t role;
					float x;
					float y;
					float angle;
					float speed;
					uint8_t passengerCount;
					int32_t grossEarnings;
					int32_t tips;
					int32_t depositRemaining;
					int32_t penalties;
			};

			struct NetClientState {
					uint32_t id;
					uint32_t stateVersion;
					uint8_t state;
					uint8_t assignedSlot;
					float pickupX;
					float pickupY;
					float dropoffX;
					float dropoffY;
					int32_t baseFare;
					int32_t agreedFare;
					float fear;
					float patienceRemaining;
			};

			struct PktSnapshot {
					PktHeader header;
					float matchTime;
					float globalCongestion;
					float zoneIntensity[sim::kMaxTrafficZones];
					NetVehicleState vehicles[sim::kMaxPlayers];
					uint8_t clientCount;
					NetClientState clients[sim::kMaxClients];
			};

			struct PktHornEvent {
					PktHeader header;
					uint8_t slot;
					float x;
					float y;
			};

#pragma pack(pop)

			static_assert(sizeof(PktHeader) == 12, "PktHeader size mismatch");
			static_assert(sizeof(PktClaimRequest) == 17, "PktClaimRequest size mismatch");
			static_assert(sizeof(PktClaimResult) == 23, "PktClaimResult size mismatch");
			static_assert(sizeof(PktSnapshot) < 1380, "PktSnapshot doit tenir dans un datagramme RUDP sans fragmentation");

			inline bool ValidateHeader(const PktHeader &h, NetMsgType expectedType) noexcept {
				return h.magic == kProtoMagic &&
					   h.version == kProtoVersion &&
					   h.type == static_cast<uint8_t>(expectedType);
			}

		} // namespace netproto
	} // namespace taxibenskin
} // namespace nkentseu
