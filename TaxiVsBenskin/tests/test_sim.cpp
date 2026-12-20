// =============================================================================
// tests/test_sim.cpp — Tests unitaires standalone (simulation + protocole)
// Compilation : clang++ -std=c++17 -Wall -Wextra -Isrc src/Sim/Simulation.cpp tests/test_sim.cpp -o /tmp/test_sim && /tmp/test_sim
// =============================================================================

#include "Net/Protocol.h"
#include "Sim/Simulation.h"
#include <cassert>
#include <cmath>
#include <cstdio>

using namespace nkentseu::taxibenskin;
using namespace nkentseu::taxibenskin::sim;

static void TestSimultaneousClaim1v1() {
	Simulation sim;
	sim.Reset(101u, false);
	const uint32_t cid = sim.SpawnClientManual({500.0f, 360.0f}, {900.0f, 360.0f}, 25.0f);
	assert(cid != 0u);

	// Les deux véhicules sont arrêtés exactement au même endroit -> départage par ordre d'arrivée
	sim.GetVehicleMut(0).pos = {500.0f, 360.0f};
	sim.GetVehicleMut(1).pos = {500.0f, 360.0f};
	sim.SubmitClaim(1, cid); // arrive en premier
	sim.SubmitClaim(0, cid);
	sim.Step(kSimFixedDt);

	int approved = 0;
	int denied = 0;
	uint8_t winner = 0xFF;
	for (uint32_t i = 0; i < sim.LastVerdictCount(); ++i) {
		const auto &v = sim.LastVerdicts()[i];
		if (v.approved) {
			approved++;
			winner = v.playerSlot;
		} else {
			denied++;
			assert(v.reason == ClaimDenyReason::AlreadyClaimed);
		}
	}
	assert(approved == 1 && denied == 1 && winner == 1);
	assert(sim.FindClient(cid)->state == ClientState::Assigned);
	std::printf("[PASS] TestSimultaneousClaim1v1\n");
}

static void TestSimultaneousClaimTrinomeByDistance() {
	Simulation sim;
	sim.Reset(202u, true); // active Taxi2 (slot 2)
	const uint32_t cid = sim.SpawnClientManual({600.0f, 360.0f}, {1000.0f, 360.0f}, 25.0f);

	sim.GetVehicleMut(0).pos = {620.0f, 360.0f}; // d = 20
	sim.GetVehicleMut(1).pos = {610.0f, 360.0f}; // d = 10
	sim.GetVehicleMut(2).pos = {602.0f, 360.0f}; // d = 2 (gagnant !)

	sim.SubmitClaim(0, cid);
	sim.SubmitClaim(1, cid);
	sim.SubmitClaim(2, cid);
	sim.Step(kSimFixedDt);

	int approved = 0;
	uint8_t winner = 0xFF;
	for (uint32_t i = 0; i < sim.LastVerdictCount(); ++i) {
		if (sim.LastVerdicts()[i].approved) {
			approved++;
			winner = sim.LastVerdicts()[i].playerSlot;
		}
	}
	assert(approved == 1 && winner == 2);
	std::printf("[PASS] TestSimultaneousClaimTrinomeByDistance\n");
}

static void TestCapacityAndDeposit() {
	Simulation sim;
	sim.Reset(303u, false);

	// Taxi embarque 3 clients (Prudent = 100 % accepté)
	for (int i = 0; i < 3; ++i) {
		const uint32_t cid = sim.SpawnClientManual({400.0f, 360.0f}, {800.0f, 360.0f}, 25.0f);
		sim.GetVehicleMut(0).pos = {400.0f, 360.0f};
		sim.SubmitClaim(0, cid);
		sim.Step(kSimFixedDt);
		assert(sim.SubmitOffer(0, cid, OfferTier::Prudent));
	}
	assert(sim.GetVehicle(0).passengerCount == 3);

	// Un 4e client doit être refusé (VehicleFull)
	const uint32_t c4 = sim.SpawnClientManual({400.0f, 360.0f}, {800.0f, 360.0f}, 25.0f);
	sim.SubmitClaim(0, c4);
	sim.Step(kSimFixedDt);
	assert(sim.LastVerdictCount() == 1 && !sim.LastVerdicts()[0].approved);
	assert(sim.LastVerdicts()[0].reason == ClaimDenyReason::VehicleFull);

	// Livraison des 3 passagers -> le dépôt initial (2500) diminue
	const int32_t initialDep = sim.GetVehicle(0).depositRemaining;
	sim.GetVehicleMut(0).pos = {800.0f, 360.0f};
	sim.GetVehicleMut(0).speed = 0.0f;
	sim.Step(kSimFixedDt);
	assert(sim.GetVehicle(0).passengerCount == 0);
	assert(sim.GetVehicle(0).grossEarnings > 0);
	assert(sim.GetVehicle(0).depositRemaining < initialDep);
	std::printf("[PASS] TestCapacityAndDeposit (gross=%d, depositRem=%d)\n",
				sim.GetVehicle(0).grossEarnings, sim.GetVehicle(0).depositRemaining);
}

