// =============================================================================
// Sim/Simulation.cpp — Implémentation de la simulation pure AN2-J04
// =============================================================================

#include "Sim/Simulation.h"
#include <cmath>

namespace nkentseu {
	namespace taxibenskin {
		namespace sim {

			namespace {
				float ClampF(float v, float lo, float hi) noexcept {
					if (v < lo) return lo;
					if (v > hi) return hi;
					return v;
				}

				float DistSq(Vec2 a, Vec2 b) noexcept {
					const float dx = a.x - b.x;
					const float dy = a.y - b.y;
					return dx * dx + dy * dy;
				}

				float Dist(Vec2 a, Vec2 b) noexcept {
					return std::sqrt(DistSq(a, b));
				}

				int32_t RoundTo50(float v) noexcept {
					const int32_t rounded = static_cast<int32_t>((v + 25.0f) / 50.0f) * 50;
					return rounded > 50 ? rounded : 50;
				}

				// Points de prise/dépôt répartis sur la grille urbaine
				constexpr Vec2 kCitySpots[] = {
					{140.0f, 120.0f}, {420.0f, 120.0f}, {860.0f, 120.0f}, {1140.0f, 120.0f},
					{140.0f, 360.0f}, {480.0f, 360.0f}, {800.0f, 360.0f}, {1140.0f, 360.0f},
					{140.0f, 600.0f}, {420.0f, 600.0f}, {860.0f, 600.0f}, {1140.0f, 600.0f},
				};
				constexpr uint32_t kNumCitySpots = static_cast<uint32_t>(sizeof(kCitySpots) / sizeof(kCitySpots[0]));
			} // namespace

			Simulation::Simulation(const MatchRules &rules) : mRules(rules) {
				Reset(0xC0FFEEu, false);
			}

			uint32_t Simulation::NextRand() {
				uint32_t x = mRngState;
				x ^= x << 13;
				x ^= x >> 17;
				x ^= x << 5;
				mRngState = x;
				return x;
			}

			float Simulation::NextRand01() {
				return static_cast<float>(NextRand() & 0xFFFFFFu) / static_cast<float>(0x1000000u);
			}

			void Simulation::InitTrafficZones() {
				mTrafficZones[0] = {{360.0f, 360.0f}, 115.0f, 0.15f};
				mTrafficZones[1] = {{640.0f, 360.0f}, 130.0f, 0.15f};
				mTrafficZones[2] = {{920.0f, 360.0f}, 115.0f, 0.15f};
				mTrafficZones[3] = {{640.0f, 160.0f}, 95.0f, 0.10f};
				mTrafficZones[4] = {{640.0f, 560.0f}, 95.0f, 0.10f};
				mTrafficZones[5] = {{300.0f, 180.0f}, 85.0f, 0.10f};
			}

			void Simulation::Reset(uint32_t seed, bool enableTaxi2) {
				mRngState = (seed == 0u) ? 1u : seed;
				mTick = 0u;
				mMatchTime = 0.0f;
				mSpawnTimer = 1.0f;
				mGlobalCongestion = 0.15f;
				mFinished = false;
				mNextClientId = 1u;
				mClaimArrivalCounter = 0u;
				mPendingClaimCount = 0u;
				mVerdictCount = 0u;
				mEventCount = 0u;

				for (uint32_t i = 0; i < kMaxPlayers; ++i) {
					mVehicles[i] = Vehicle{};
					mVehicles[i].slot = static_cast<uint8_t>(i);
				}

				// Slot 0 : Taxi1 (hôte)
				mVehicles[0].active = true;
				mVehicles[0].role = VehicleRole::Taxi;
				mVehicles[0].pos = {260.0f, 360.0f};
				mVehicles[0].maxCapacity = mRules.taxiCapacity;
				mVehicles[0].depositRemaining = mRules.taxiInitialDeposit;

				// Slot 1 : Benskin (client 1)
				mVehicles[1].active = true;
				mVehicles[1].role = VehicleRole::Benskin;
				mVehicles[1].pos = {1020.0f, 360.0f};
				mVehicles[1].angle = 3.14159265f;
				mVehicles[1].maxCapacity = mRules.benskinCapacity;
				mVehicles[1].depositRemaining = 0;

				// Slot 2 : Taxi2 (trinôme)
				if (enableTaxi2) {
					mVehicles[2].active = true;
					mVehicles[2].role = VehicleRole::Taxi;
					mVehicles[2].pos = {640.0f, 600.0f};
					mVehicles[2].angle = -1.5707963f;
					mVehicles[2].maxCapacity = mRules.taxiCapacity;
					mVehicles[2].depositRemaining = mRules.taxiInitialDeposit;
				}

				for (uint32_t i = 0; i < kMaxClients; ++i) {
					mClients[i] = Client{};
				}

				InitTrafficZones();
				UpdateRushHour();
			}

