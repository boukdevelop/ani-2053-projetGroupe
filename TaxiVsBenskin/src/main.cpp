// =============================================================================
// main.cpp — Application autonome X11 + OpenGL/GLX pour AN2-J04
// 100 % indépendante de Nkentseu (compilable sur Kali Linux Purple avec Jenga).
// Contrôles :
//   - Taxi (jaune, slot 0)    : Z/S/Q/D, Espace = frein, E = réclamer/négocier
//   - Benskin (cyan, slot 1)  : Flèches, Shift droit = frein, Entrée = réclamer/négocier
//   - Global                  : R = reset, Échap = quitter
// Option headless : --selftest
// =============================================================================

#include "Render/BitmapFont.h"
#include "Sim/Simulation.h"

#include <GL/gl.h>
#include <GL/glx.h>
#include <X11/Xlib.h>
#include <X11/keysym.h>

#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <thread>

using namespace nkentseu::taxibenskin;

namespace {

	constexpr float kPi = 3.14159265358979f;

	void DrawFilledRect(float x, float y, float w, float h, float r, float g, float b, float a = 1.0f) {
		glColor4f(r, g, b, a);
		glBegin(GL_QUADS);
		glVertex2f(x, y);
		glVertex2f(x + w, y);
		glVertex2f(x + w, y + h);
		glVertex2f(x, y + h);
		glEnd();
	}

	void DrawLine(float x1, float y1, float x2, float y2, float width, float r, float g, float b, float a = 1.0f) {
		glLineWidth(width);
		glColor4f(r, g, b, a);
		glBegin(GL_LINES);
		glVertex2f(x1, y1);
		glVertex2f(x2, y2);
		glEnd();
	}

	void DrawFilledCircle(float cx, float cy, float radius, int segments, float r, float g, float b, float a = 1.0f) {
		glColor4f(r, g, b, a);
		glBegin(GL_TRIANGLE_FAN);
		glVertex2f(cx, cy);
		for (int i = 0; i <= segments; ++i) {
			const float ang = static_cast<float>(i) / static_cast<float>(segments) * 2.0f * kPi;
			glVertex2f(cx + std::cos(ang) * radius, cy + std::sin(ang) * radius);
		}
		glEnd();
	}

	void DrawCircleOutline(float cx, float cy, float radius, float width, int segments, float r, float g, float b, float a = 1.0f) {
		glLineWidth(width);
		glColor4f(r, g, b, a);
		glBegin(GL_LINE_LOOP);
		for (int i = 0; i < segments; ++i) {
			const float ang = static_cast<float>(i) / static_cast<float>(segments) * 2.0f * kPi;
			glVertex2f(cx + std::cos(ang) * radius, cy + std::sin(ang) * radius);
		}
		glEnd();
	}

	void SpawnInitialClients(sim::Simulation &sim) {
		sim.SpawnClientManual({420.0f, 120.0f}, {860.0f, 600.0f});
		sim.SpawnClientManual({480.0f, 360.0f}, {1140.0f, 120.0f});
		sim.SpawnClientManual({800.0f, 360.0f}, {140.0f, 600.0f});
	}

	void AutoClaimOrOffer(sim::Simulation &sim, uint8_t slot) {
		const sim::Vehicle &v = sim.GetVehicle(slot);
		const sim::Client *clients = sim.GetClients();

		// Si un client est déjà attribué à ce slot -> offre Juste (100 % fluide pour la démo)
		for (uint32_t i = 0; i < sim::kMaxClients; ++i) {
			if (clients[i].state == sim::ClientState::Assigned && clients[i].assignedSlot == slot) {
				if (clients[i].hasCounterOffer) {
					sim.SubmitOffer(slot, clients[i].id, sim::OfferTier::AcceptCounter);
				} else {
					sim.SubmitOffer(slot, clients[i].id, sim::OfferTier::Fair);
				}
				return;
			}
		}

		// Sinon réclamer le client disponible le plus proche
		uint32_t bestId = 0u;
		float bestDistSq = 1e30f;
		for (uint32_t i = 0; i < sim::kMaxClients; ++i) {
			if (clients[i].state != sim::ClientState::Available) continue;
			const float dx = clients[i].pickupPos.x - v.pos.x;
			const float dy = clients[i].pickupPos.y - v.pos.y;
			const float d2 = dx * dx + dy * dy;
			if (d2 < bestDistSq) {
				bestDistSq = d2;
				bestId = clients[i].id;
			}
		}
		if (bestId != 0u) {
			sim.SubmitClaim(slot, bestId);
		}
	}

