#pragma once
// =============================================================================
// Sim/Types.h — Structures métier pures de la simulation AN2-J04
// =============================================================================

#include "Sim/Rules.h"
#include <cstdint>

namespace nkentseu {
	namespace taxibenskin {
		namespace sim {

			struct Vec2 {
					float x = 0.0f;
					float y = 0.0f;
			};

			enum class VehicleRole : uint8_t {
				Taxi = 0,
				Benskin = 1
			};

			enum class ClientState : uint8_t {
				Empty = 0,        // Slot inutilisé
				Available = 1,    // Visible par tous, peut être réclamé
				Assigned = 2,     // Attribué à un joueur (négociation en cours)
				PickedUp = 3,     // À bord du véhicule
				Delivered = 4,    // Course terminée
				Expired = 5,      // Patience écoulée
				Cancelled = 6     // Annulé (peur = 100 ou refus)
			};

			enum class OfferTier : uint8_t {
				Prudent = 0,        // × 0.90 (100 %)
				Fair = 1,           // × 1.00 (90 %)
				Greedy = 2,         // × 1.30 (55 %)
				AcceptCounter = 3,  // Accepte la contre-offre × 1.05
				Decline = 4         // Abandonne la négociation
			};

			enum class ClaimDenyReason : uint8_t {
				None = 0,
				ClientNotAvailable = 1,
				AlreadyClaimed = 2,
				VehicleFull = 3,
				VehicleNotStopped = 4,
				TooFar = 5,
				InvalidPlayer = 6
			};

			enum class TripEventKind : uint8_t {
				None = 0,
				PickedUp = 1,
				Delivered = 2,
				CancelledByFear = 3,
				Expired = 4,
				NegotiationCounter = 5,
				NegotiationRejected = 6
			};

			struct PlayerInput {
					float throttle = 0.0f; // [-1, 1]
					float steer = 0.0f;    // [-1, 1]
					bool brake = false;
					bool horn = false;
			};

			struct Vehicle {
					bool active = false;
					uint8_t slot = 0;
					VehicleRole role = VehicleRole::Taxi;
					Vec2 pos{};
					float angle = 0.0f;     // radians
					float speed = 0.0f;     // px/s
					uint8_t passengerCount = 0;
					uint8_t maxCapacity = 3;

					// Économie
					int32_t grossEarnings = 0;
					int32_t tips = 0;
					int32_t penalties = 0;
					int32_t depositRemaining = 0;
					uint32_t tripsCompleted = 0;
					uint32_t tripsCancelled = 0;

					// Dernier input appliqué
					PlayerInput lastInput{};

					int32_t NetScore() const noexcept {
						return grossEarnings + tips - depositRemaining - penalties;
					}
			};

			struct Client {
					uint32_t id = 0;
					uint32_t stateVersion = 0;
					ClientState state = ClientState::Empty;
					Vec2 pickupPos{};
					Vec2 dropoffPos{};
					float patienceRemaining = 0.0f;
					float negotiateRemaining = 0.0f;
					int32_t baseFare = 0;
					int32_t agreedFare = 0;
					int32_t counterOffer = 0;
					bool hasCounterOffer = false;
					uint8_t assignedSlot = 0xFF;
					float fear = 0.0f; // Utilisé quand le client est dans un benskin
			};

			struct TrafficZone {
					Vec2 center{};
					float radius = 90.0f;
					float intensity = 0.0f; // [0..1]
			};

			struct PendingClaim {
					uint32_t clientId = 0;
					uint8_t playerSlot = 0;
					uint32_t arrivalOrder = 0;
			};

			struct ClaimVerdict {
					uint32_t clientId = 0;
					uint8_t playerSlot = 0;
					bool approved = false;
					ClaimDenyReason reason = ClaimDenyReason::None;
					uint32_t stateVersion = 0;
			};

			struct TripEvent {
					TripEventKind kind = TripEventKind::None;
					uint32_t clientId = 0;
					uint8_t playerSlot = 0;
					int32_t amount = 0;
					int32_t tip = 0;
			};

		} // namespace sim
	} // namespace taxibenskin
} // namespace nkentseu