			void Simulation::SetInput(uint8_t slot, const PlayerInput &input) {
				if (slot >= kMaxPlayers || !mVehicles[slot].active) return;
				mVehicles[slot].lastInput.throttle = ClampF(input.throttle, -1.0f, 1.0f);
				mVehicles[slot].lastInput.steer = ClampF(input.steer, -1.0f, 1.0f);
				mVehicles[slot].lastInput.brake = input.brake;
				mVehicles[slot].lastInput.horn = input.horn;
			}

			bool Simulation::SubmitClaim(uint8_t slot, uint32_t clientId) {
				if (slot >= kMaxPlayers || !mVehicles[slot].active || mFinished) return false;
				if (mPendingClaimCount >= kMaxPendingClaims) return false;
				mPendingClaims[mPendingClaimCount++] = PendingClaim{
					clientId,
					slot,
					mClaimArrivalCounter++
				};
				return true;
			}

			bool Simulation::SubmitOffer(uint8_t slot, uint32_t clientId, OfferTier tier) {
				if (slot >= kMaxPlayers || !mVehicles[slot].active || mFinished) return false;
				Client *c = FindClientMut(clientId);
				if (c == nullptr || c->state != ClientState::Assigned || c->assignedSlot != slot) {
					return false;
				}

				if (tier == OfferTier::Decline) {
					c->state = ClientState::Available;
					c->assignedSlot = 0xFF;
					c->hasCounterOffer = false;
					c->stateVersion++;
					PushEvent(TripEvent{TripEventKind::NegotiationRejected, c->id, slot, 0, 0});
					return true;
				}

				if (tier == OfferTier::AcceptCounter) {
					if (!c->hasCounterOffer) return false;
					c->agreedFare = c->counterOffer;
				} else {
					float mult = mRules.fairMultiplier;
					uint8_t acceptPct = mRules.fairAcceptPct;
					if (tier == OfferTier::Prudent) {
						mult = mRules.prudentMultiplier;
						acceptPct = mRules.prudentAcceptPct;
					} else if (tier == OfferTier::Greedy) {
						mult = mRules.greedyMultiplier;
						acceptPct = mRules.greedyAcceptPct;
					}

					const int32_t offer = RoundTo50(static_cast<float>(c->baseFare) * mult);
					const uint32_t roll = NextRand() % 100u;
					if (roll >= acceptPct) {
						if (!c->hasCounterOffer) {
							c->hasCounterOffer = true;
							c->counterOffer = RoundTo50(static_cast<float>(c->baseFare) * mRules.counterMultiplier);
							c->negotiateRemaining = mRules.negotiateTimeoutSec;
							c->stateVersion++;
							PushEvent(TripEvent{TripEventKind::NegotiationCounter, c->id, slot, c->counterOffer, 0});
							return true;
						}
						c->state = ClientState::Available;
						c->assignedSlot = 0xFF;
						c->hasCounterOffer = false;
						c->stateVersion++;
						PushEvent(TripEvent{TripEventKind::NegotiationRejected, c->id, slot, 0, 0});
						return true;
					}
					c->agreedFare = offer;
				}

				// Course acceptée -> embarquement
				Vehicle &v = mVehicles[slot];
				if (v.passengerCount >= v.maxCapacity) {
					c->state = ClientState::Available;
					c->assignedSlot = 0xFF;
					c->stateVersion++;
					return false;
				}

				c->state = ClientState::PickedUp;
				c->hasCounterOffer = false;
				c->fear = (v.role == VehicleRole::Benskin) ? mRules.fearInitial : 0.0f;
				c->stateVersion++;
				v.passengerCount++;
				PushEvent(TripEvent{TripEventKind::PickedUp, c->id, slot, c->agreedFare, 0});
				return true;
			}