static void TestRushHourSlowsTaxiMoreThanBenskin() {
	Simulation sim;
	sim.Reset(404u, false);

	// Avancer jusqu'au pic d'heure de pointe (t = 75s)
	for (int i = 0; i < static_cast<int>(75.0f / kSimFixedDt); ++i) {
		sim.Step(kSimFixedDt);
	}
	assert(sim.GlobalCongestion() > 0.80f);

	// Placer les deux véhicules au centre du bouchon principal (640, 360)
	auto &taxi = sim.GetVehicleMut(0);
	auto &moto = sim.GetVehicleMut(1);
	taxi.pos = {640.0f, 360.0f};
	moto.pos = {640.0f, 360.0f};
	taxi.speed = 0.0f;
	moto.speed = 0.0f;
	sim.SetInput(0, PlayerInput{1.0f, 0.0f, false, false});
	sim.SetInput(1, PlayerInput{1.0f, 0.0f, false, false});

	for (int i = 0; i < 60; ++i) {
		sim.Step(kSimFixedDt);
	}
	assert(moto.speed > taxi.speed);
	std::printf("[PASS] TestRushHourSlowsTaxiMoreThanBenskin (taxi=%.1f, moto=%.1f, jam=%.2f)\n",
				taxi.speed, moto.speed, sim.GlobalCongestion());
}

static void TestBenskinFearAndStereoPan() {
	Simulation sim;
	sim.Reset(505u, false);
	const uint32_t cid = sim.SpawnClientManual({200.0f, 360.0f}, {1100.0f, 360.0f}, 25.0f);
	sim.GetVehicleMut(1).pos = {200.0f, 360.0f};
	sim.GetVehicleMut(1).angle = 0.0f;
	sim.SubmitClaim(1, cid);
	sim.Step(kSimFixedDt);
	assert(sim.SubmitOffer(1, cid, OfferTier::Prudent));

	// Conduite rapide prolongée -> la peur monte
	const float fearBefore = sim.FindClient(cid)->fear;
	sim.GetVehicleMut(1).speed = sim.Rules().benskinMaxSpeed;
	sim.SetInput(1, PlayerInput{1.0f, 0.0f, false, false});
	for (int i = 0; i < 90; ++i) {
		sim.Step(kSimFixedDt);
	}
	const float fearAfter = sim.FindClient(cid)->fear;
	assert(fearAfter > fearBefore);

	// Panoramique stéréo gauche / centre / droite
	assert(sim.ComputeStereoPan(100.0f, 640.0f) < -0.9f);
	assert(std::fabs(sim.ComputeStereoPan(640.0f, 640.0f)) < 0.001f);
	assert(sim.ComputeStereoPan(1200.0f, 640.0f) > 0.9f);
	std::printf("[PASS] TestBenskinFearAndStereoPan (fear %.1f -> %.1f, PktSnapshot=%zu octets)\n",
				fearBefore, fearAfter, sizeof(netproto::PktSnapshot));
}

int main() {
	TestSimultaneousClaim1v1();
	TestSimultaneousClaimTrinomeByDistance();
	TestCapacityAndDeposit();
	TestRushHourSlowsTaxiMoreThanBenskin();
	TestBenskinFearAndStereoPan();
	std::printf("ALL TESTS PASSED.\n");
	return 0;
}