	void RenderWorld(const sim::Simulation &sim) {
		// Fond urbain sombre
		glClearColor(0.13f, 0.15f, 0.17f, 1.0f);
		glClear(GL_COLOR_BUFFER_BIT);

		// 1. Grille routière (3 avenues horizontales + 4 rues verticales)
		const float hy[3] = {120.0f, 360.0f, 600.0f};
		for (int i = 0; i < 3; ++i) {
			DrawFilledRect(0.0f, hy[i] - 32.0f, sim::kWorldWidth, 64.0f, 0.23f, 0.25f, 0.28f);
			DrawLine(0.0f, hy[i], sim::kWorldWidth, hy[i], 2.0f, 0.88f, 0.86f, 0.65f, 0.40f);
		}
		const float vx[4] = {140.0f, 480.0f, 800.0f, 1140.0f};
		for (int i = 0; i < 4; ++i) {
			DrawFilledRect(vx[i] - 28.0f, 0.0f, 56.0f, sim::kWorldHeight, 0.23f, 0.25f, 0.28f);
			DrawLine(vx[i], 0.0f, vx[i], sim::kWorldHeight, 2.0f, 0.88f, 0.86f, 0.65f, 0.40f);
		}

		// 2. Zones d'embouteillage (heures de pointe)
		const sim::TrafficZone *zones = sim.GetTrafficZones();
		for (uint32_t i = 0; i < sim::kMaxTrafficZones; ++i) {
			const sim::TrafficZone &z = zones[i];
			if (z.intensity < 0.05f) continue;
			DrawFilledCircle(z.center.x, z.center.y, z.radius, 28, 0.90f, 0.25f, 0.14f, z.intensity * 0.42f);
		}

		// 3. Clients communs et marqueurs de destination
		const sim::Client *clients = sim.GetClients();
		for (uint32_t i = 0; i < sim::kMaxClients; ++i) {
			const sim::Client &c = clients[i];
			if (c.state == sim::ClientState::Available) {
				DrawFilledCircle(c.pickupPos.x, c.pickupPos.y, 11.0f, 18, 0.0f, 0.90f, 0.55f);
				const float patienceRatio = c.patienceRemaining / sim.Rules().clientPatienceSec;
				DrawCircleOutline(c.pickupPos.x, c.pickupPos.y, 14.0f + patienceRatio * 8.0f, 2.0f, 24, 0.0f, 0.90f, 0.55f, 0.55f);
			} else if (c.state == sim::ClientState::Assigned) {
				DrawFilledCircle(c.pickupPos.x, c.pickupPos.y, 12.0f, 18, 1.0f, 0.82f, 0.0f);
				DrawCircleOutline(c.pickupPos.x, c.pickupPos.y, 20.0f, 2.5f, 24, 1.0f, 0.82f, 0.0f, 0.8f);
			} else if (c.state == sim::ClientState::PickedUp) {
				const bool isTaxi = (c.assignedSlot == 0);
				DrawCircleOutline(c.dropoffPos.x, c.dropoffPos.y, 22.0f, 3.0f, 24,
								  isTaxi ? 1.0f : 0.0f, isTaxi ? 0.78f : 0.82f, isTaxi ? 0.15f : 1.0f, 0.9f);
				if (!isTaxi) {
					// Barre de peur du passager benskin au-dessus de la destination
					const float fearRatio = c.fear / 100.0f;
					DrawFilledRect(c.dropoffPos.x - 20.0f, c.dropoffPos.y - 34.0f, 40.0f, 6.0f, 0.1f, 0.1f, 0.1f, 0.8f);
					DrawFilledRect(c.dropoffPos.x - 20.0f, c.dropoffPos.y - 34.0f, 40.0f * fearRatio, 6.0f,
								   fearRatio, 1.0f - fearRatio, 0.1f, 0.95f);
				}
			}
		}

		// 4. Véhicules
		for (uint32_t i = 0; i < sim::kMaxPlayers; ++i) {
			const sim::Vehicle &v = sim.GetVehicle(i);
			if (!v.active) continue;
			const bool isTaxi = (v.role == sim::VehicleRole::Taxi);
			const float radius = isTaxi ? 20.0f : 13.0f;
			const float nx = v.pos.x + std::cos(v.angle) * (radius + 11.0f);
			const float ny = v.pos.y + std::sin(v.angle) * (radius + 11.0f);

			DrawFilledCircle(v.pos.x, v.pos.y, radius, 22,
							 isTaxi ? 1.0f : 0.0f, isTaxi ? 0.78f : 0.76f, isTaxi ? 0.0f : 1.0f);
			DrawLine(v.pos.x, v.pos.y, nx, ny, 4.0f, 0.08f, 0.08f, 0.10f);

			// Pastilles de passagers embarqués
			for (uint8_t p = 0; p < v.passengerCount; ++p) {
				const float px = v.pos.x - 10.0f + static_cast<float>(p) * 10.0f;
				DrawFilledCircle(px, v.pos.y - radius - 8.0f, 4.0f, 10, 0.0f, 0.95f, 0.45f);
			}
		}

		// 5. Bandeau HUD en haut (temps restant + congestion + dépôt + scores live)
		char buf[96];
		DrawFilledRect(0.0f, 0.0f, sim::kWorldWidth, 48.0f, 0.06f, 0.07f, 0.09f, 0.90f);

		const float timeRatio = sim.RemainingTime() / sim.Rules().matchDurationSec;
		std::snprintf(buf, sizeof(buf), "TEMPS %3.0FS", sim.RemainingTime());
		render::DrawText(buf, 20.0f, 7.0f, 2.0f, 0.85f, 0.92f, 0.85f);
		DrawFilledRect(20.0f, 28.0f, 220.0f, 10.0f, 0.2f, 0.2f, 0.22f);
		DrawFilledRect(20.0f, 28.0f, 220.0f * timeRatio, 10.0f, 0.35f, 0.85f, 0.45f);

		std::snprintf(buf, sizeof(buf), "BOUCHONS %2.0F%%", sim.GlobalCongestion() * 100.0f);
		render::DrawText(buf, 290.0f, 7.0f, 2.0f, 1.0f, 0.72f, 0.58f);
		DrawFilledRect(290.0f, 28.0f, 200.0f, 10.0f, 0.2f, 0.2f, 0.22f);
		DrawFilledRect(290.0f, 28.0f, 200.0f * sim.GlobalCongestion(), 10.0f, 0.95f, 0.30f, 0.18f);

		// Dépôt restant taxi (jaune)
		const float depRatio = 1.0f - (static_cast<float>(sim.GetVehicle(0).depositRemaining) /
									   static_cast<float>(sim.Rules().taxiInitialDeposit));
		std::snprintf(buf, sizeof(buf), "DEPOT %d", sim.GetVehicle(0).depositRemaining);
		render::DrawText(buf, 540.0f, 7.0f, 2.0f, 1.0f, 0.88f, 0.35f);
		DrawFilledRect(540.0f, 28.0f, 200.0f, 10.0f, 0.2f, 0.2f, 0.22f);
		DrawFilledRect(540.0f, 28.0f, 200.0f * (depRatio > 0.0f ? depRatio : 0.0f), 10.0f, 1.0f, 0.80f, 0.0f);

		// Scores nets en direct
		std::snprintf(buf, sizeof(buf), "TAXI : %d FCFA", sim.GetVehicle(0).NetScore());
		render::DrawText(buf, 790.0f, 16.0f, 2.0f, 1.0f, 0.82f, 0.10f);
		std::snprintf(buf, sizeof(buf), "BENSKIN : %d FCFA", sim.GetVehicle(1).NetScore());
		render::DrawText(buf, 1025.0f, 16.0f, 2.0f, 0.15f, 0.85f, 1.0f);
	}