			uint32_t Simulation::SpawnClientManual(Vec2 pickup, Vec2 dropoff, float patienceSec) {
				for (uint32_t i = 0; i < kMaxClients; ++i) {
					if (mClients[i].state == ClientState::Empty ||
						mClients[i].state == ClientState::Delivered ||
						mClients[i].state == ClientState::Expired ||
						mClients[i].state == ClientState::Cancelled) {
						Client &c = mClients[i];
						c = Client{};
						c.id = mNextClientId++;
						c.stateVersion = 1u;
						c.state = ClientState::Available;
						c.pickupPos = pickup;
						c.dropoffPos = dropoff;
						c.patienceRemaining = (patienceSec > 0.0f) ? patienceSec : mRules.clientPatienceSec;
						c.baseFare = ComputeBaseFare(pickup, dropoff);
						return c.id;
					}
				}
				return 0u;
			}

			void Simulation::SpawnRandomClient() {
				uint32_t activeCount = 0u;
				for (uint32_t i = 0; i < kMaxClients; ++i) {
					if (mClients[i].state == ClientState::Available ||
						mClients[i].state == ClientState::Assigned) {
						activeCount++;
					}
				}
				if (activeCount >= mRules.maxActiveClients) return;

				const uint32_t idxA = NextRand() % kNumCitySpots;
				uint32_t idxB = NextRand() % kNumCitySpots;
				if (idxB == idxA) idxB = (idxA + 5u) % kNumCitySpots;
				SpawnClientManual(kCitySpots[idxA], kCitySpots[idxB], mRules.clientPatienceSec);
			}

			int32_t Simulation::ComputeBaseFare(Vec2 pickup, Vec2 dropoff) const noexcept {
				const float d = Dist(pickup, dropoff);
				const float raw = (mRules.baseFareFlat + d * mRules.baseFarePerPixel) *
								  (1.0f + mRules.rushHourFareBonus * mGlobalCongestion);
				return RoundTo50(raw);
			}

			void Simulation::UpdateRushHour() {
				// Courbe sur 180 s (proportionnelle à matchDurationSec)
				const float t = mMatchTime;
				float target = 0.15f;
				if (t >= 45.0f && t < 105.0f) {
					const float p = (t - 45.0f) / 60.0f;
					target = 0.15f + 0.75f * std::sin(p * 3.14159265f);
				} else if (t >= 105.0f && t < 135.0f) {
					target = 0.25f;
				} else if (t >= 135.0f && t < 175.0f) {
					const float p = (t - 135.0f) / 40.0f;
					target = 0.25f + 0.75f * std::sin(p * 3.14159265f);
				} else if (t >= 175.0f) {
					target = 0.30f;
				}

				mGlobalCongestion = ClampF(target, 0.0f, 1.0f);
				for (uint32_t i = 0; i < kMaxTrafficZones; ++i) {
					const float factor = (i < 3u) ? 1.0f : 0.75f;
					mTrafficZones[i].intensity = ClampF(mGlobalCongestion * factor, 0.0f, 1.0f);
				}
			}

			float Simulation::CongestionAt(Vec2 pos) const noexcept {
				float maxC = 0.0f;
				for (uint32_t i = 0; i < kMaxTrafficZones; ++i) {
					const TrafficZone &z = mTrafficZones[i];
					const float d = Dist(pos, z.center);
					if (d < z.radius) {
						const float falloff = 1.0f - (d / z.radius);
						const float c = z.intensity * falloff;
						if (c > maxC) maxC = c;
					}
				}
				return ClampF(maxC, 0.0f, 1.0f);
			}

