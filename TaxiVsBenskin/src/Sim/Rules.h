#pragma once
// =============================================================================
// Sim/Rules.h — Paramètres configurables AN2-J04 « Le taxi contre le benskin »
// Aucune dépendance rendu/fenêtre/réseau : testable en standalone.
// =============================================================================

#include <cstdint>

namespace nkentseu {
	namespace taxibenskin {
		namespace sim {

			static constexpr uint32_t kMaxPlayers = 3u;      // Taxi1 (0), Benskin (1), Taxi2 (2)
			static constexpr uint32_t kMaxClients = 12u;
			static constexpr uint32_t kMaxTrafficZones = 6u;
			static constexpr uint32_t kMaxPendingClaims = 16u;
			static constexpr uint32_t kMaxEventsPerTick = 32u;

			static constexpr float kWorldWidth = 1280.0f;
			static constexpr float kWorldHeight = 720.0f;
			static constexpr float kSimTickRateHz = 30.0f;
			static constexpr float kSimFixedDt = 1.0f / kSimTickRateHz;

			struct MatchRules {
					// Durée du match
					float matchDurationSec = 180.0f;

					// Taxi
					uint8_t taxiCapacity = 3u;
					float taxiMaxSpeed = 190.0f;
					float taxiAccel = 240.0f;
					float taxiTurnRate = 2.4f;           // rad/s
					float taxiJamPenalty = 0.70f;        // -70 % en bouchon dense
					float taxiPickupRadius = 46.0f;
					int32_t taxiInitialDeposit = 2500;   // FCFA à couvrir sur la soirée

					// Benskin
					uint8_t benskinCapacity = 1u;
					float benskinMaxSpeed = 220.0f;
					float benskinAccel = 360.0f;
					float benskinTurnRate = 3.6f;        // rad/s
					float benskinJamPenalty = 0.25f;     // -25 % en bouchon dense
					float benskinPickupRadius = 42.0f;

					// Embarquement / dépôt commun
					float stopSpeedThreshold = 25.0f;
					float dropoffRadius = 48.0f;
					float clientPatienceSec = 25.0f;
					float clientSpawnIntervalSec = 5.5f;
					uint8_t maxActiveClients = 6u;

					// Économie & négociation
					float baseFareFlat = 200.0f;
					float baseFarePerPixel = 1.2f;
					float rushHourFareBonus = 0.5f;      // +50 % à congestion 1.0
					float negotiateTimeoutSec = 4.0f;
					float prudentMultiplier = 0.90f;
					float fairMultiplier = 1.00f;
					float greedyMultiplier = 1.30f;
					float counterMultiplier = 1.05f;
					uint8_t prudentAcceptPct = 100u;
					uint8_t fairAcceptPct = 90u;
					uint8_t greedyAcceptPct = 55u;

					// Peur du passager (benskin)
					float fearInitial = 10.0f;
					float fearHighSpeedRatio = 0.80f;
					float fearCalmSpeedRatio = 0.55f;
					float fearRisePerSec = 12.0f;
					float fearJamRisePerSec = 18.0f;
					float fearCalmDropPerSec = 10.0f;
					float fearHardBrakeBurst = 8.0f;
					float fearTipThreshold = 40.0f;      // < 40 -> +20 %
					float fearPenaltyThreshold = 80.0f;  // >= 80 -> -20 %
					int32_t cancelPenalty = 100;         // annulation si peur = 100

					// Audio spatialisé
					float audioPanRangeX = 480.0f;
			};

		} // namespace sim
	} // namespace taxibenskin
} // namespace nkentseu