	void RenderPlayerScoreCard(const sim::Vehicle &v, float x, float y, float w, float h,
							   const char *title, float tr, float tg, float tb) {
		char line[96];
		DrawFilledRect(x, y, w, h, 0.10f, 0.12f, 0.16f, 0.96f);
		DrawLine(x, y, x + w, y, 3.0f, tr, tg, tb);
		DrawLine(x, y + h, x + w, y + h, 2.0f, tr, tg, tb, 0.6f);
		DrawLine(x, y, x, y + h, 2.0f, tr, tg, tb, 0.6f);
		DrawLine(x + w, y, x + w, y + h, 2.0f, tr, tg, tb, 0.6f);

		render::DrawTextCentered(title, x + w * 0.5f, y + 20.0f, 3.0f, tr, tg, tb);
		DrawLine(x + 24.0f, y + 52.0f, x + w - 24.0f, y + 52.0f, 1.5f, tr, tg, tb, 0.4f);

		float rowY = y + 72.0f;
		const float rowStep = 34.0f;

		std::snprintf(line, sizeof(line), "COURSES LIVREES : %u", v.tripsCompleted);
		render::DrawText(line, x + 28.0f, rowY, 2.0f, 0.90f, 0.92f, 0.95f);
		rowY += rowStep;

		std::snprintf(line, sizeof(line), "RECETTE BRUTE   : %d FCFA", v.grossEarnings);
		render::DrawText(line, x + 28.0f, rowY, 2.0f, 0.90f, 0.92f, 0.95f);
		rowY += rowStep;

		std::snprintf(line, sizeof(line), "POURBOIRES      : +%d FCFA", v.tips);
		render::DrawText(line, x + 28.0f, rowY, 2.0f, 0.35f, 0.95f, 0.55f);
		rowY += rowStep;

		if (v.role == sim::VehicleRole::Taxi) {
			std::snprintf(line, sizeof(line), "DEPOT RESTANT   : -%d FCFA", v.depositRemaining);
			render::DrawText(line, x + 28.0f, rowY, 2.0f, 1.0f, 0.55f, 0.40f);
		} else {
			std::snprintf(line, sizeof(line), "ANNULATIONS     : %u", v.tripsCancelled);
			render::DrawText(line, x + 28.0f, rowY, 2.0f, 1.0f, 0.60f, 0.45f);
		}
		rowY += rowStep;

		std::snprintf(line, sizeof(line), "PENALITES       : -%d FCFA", v.penalties);
		render::DrawText(line, x + 28.0f, rowY, 2.0f, 1.0f, 0.45f, 0.45f);

		DrawLine(x + 24.0f, y + h - 66.0f, x + w - 24.0f, y + h - 66.0f, 2.0f, tr, tg, tb, 0.6f);
		std::snprintf(line, sizeof(line), "SCORE NET : %d FCFA", v.NetScore());
		render::DrawTextCentered(line, x + w * 0.5f, y + h - 46.0f, 2.6f, tr, tg, tb);
	}