			void Simulation::UpdateVehicles(float dt) {
				for (uint32_t i = 0; i < kMaxPlayers; ++i) {
					Vehicle &v = mVehicles[i];
					if (!v.active) continue;

					const bool isTaxi = (v.role == VehicleRole::Taxi);
					const float baseMax = isTaxi ? mRules.taxiMaxSpeed : mRules.benskinMaxSpeed;
					const float accel = isTaxi ? mRules.taxiAccel : mRules.benskinAccel;
					const float turnRate = isTaxi ? mRules.taxiTurnRate : mRules.benskinTurnRate;
					const float jamPenalty = isTaxi ? mRules.taxiJamPenalty : mRules.benskinJamPenalty;

					const float jam = CongestionAt(v.pos);
					const float effMax = baseMax * (1.0f - jamPenalty * jam);
					const float prevSpeed = v.speed;

					if (v.lastInput.brake) {
						const float decel = accel * 2.0f * dt;
						if (v.speed > decel) v.speed -= decel;
						else if (v.speed < -decel) v.speed += decel;
						else v.speed = 0.0f;
					} else {
						v.speed += v.lastInput.throttle * accel * dt;
						v.speed *= (1.0f - 0.8f * dt); // frottement naturel
					}

					v.speed = ClampF(v.speed, -effMax * 0.4f, effMax);

					if (std::fabs(v.speed) > 1.0f) {
						const float dir = (v.speed >= 0.0f) ? 1.0f : -1.0f;
						v.angle += v.lastInput.steer * turnRate * dir * dt;
					}

					v.pos.x += std::cos(v.angle) * v.speed * dt;
					v.pos.y += std::sin(v.angle) * v.speed * dt;

					// Bornes de la ville
					v.pos.x = ClampF(v.pos.x, 30.0f, kWorldWidth - 30.0f);
					v.pos.y = ClampF(v.pos.y, 30.0f, kWorldHeight - 30.0f);

					// Freinage sec : pic de peur sur benskin
					if (!isTaxi && v.passengerCount > 0 && (prevSpeed - v.speed) > 65.0f) {
						for (uint32_t cIdx = 0; cIdx < kMaxClients; ++cIdx) {
							Client &c = mClients[cIdx];
							if (c.state == ClientState::PickedUp && c.assignedSlot == v.slot) {
								c.fear = ClampF(c.fear + mRules.fearHardBrakeBurst, 0.0f, 100.0f);
							}
						}
					}
				}
			}

