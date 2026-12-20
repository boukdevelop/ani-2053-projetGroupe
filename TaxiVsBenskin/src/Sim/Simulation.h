#pragma once
// =============================================================================
// Sim/Simulation.h — Simulation autoritaire pure (1v1, prête pour 3 joueurs)
// =============================================================================

#include "Sim/Rules.h"
#include "Sim/Types.h"

namespace nkentseu {
	namespace taxibenskin {
		namespace sim {

			class Simulation {
				public:
					explicit Simulation(const MatchRules &rules = MatchRules{});

					/// Initialise / réinitialise un match.
					/// @param seed         graine PRNG hôte (déterministe)
					/// @param enableTaxi2  false en 1v1, true en trinôme
					void Reset(uint32_t seed, bool enableTaxi2 = false);

					/// Enregistre la commande de conduite d'un joueur.
					void SetInput(uint8_t slot, const PlayerInput &input);

					/// Soumet une demande de prise en charge à arbitrer en fin de tick.
					bool SubmitClaim(uint8_t slot, uint32_t clientId);

					/// Soumet une offre de négociation pour un client attribué à `slot`.
					bool SubmitOffer(uint8_t slot, uint32_t clientId, OfferTier tier);

					/// Force la création d'un client (utile pour les tests / tutoriel).
					uint32_t SpawnClientManual(Vec2 pickup, Vec2 dropoff, float patienceSec = -1.0f);

					/// Avance la simulation d'un pas fixe.
					void Step(float dt);

					// ── Accesseurs ──────────────────────────────────────────────
					const MatchRules &Rules() const noexcept { return mRules; }
					uint32_t Tick() const noexcept { return mTick; }
					float MatchTime() const noexcept { return mMatchTime; }
					float RemainingTime() const noexcept {
						const float r = mRules.matchDurationSec - mMatchTime;
						return r > 0.0f ? r : 0.0f;
					}
					bool IsFinished() const noexcept { return mFinished; }
					float GlobalCongestion() const noexcept { return mGlobalCongestion; }

					const Vehicle &GetVehicle(uint8_t slot) const noexcept { return mVehicles[slot]; }
					Vehicle &GetVehicleMut(uint8_t slot) noexcept { return mVehicles[slot]; }

					const Client *GetClients() const noexcept { return mClients; }
					const Client *FindClient(uint32_t clientId) const noexcept;
					Client *FindClientMut(uint32_t clientId) noexcept;

					const TrafficZone *GetTrafficZones() const noexcept { return mTrafficZones; }

					// Résultats émis pendant le dernier Step()
					uint32_t LastVerdictCount() const noexcept { return mVerdictCount; }
					const ClaimVerdict *LastVerdicts() const noexcept { return mVerdicts; }

					uint32_t LastEventCount() const noexcept { return mEventCount; }
					const TripEvent *LastEvents() const noexcept { return mEvents; }

					/// Retourne le slot gagnant (ou 0xFF en cas d'égalité stricte).
					uint8_t WinnerSlot() const noexcept;

					/// Calcule l'intensité de bouchon [0..1] à une position donnée.
					float CongestionAt(Vec2 pos) const noexcept;

					/// Helper audio : panoramique stéréo [-1 (gauche) .. +1 (droite)].
					float ComputeStereoPan(float sourceX, float listenerX) const noexcept;

				private:
					// PRNG déterministe (xorshift32)
					uint32_t NextRand();
					float NextRand01();

					void InitTrafficZones();
					void UpdateRushHour();
					void UpdateVehicles(float dt);
					void ResolveClaims();
					void UpdateClients(float dt);
					void SpawnRandomClient();
					int32_t ComputeBaseFare(Vec2 pickup, Vec2 dropoff) const noexcept;
					void PushVerdict(const ClaimVerdict &v);
					void PushEvent(const TripEvent &e);

					MatchRules mRules;
					uint32_t mRngState = 1u;
					uint32_t mTick = 0u;
					float mMatchTime = 0.0f;
					float mSpawnTimer = 0.0f;
					float mGlobalCongestion = 0.15f;
					bool mFinished = false;
					uint32_t mNextClientId = 1u;
					uint32_t mClaimArrivalCounter = 0u;

					Vehicle mVehicles[kMaxPlayers];
					Client mClients[kMaxClients];
					TrafficZone mTrafficZones[kMaxTrafficZones];

					PendingClaim mPendingClaims[kMaxPendingClaims];
					uint32_t mPendingClaimCount = 0u;

					ClaimVerdict mVerdicts[kMaxPendingClaims];
					uint32_t mVerdictCount = 0u;

					TripEvent mEvents[kMaxEventsPerTick];
					uint32_t mEventCount = 0u;
			};

		} // namespace sim
	} // namespace taxibenskin
} // namespace nkentseu