	void RenderEndOfNightScreen(const sim::Simulation &sim) {
		const float cx = sim::kWorldWidth * 0.5f;
		// Voile sombre sur la ville
		DrawFilledRect(0.0f, 0.0f, sim::kWorldWidth, sim::kWorldHeight, 0.03f, 0.04f, 0.06f, 0.80f);

		// Panneau principal
		const float pw = 960.0f;
		const float ph = 520.0f;
		const float px = cx - pw * 0.5f;
		const float py = (sim::kWorldHeight - ph) * 0.5f;
		DrawFilledRect(px, py, pw, ph, 0.07f, 0.09f, 0.12f, 0.96f);
		DrawLine(px, py, px + pw, py, 3.0f, 0.95f, 0.80f, 0.20f);
		DrawLine(px, py + ph, px + pw, py + ph, 2.0f, 0.95f, 0.80f, 0.20f, 0.6f);

		render::DrawTextCentered("FIN DE SOIREE", cx, py + 28.0f, 4.5f, 1.0f, 0.88f, 0.25f);

		const uint8_t winner = sim.WinnerSlot();
		const char *winLabel = "EGALITE !";
		float wr = 0.92f, wg = 0.92f, wb = 0.95f;
		if (winner == 0) {
			winLabel = "VAINQUEUR : TAXI";
			wr = 1.0f; wg = 0.80f; wb = 0.10f;
		} else if (winner == 1) {
			winLabel = "VAINQUEUR : BENSKIN";
			wr = 0.10f; wg = 0.85f; wb = 1.0f;
		} else if (winner == 2) {
			winLabel = "VAINQUEUR : TAXI 2";
			wr = 1.0f; wg = 0.65f; wb = 0.10f;
		}
		render::DrawTextCentered(winLabel, cx, py + 84.0f, 3.2f, wr, wg, wb);

		// Cartes détaillées par véhicule actif
		const float cardW = 420.0f;
		const float cardH = 310.0f;
		const float cardY = py + 138.0f;
		RenderPlayerScoreCard(sim.GetVehicle(0), cx - cardW - 22.0f, cardY, cardW, cardH,
							  "TAXI (JAUNE)", 1.0f, 0.80f, 0.05f);
		RenderPlayerScoreCard(sim.GetVehicle(1), cx + 22.0f, cardY, cardW, cardH,
							  "BENSKIN (CYAN)", 0.10f, 0.82f, 1.0f);

		render::DrawTextCentered("R : NOUVELLE SOIREE    ECHAP : QUITTER", cx, py + ph - 40.0f, 2.2f,
								 0.78f, 0.84f, 0.90f);
	}

	struct UiRect {
		float x, y, w, h;
		bool Contains(float px, float py) const noexcept {
			return px >= x && px <= x + w && py >= y && py <= y + h;
		}
	};

	static constexpr UiRect kHelpBtnRect{1118.0f, 666.0f, 142.0f, 40.0f};
	static constexpr UiRect kHelpCloseBtnRect{530.0f, 586.0f, 220.0f, 44.0f};

	void DrawWarmButton(const UiRect &r, const char *label, bool hovered,
						float br, float bg, float bb, float textScale = 2.0f) {
		const float boost = hovered ? 0.14f : 0.0f;
		// Ombre douce
		DrawFilledRect(r.x + 3.0f, r.y + 4.0f, r.w, r.h, 0.04f, 0.03f, 0.02f, 0.45f);
		// Fond chaleureux
		DrawFilledRect(r.x, r.y, r.w, r.h,
					   (br + boost > 1.0f ? 1.0f : br + boost),
					   (bg + boost > 1.0f ? 1.0f : bg + boost),
					   (bb + boost > 1.0f ? 1.0f : bb + boost), 0.96f);
		// Reflet doré fin en haut
		DrawFilledRect(r.x + 2.0f, r.y + 2.0f, r.w - 4.0f, 4.0f, 1.0f, 0.95f, 0.80f, hovered ? 0.55f : 0.28f);
		// Contour
		const float or_ = hovered ? 1.0f : 0.95f;
		const float og = hovered ? 0.92f : 0.78f;
		const float ob = hovered ? 0.65f : 0.35f;
		DrawLine(r.x, r.y, r.x + r.w, r.y, 2.0f, or_, og, ob);
		DrawLine(r.x, r.y + r.h, r.x + r.w, r.y + r.h, 2.0f, or_, og, ob);
		DrawLine(r.x, r.y, r.x, r.y + r.h, 2.0f, or_, og, ob);
		DrawLine(r.x + r.w, r.y, r.x + r.w, r.y + r.h, 2.0f, or_, og, ob);

		const float textY = r.y + (r.h - 7.0f * textScale) * 0.5f;
		render::DrawTextCentered(label, r.x + r.w * 0.5f, textY, textScale, 0.10f, 0.08f, 0.05f);
	}