			void Simulation::ResolveClaims() {
				if (mPendingClaimCount == 0u) return;

				bool handled[kMaxPendingClaims] = {};
				for (uint32_t i = 0; i < mPendingClaimCount; ++i) {
					if (handled[i]) continue;
					const uint32_t cid = mPendingClaims[i].clientId;
					Client *c = FindClientMut(cid);

					// Choisir le gagnant déterministe parmi toutes les demandes pour ce clientId
					int winnerIdx = -1;
					float bestDistSq = 1e30f;
					uint32_t bestArrival = 0xFFFFFFFFu;
					uint8_t bestSlot = 0xFF;

					for (uint32_t j = i; j < mPendingClaimCount; ++j) {
						if (mPendingClaims[j].clientId != cid) continue;
						handled[j] = true;

						const PendingClaim &pc = mPendingClaims[j];
						ClaimDenyReason deny = ClaimDenyReason::None;

						if (pc.playerSlot >= kMaxPlayers || !mVehicles[pc.playerSlot].active) {
							deny = ClaimDenyReason::InvalidPlayer;
						} else if (c == nullptr || c->state != ClientState::Available) {
							deny = ClaimDenyReason::ClientNotAvailable;
						} else {
							const Vehicle &v = mVehicles[pc.playerSlot];
							const float radius = (v.role == VehicleRole::Taxi)
													 ? mRules.taxiPickupRadius
													 : mRules.benskinPickupRadius;
							if (v.passengerCount >= v.maxCapacity) {
								deny = ClaimDenyReason::VehicleFull;
							} else if (std::fabs(v.speed) > mRules.stopSpeedThreshold) {
								deny = ClaimDenyReason::VehicleNotStopped;
							} else if (DistSq(v.pos, c->pickupPos) > radius * radius) {
								deny = ClaimDenyReason::TooFar;
							}
						}

						if (deny != ClaimDenyReason::None) {
							PushVerdict(ClaimVerdict{
								cid,
								pc.playerSlot,
								false,
								deny,
								c ? c->stateVersion : 0u
							});
							continue;
						}

						const float d2 = DistSq(mVehicles[pc.playerSlot].pos, c->pickupPos);
						bool beats = false;
						if (winnerIdx < 0) {
							beats = true;
						} else if (d2 < bestDistSq - 0.01f) {
							beats = true;
						} else if (std::fabs(d2 - bestDistSq) <= 0.01f) {
							if (pc.arrivalOrder < bestArrival) {
								beats = true;
							} else if (pc.arrivalOrder == bestArrival && pc.playerSlot < bestSlot) {
								beats = true;
							}
						}

						if (beats) {
							if (winnerIdx >= 0) {
								// L'ancien gagnant provisoire perd le départage
								PushVerdict(ClaimVerdict{
									cid,
									mPendingClaims[winnerIdx].playerSlot,
									false,
									ClaimDenyReason::AlreadyClaimed,
									c->stateVersion
								});
							}
							winnerIdx = static_cast<int>(j);
							bestDistSq = d2;
							bestArrival = pc.arrivalOrder;
							bestSlot = pc.playerSlot;
						} else {
							PushVerdict(ClaimVerdict{
								cid,
								pc.playerSlot,
								false,
								ClaimDenyReason::AlreadyClaimed,
								c->stateVersion
							});
						}
					}

					if (winnerIdx >= 0 && c != nullptr) {
						const uint8_t winSlot = mPendingClaims[winnerIdx].playerSlot;
						c->state = ClientState::Assigned;
						c->assignedSlot = winSlot;
						c->negotiateRemaining = mRules.negotiateTimeoutSec;
						c->hasCounterOffer = false;
						c->stateVersion++;
						PushVerdict(ClaimVerdict{cid, winSlot, true, ClaimDenyReason::None, c->stateVersion});
					}
				}

				mPendingClaimCount = 0u;
			}

			void Simulation::UpdateClients(float dt) {
				for (uint32_t i = 0; i < kMaxClients; ++i) {
					Client &c = mClients[i];
					if (c.state == ClientState::Available) {
						c.patienceRemaining -= dt;
						if (c.patienceRemaining <= 0.0f) {
							c.state = ClientState::Expired;
							c.stateVersion++;
							PushEvent(TripEvent{TripEventKind::Expired, c.id, 0xFF, 0, 0});
						}
					} else if (c.state == ClientState::Assigned) {
						c.negotiateRemaining -= dt;
						if (c.negotiateRemaining <= 0.0f) {
							const uint8_t oldSlot = c.assignedSlot;
							c.state = ClientState::Available;
							c.assignedSlot = 0xFF;
							c.hasCounterOffer = false;
							c.stateVersion++;
							PushEvent(TripEvent{TripEventKind::NegotiationRejected, c.id, oldSlot, 0, 0});
						}
					} else if (c.state == ClientState::PickedUp) {
						Vehicle &v = mVehicles[c.assignedSlot];

						// Peur du passager (benskin uniquement)
						if (v.role == VehicleRole::Benskin) {
							const float ratio = std::fabs(v.speed) / mRules.benskinMaxSpeed;
							const float jam = CongestionAt(v.pos);
							if (ratio > mRules.fearHighSpeedRatio) {
								c.fear += mRules.fearRisePerSec * dt;
								if (jam > 0.5f) {
									c.fear += mRules.fearJamRisePerSec * dt;
								}
							} else if (ratio < mRules.fearCalmSpeedRatio) {
								c.fear -= mRules.fearCalmDropPerSec * dt;
							}
							c.fear = ClampF(c.fear, 0.0f, 100.0f);

							if (c.fear >= 100.0f) {
								c.state = ClientState::Cancelled;
								c.stateVersion++;
								if (v.passengerCount > 0) v.passengerCount--;
								v.penalties += mRules.cancelPenalty;
								v.tripsCancelled++;
								PushEvent(TripEvent{TripEventKind::CancelledByFear, c.id, v.slot, -mRules.cancelPenalty, 0});
								continue;
							}
						}

						// Dépôt du passager si le véhicule s'arrête à destination
						const float dropR = mRules.dropoffRadius;
						if (std::fabs(v.speed) <= mRules.stopSpeedThreshold &&
							DistSq(v.pos, c.dropoffPos) <= dropR * dropR) {
							int32_t payout = c.agreedFare;
							int32_t tip = 0;

							if (v.role == VehicleRole::Benskin) {
								if (c.fear < mRules.fearTipThreshold) {
									tip = static_cast<int32_t>(static_cast<float>(c.agreedFare) * 0.20f);
								} else if (c.fear >= mRules.fearPenaltyThreshold) {
									payout = static_cast<int32_t>(static_cast<float>(c.agreedFare) * 0.80f);
								}
							}

							v.grossEarnings += payout;
							v.tips += tip;
							v.tripsCompleted++;
							if (v.role == VehicleRole::Taxi) {
								const int32_t rem = mRules.taxiInitialDeposit - v.grossEarnings;
								v.depositRemaining = rem > 0 ? rem : 0;
							}
							if (v.passengerCount > 0) v.passengerCount--;

							c.state = ClientState::Delivered;
							c.stateVersion++;
							PushEvent(TripEvent{TripEventKind::Delivered, c.id, v.slot, payout, tip});
						}
					}
				}
			}