	void RenderHelpOverlay(bool closeHovered) {
		const float cx = sim::kWorldWidth * 0.5f;
		// Voile chaud crépusculaire
		DrawFilledRect(0.0f, 0.0f, sim::kWorldWidth, sim::kWorldHeight, 0.06f, 0.04f, 0.03f, 0.80f);

		// Panneau principal (brun chocolat profond + liseré ambre/or)
		const float pw = 980.0f;
		const float ph = 568.0f;
		const float px = cx - pw * 0.5f;
		const float py = 78.0f;

		// Ombre portée
		DrawFilledRect(px + 8.0f, py + 10.0f, pw, ph, 0.02f, 0.01f, 0.01f, 0.55f);
		// Fond principal
		DrawFilledRect(px, py, pw, ph, 0.12f, 0.09f, 0.08f, 0.97f);
		// Bandeau titre chaleureux
		DrawFilledRect(px, py, pw, 86.0f, 0.19f, 0.13f, 0.09f, 1.0f);
		DrawFilledRect(px, py + 84.0f, pw, 3.0f, 1.0f, 0.72f, 0.22f, 0.95f);

		// Cadre doré
		DrawLine(px, py, px + pw, py, 3.0f, 1.0f, 0.74f, 0.24f);
		DrawLine(px, py + ph, px + pw, py + ph, 3.0f, 1.0f, 0.74f, 0.24f, 0.85f);
		DrawLine(px, py, px, py + ph, 2.5f, 1.0f, 0.74f, 0.24f, 0.75f);
		DrawLine(px + pw, py, px + pw, py + ph, 2.5f, 1.0f, 0.74f, 0.24f, 0.75f);

		render::DrawTextCentered("BIENVENUE EN VILLE !", cx, py + 18.0f, 3.8f, 1.0f, 0.84f, 0.30f);
		render::DrawTextCentered("GUIDE RAPIDE  -  LE TAXI CONTRE LE BENSKIN  (PAUSE)", cx, py + 56.0f, 1.8f, 0.95f, 0.86f, 0.72f);

		// ── Deux cartes commandes (Taxi & Benskin) ────────────────────────────
		const float cardW = 446.0f;
		const float cardH = 226.0f;
		const float cardY = py + 108.0f;
		const float taxiX = cx - cardW - 18.0f;
		const float motoX = cx + 18.0f;

		// Carte Taxi (or/ambre)
		DrawFilledRect(taxiX, cardY, cardW, cardH, 0.16f, 0.13f, 0.10f, 0.95f);
		DrawFilledRect(taxiX, cardY, cardW, 38.0f, 0.95f, 0.72f, 0.12f, 0.95f);
		render::DrawTextCentered("TAXI JAUNE  (SLOT 1)", taxiX + cardW * 0.5f, cardY + 11.0f, 2.2f, 0.12f, 0.08f, 0.03f);

		float y = cardY + 52.0f;
		render::DrawText("Z / S        : AVANCER / RECULER", taxiX + 20.0f, y, 1.8f, 0.98f, 0.93f, 0.82f); y += 26.0f;
		render::DrawText("Q / D        : GAUCHE / DROITE", taxiX + 20.0f, y, 1.8f, 0.98f, 0.93f, 0.82f); y += 26.0f;
		render::DrawText("ESPACE       : FREINER", taxiX + 20.0f, y, 1.8f, 0.98f, 0.93f, 0.82f); y += 26.0f;
		render::DrawText("E            : PRENDRE / NEGOCIER", taxiX + 20.0f, y, 1.8f, 1.0f, 0.86f, 0.35f); y += 30.0f;
		DrawLine(taxiX + 18.0f, y - 8.0f, taxiX + cardW - 18.0f, y - 8.0f, 1.5f, 1.0f, 0.75f, 0.25f, 0.4f);
		render::DrawText("3 PASSAGERS MAX  |  BOUCHONS: -70%", taxiX + 20.0f, y + 2.0f, 1.65f, 0.95f, 0.80f, 0.58f); y += 24.0f;
		render::DrawText("DEPOT A REMBOURSER : 2500 FCFA", taxiX + 20.0f, y + 2.0f, 1.65f, 1.0f, 0.68f, 0.48f);

		// Carte Benskin (turquoise/cyan chaleureux)
		DrawFilledRect(motoX, cardY, cardW, cardH, 0.12f, 0.14f, 0.15f, 0.95f);
		DrawFilledRect(motoX, cardY, cardW, 38.0f, 0.16f, 0.78f, 0.90f, 0.95f);
		render::DrawTextCentered("BENSKIN CYAN  (SLOT 2)", motoX + cardW * 0.5f, cardY + 11.0f, 2.2f, 0.05f, 0.12f, 0.14f);

		y = cardY + 52.0f;
		render::DrawText("HAUT / BAS   : AVANCER / RECULER", motoX + 20.0f, y, 1.8f, 0.90f, 0.97f, 0.98f); y += 26.0f;
		render::DrawText("GAUCHE/DROITE: DIRIGER", motoX + 20.0f, y, 1.8f, 0.90f, 0.97f, 0.98f); y += 26.0f;
		render::DrawText("SHIFT DROIT  : FREINER", motoX + 20.0f, y, 1.8f, 0.90f, 0.97f, 0.98f); y += 26.0f;
		render::DrawText("ENTREE       : PRENDRE / NEGOCIER", motoX + 20.0f, y, 1.8f, 0.45f, 0.94f, 1.0f); y += 30.0f;
		DrawLine(motoX + 18.0f, y - 8.0f, motoX + cardW - 18.0f, y - 8.0f, 1.5f, 0.20f, 0.80f, 0.92f, 0.4f);
		render::DrawText("1 PASSAGER MAX   |  BOUCHONS: -25%", motoX + 20.0f, y + 2.0f, 1.65f, 0.72f, 0.92f, 0.95f); y += 24.0f;
		render::DrawText("PEUR < 40 = POURBOIRE +20% !", motoX + 20.0f, y + 2.0f, 1.65f, 0.48f, 0.96f, 0.65f);

		// ── Bloc Règles du jeu ────────────────────────────────────────────────
		const float rulesY = cardY + cardH + 20.0f;
		const float rulesW = cardW * 2.0f + 36.0f;
		DrawFilledRect(taxiX, rulesY, rulesW, 134.0f, 0.16f, 0.12f, 0.10f, 0.92f);
		DrawLine(taxiX, rulesY, taxiX + rulesW, rulesY, 2.0f, 1.0f, 0.70f, 0.28f, 0.65f);
		render::DrawText("LES REGLES DE LA SOIREE (180 SECONDES) :", taxiX + 20.0f, rulesY + 12.0f, 1.9f, 1.0f, 0.84f, 0.34f);

		float ry = rulesY + 40.0f;
		render::DrawText("1. ARRETE-TOI PRES D'UN POINT VERT ET APPUIE SUR E / ENTREE.", taxiX + 20.0f, ry, 1.65f, 0.96f, 0.91f, 0.84f); ry += 22.0f;
		render::DrawText("2. APPUIE UNE 2E FOIS POUR VALIDER LE PRIX ET EMBARQUER.", taxiX + 20.0f, ry, 1.65f, 0.96f, 0.91f, 0.84f); ry += 22.0f;
		render::DrawText("3. DEPOSE LE CLIENT DANS L'ANNEAU DE TA COULEUR (A L'ARRET).", taxiX + 20.0f, ry, 1.65f, 0.96f, 0.91f, 0.84f); ry += 22.0f;
		render::DrawText("4. MEME CLIENT ? LE PLUS PROCHE GAGNE. MEILLEURE RECETTE GAGNE !", taxiX + 20.0f, ry, 1.65f, 0.52f, 0.96f, 0.66f);

		// Bouton de fermeture chaleureux
		DrawWarmButton(kHelpCloseBtnRect, "C'EST PARTI !", closeHovered, 0.96f, 0.70f, 0.18f, 2.1f);
		render::DrawText("R : NOUVELLE SOIREE", px + 36.0f, py + ph - 36.0f, 1.6f, 0.82f, 0.74f, 0.64f);
		render::DrawText("H / F1 : AIDE   ECHAP : QUITTER", px + pw - 360.0f, py + ph - 36.0f, 1.6f, 0.82f, 0.74f, 0.64f);
	}

	int RunSelfTest() {
		sim::Simulation sim;
		sim.Reset(42u, false);
		const uint32_t cid = sim.SpawnClientManual({300.0f, 360.0f}, {700.0f, 360.0f}, 25.0f);
		if (cid == 0u) return 1;

		sim.GetVehicleMut(0).pos = {300.0f, 360.0f};
		sim.GetVehicleMut(1).pos = {305.0f, 360.0f};
		sim.SubmitClaim(0, cid);
		sim.SubmitClaim(1, cid);
		sim.Step(sim::kSimFixedDt);

		int approved = 0;
		for (uint32_t i = 0; i < sim.LastVerdictCount(); ++i) {
			if (sim.LastVerdicts()[i].approved) approved++;
		}
		if (approved != 1) {
			std::fprintf(stderr, "[TaxiVsBenskin] selftest FAIL: approved=%d\n", approved);
			return 2;
		}
		std::printf("[TaxiVsBenskin] selftest PASS\n");
		return 0;
	}

} // namespace

int main(int argc, char **argv) {
	for (int i = 1; i < argc; ++i) {
		if (std::strcmp(argv[i], "--selftest") == 0) {
			return RunSelfTest();
		}
	}

	Display *dpy = XOpenDisplay(nullptr);
	if (!dpy) {
		std::fprintf(stderr, "Erreur : impossible d'ouvrir le display X11 (DISPLAY non defini ?)\n");
		return 1;
	}

	GLint att[] = {GLX_RGBA, GLX_DOUBLEBUFFER, None};
	XVisualInfo *vi = glXChooseVisual(dpy, DefaultScreen(dpy), att);
	if (!vi) {
		std::fprintf(stderr, "Erreur : aucun visuel GLX RGBA double-buffer disponible.\n");
		XCloseDisplay(dpy);
		return 1;
	}

	Window root = DefaultRootWindow(dpy);
	Colormap cmap = XCreateColormap(dpy, root, vi->visual, AllocNone);
	XSetWindowAttributes swa{};
	swa.colormap = cmap;
	swa.event_mask = ExposureMask | KeyPressMask | KeyReleaseMask |
					 ButtonPressMask | PointerMotionMask | StructureNotifyMask;

	const unsigned int winW = static_cast<unsigned int>(sim::kWorldWidth);
	const unsigned int winH = static_cast<unsigned int>(sim::kWorldHeight);
	Window win = XCreateWindow(dpy, root, 0, 0, winW, winH, 0, vi->depth, InputOutput,
							   vi->visual, CWColormap | CWEventMask, &swa);

	Atom wmDelete = XInternAtom(dpy, "WM_DELETE_WINDOW", False);
	XSetWMProtocols(dpy, win, &wmDelete, 1);
	XStoreName(dpy, win, "AN2-J04 - Le taxi contre le benskin");
	XMapWindow(dpy, win);

	GLXContext glc = glXCreateContext(dpy, vi, nullptr, GL_TRUE);
	glXMakeCurrent(dpy, win, glc);

	glEnable(GL_BLEND);
	glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

	sim::Simulation sim;
	sim.Reset(0x2026u, false);
	SpawnInitialClients(sim);

	std::printf("=== AN2-J04 : Le taxi contre le benskin ===\n");
	std::printf("Taxi (jaune)   : Z/S/Q/D, Espace=frein, E=reclamer/negocier\n");
	std::printf("Benskin (cyan) : Fleches, ShiftDroit=frein, Entree=reclamer/negocier\n");
	std::printf("R=reset, H/F1=aide, Echap=quitter\n");

	bool running = true;
	bool finishLogged = false;
	bool showHelp = false;
	bool hoverHelpBtn = false;
	bool hoverCloseBtn = false;
	bool z = false, s = false, q = false, d = false, space = false;
	bool up = false, down = false, left = false, right = false, rshift = false;
	int curW = static_cast<int>(winW);
	int curH = static_cast<int>(winH);

	float accumulator = 0.0f;
	auto lastTime = std::chrono::steady_clock::now();

	while (running) {
		while (XPending(dpy) > 0) {
			XEvent ev;
			XNextEvent(dpy, &ev);

			if (ev.type == ClientMessage && static_cast<Atom>(ev.xclient.data.l[0]) == wmDelete) {
				running = false;
			} else if (ev.type == ConfigureNotify) {
				curW = ev.xconfigure.width;
				curH = ev.xconfigure.height;
			} else if (ev.type == MotionNotify) {
				const float mx = static_cast<float>(ev.xmotion.x) * (sim::kWorldWidth / static_cast<float>(curW > 0 ? curW : 1));
				const float my = static_cast<float>(ev.xmotion.y) * (sim::kWorldHeight / static_cast<float>(curH > 0 ? curH : 1));
				hoverHelpBtn = kHelpBtnRect.Contains(mx, my);
				hoverCloseBtn = showHelp && kHelpCloseBtnRect.Contains(mx, my);
			} else if (ev.type == ButtonPress && ev.xbutton.button == Button1) {
				const float mx = static_cast<float>(ev.xbutton.x) * (sim::kWorldWidth / static_cast<float>(curW > 0 ? curW : 1));
				const float my = static_cast<float>(ev.xbutton.y) * (sim::kWorldHeight / static_cast<float>(curH > 0 ? curH : 1));
				if (kHelpBtnRect.Contains(mx, my)) {
					showHelp = !showHelp;
					lastTime = std::chrono::steady_clock::now();
				} else if (showHelp && kHelpCloseBtnRect.Contains(mx, my)) {
					showHelp = false;
					lastTime = std::chrono::steady_clock::now();
				}
			} else if (ev.type == KeyPress || ev.type == KeyRelease) {
				const bool pressed = (ev.type == KeyPress);
				const KeySym ks = XLookupKeysym(&ev.xkey, 0);

				switch (ks) {
					case XK_Escape:
						if (pressed) {
							if (showHelp) {
								showHelp = false;
								lastTime = std::chrono::steady_clock::now();
							} else {
								running = false;
							}
						}
						break;
					case XK_h: case XK_H: case XK_F1:
						if (pressed) {
							showHelp = !showHelp;
							lastTime = std::chrono::steady_clock::now();
						}
						break;
					case XK_z: case XK_Z: z = pressed; break;
					case XK_s: case XK_S: s = pressed; break;
					case XK_q: case XK_Q: q = pressed; break;
					case XK_d: case XK_D: d = pressed; break;
					case XK_space: space = pressed; break;
					case XK_Up: up = pressed; break;
					case XK_Down: down = pressed; break;
					case XK_Left: left = pressed; break;
					case XK_Right: right = pressed; break;
					case XK_Shift_R: rshift = pressed; break;
					case XK_e: case XK_E:
						if (pressed) AutoClaimOrOffer(sim, 0);
						break;
					case XK_Return:
						if (pressed) AutoClaimOrOffer(sim, 1);
						break;
					case XK_r: case XK_R:
						if (pressed) {
							sim.Reset(0x2026u + sim.Tick(), false);
							SpawnInitialClients(sim);
							finishLogged = false;
							std::printf("[Match] Reinitialise.\n");
						}
						break;
					default: break;
				}
			}
		}

		const auto now = std::chrono::steady_clock::now();
		float dt = std::chrono::duration<float>(now - lastTime).count();
		lastTime = now;
		if (dt > 0.1f) dt = 0.1f;

		sim::PlayerInput taxiIn;
		taxiIn.throttle = (z ? 1.0f : 0.0f) + (s ? -1.0f : 0.0f);
		taxiIn.steer = (d ? 1.0f : 0.0f) + (q ? -1.0f : 0.0f);
		taxiIn.brake = space;
		sim.SetInput(0, taxiIn);

		sim::PlayerInput motoIn;
		motoIn.throttle = (up ? 1.0f : 0.0f) + (down ? -1.0f : 0.0f);
		motoIn.steer = (right ? 1.0f : 0.0f) + (left ? -1.0f : 0.0f);
		motoIn.brake = rshift;
		sim.SetInput(1, motoIn);

		if (!showHelp) {
			accumulator += dt;
			while (accumulator >= sim::kSimFixedDt) {
				sim.Step(sim::kSimFixedDt);
				accumulator -= sim::kSimFixedDt;

				for (uint32_t i = 0; i < sim.LastVerdictCount(); ++i) {
					const auto &vd = sim.LastVerdicts()[i];
					if (vd.approved) {
						std::printf("[Arbiter] Client #%u attribue au slot %u (v%u)\n",
									vd.clientId, vd.playerSlot, vd.stateVersion);
					}
				}
				for (uint32_t i = 0; i < sim.LastEventCount(); ++i) {
					const auto &ev = sim.LastEvents()[i];
					if (ev.kind == sim::TripEventKind::Delivered) {
						std::printf("[Trip] Slot %u livre #%u : +%d (tip +%d) | Scores net -> Taxi=%d Benskin=%d\n",
									ev.playerSlot, ev.clientId, ev.amount, ev.tip,
									sim.GetVehicle(0).NetScore(), sim.GetVehicle(1).NetScore());
					} else if (ev.kind == sim::TripEventKind::CancelledByFear) {
						std::printf("[Fear] Client #%u annule dans le benskin (%d FCFA)\n", ev.clientId, ev.amount);
					}
				}
			}
		}

		// Rendu
		glViewport(0, 0, curW, curH);
		glMatrixMode(GL_PROJECTION);
		glLoadIdentity();
		glOrtho(0.0, sim::kWorldWidth, sim::kWorldHeight, 0.0, -1.0, 1.0);
		glMatrixMode(GL_MODELVIEW);
		glLoadIdentity();

		RenderWorld(sim);
		if (sim.IsFinished()) {
			if (!finishLogged) {
				finishLogged = true;
				std::printf("=== FIN DE SOIREE ===\n");
				std::printf("Taxi    : %d FCFA (courses=%u, brut=%d, tips=%d, depotRestant=%d, pen=%d)\n",
							sim.GetVehicle(0).NetScore(), sim.GetVehicle(0).tripsCompleted,
							sim.GetVehicle(0).grossEarnings, sim.GetVehicle(0).tips,
							sim.GetVehicle(0).depositRemaining, sim.GetVehicle(0).penalties);
				std::printf("Benskin : %d FCFA (courses=%u, brut=%d, tips=%d, annul=%u, pen=%d)\n",
							sim.GetVehicle(1).NetScore(), sim.GetVehicle(1).tripsCompleted,
							sim.GetVehicle(1).grossEarnings, sim.GetVehicle(1).tips,
							sim.GetVehicle(1).tripsCancelled, sim.GetVehicle(1).penalties);
			}
			RenderEndOfNightScreen(sim);
		}
		if (showHelp) {
			RenderHelpOverlay(hoverCloseBtn);
		}
		// Bouton d'aide permanent en bas à droite
		DrawWarmButton(kHelpBtnRect, showHelp ? "FERMER" : "? AIDE", hoverHelpBtn,
					   showHelp ? 0.92f : 0.98f, showHelp ? 0.42f : 0.72f, showHelp ? 0.28f : 0.20f, 2.0f);
		glXSwapBuffers(dpy, win);

		std::this_thread::sleep_for(std::chrono::milliseconds(8));
	}

	std::printf("Scores finaux -> Taxi: %d | Benskin: %d\n",
				sim.GetVehicle(0).NetScore(), sim.GetVehicle(1).NetScore());

	glXMakeCurrent(dpy, None, nullptr);
	glXDestroyContext(dpy, glc);
	XDestroyWindow(dpy, win);
	XFree(vi);
	XCloseDisplay(dpy);
	return 0;
}