			void Simulation::Step(float dt) {
				mVerdictCount = 0u;
				mEventCount = 0u;
				if (mFinished || dt <= 0.0f) return;

				mTick++;
				mMatchTime += dt;
				if (mMatchTime >= mRules.matchDurationSec) {
					mMatchTime = mRules.matchDurationSec;
					mFinished = true;
				}

				UpdateRushHour();
				UpdateVehicles(dt);
				ResolveClaims();
				UpdateClients(dt);

				mSpawnTimer -= dt;
				if (mSpawnTimer <= 0.0f) {
					mSpawnTimer = mRules.clientSpawnIntervalSec;
					SpawnRandomClient();
				}
			}

			const Client *Simulation::FindClient(uint32_t clientId) const noexcept {
				for (uint32_t i = 0; i < kMaxClients; ++i) {
					if (mClients[i].id == clientId && mClients[i].state != ClientState::Empty) {
						return &mClients[i];
					}
				}
				return nullptr;
			}

			Client *Simulation::FindClientMut(uint32_t clientId) noexcept {
				for (uint32_t i = 0; i < kMaxClients; ++i) {
					if (mClients[i].id == clientId && mClients[i].state != ClientState::Empty) {
						return &mClients[i];
					}
				}
				return nullptr;
			}

			uint8_t Simulation::WinnerSlot() const noexcept {
				int bestSlot = -1;
				int32_t bestScore = -2147483647;
				bool tie = false;

				for (uint32_t i = 0; i < kMaxPlayers; ++i) {
					if (!mVehicles[i].active) continue;
					const int32_t score = mVehicles[i].NetScore();
					if (bestSlot < 0 || score > bestScore) {
						bestSlot = static_cast<int>(i);
						bestScore = score;
						tie = false;
					} else if (score == bestScore) {
						tie = true;
					}
				}
				return (tie || bestSlot < 0) ? 0xFF : static_cast<uint8_t>(bestSlot);
			}

			float Simulation::ComputeStereoPan(float sourceX, float listenerX) const noexcept {
				const float range = (mRules.audioPanRangeX > 1.0f) ? mRules.audioPanRangeX : 480.0f;
				return ClampF((sourceX - listenerX) / range, -1.0f, 1.0f);
			}

			void Simulation::PushVerdict(const ClaimVerdict &v) {
				if (mVerdictCount < kMaxPendingClaims) {
					mVerdicts[mVerdictCount++] = v;
				}
			}

			void Simulation::PushEvent(const TripEvent &e) {
				if (mEventCount < kMaxEventsPerTick) {
					mEvents[mEventCount++] = e;
				}
			}

		} // namespace sim
	} // namespace taxibenskin
} // namespace nkentseu
