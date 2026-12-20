// =============================================================================
// main.cpp — Application autonome X11 + OpenGL/GLX pour AN2-J04
// 100 % indépendante de Nkentseu (compilable sur Kali Linux Purple avec Jenga).
// Contrôles :
//   - Taxi (jaune, slot 0)    : W/S/A/D, Espace = frein, E = réclamer/négocier
//   - Benskin (cyan, slot 1)  : Flèches, Shift droit = frein, Entrée = réclamer/négocier
//   - Global                  : R = reset, Échap = quitter
// Option headless : --selftest
// =============================================================================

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

		// 5. Bandeau HUD en haut (temps restant + congestion + barres dépôt/score)
		DrawFilledRect(0.0f, 0.0f, sim::kWorldWidth, 26.0f, 0.06f, 0.07f, 0.09f, 0.88f);
		const float timeRatio = sim.RemainingTime() / sim.Rules().matchDurationSec;
		DrawFilledRect(20.0f, 8.0f, 300.0f, 10.0f, 0.2f, 0.2f, 0.22f);
		DrawFilledRect(20.0f, 8.0f, 300.0f * timeRatio, 10.0f, 0.35f, 0.85f, 0.45f);

		DrawFilledRect(490.0f, 8.0f, 300.0f, 10.0f, 0.2f, 0.2f, 0.22f);
		DrawFilledRect(490.0f, 8.0f, 300.0f * sim.GlobalCongestion(), 10.0f, 0.95f, 0.30f, 0.18f);

		// Dépôt restant taxi (jaune)
		const float depRatio = 1.0f - (static_cast<float>(sim.GetVehicle(0).depositRemaining) /
									   static_cast<float>(sim.Rules().taxiInitialDeposit));
		DrawFilledRect(960.0f, 8.0f, 300.0f, 10.0f, 0.2f, 0.2f, 0.22f);
		DrawFilledRect(960.0f, 8.0f, 300.0f * (depRatio > 0.0f ? depRatio : 0.0f), 10.0f, 1.0f, 0.80f, 0.0f);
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
	swa.event_mask = ExposureMask | KeyPressMask | KeyReleaseMask | StructureNotifyMask;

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
	std::printf("Taxi (jaune)   : W/S/A/D, Espace=frein, E=reclamer/negocier\n");
	std::printf("Benskin (cyan) : Fleches, ShiftDroit=frein, Entree=reclamer/negocier\n");
	std::printf("R=reset, Echap=quitter\n");

	bool running = true;
	bool w = false, s = false, a = false, d = false, space = false;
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
			} else if (ev.type == KeyPress || ev.type == KeyRelease) {
				const bool pressed = (ev.type == KeyPress);
				const KeySym ks = XLookupKeysym(&ev.xkey, 0);

				switch (ks) {
					case XK_Escape: if (pressed) running = false; break;
					case XK_w: case XK_W: w = pressed; break;
					case XK_s: case XK_S: s = pressed; break;
					case XK_a: case XK_A: a = pressed; break;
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
		taxiIn.throttle = (w ? 1.0f : 0.0f) + (s ? -1.0f : 0.0f);
		taxiIn.steer = (d ? 1.0f : 0.0f) + (a ? -1.0f : 0.0f);
		taxiIn.brake = space;
		sim.SetInput(0, taxiIn);

		sim::PlayerInput motoIn;
		motoIn.throttle = (up ? 1.0f : 0.0f) + (down ? -1.0f : 0.0f);
		motoIn.steer = (right ? 1.0f : 0.0f) + (left ? -1.0f : 0.0f);
		motoIn.brake = rshift;
		sim.SetInput(1, motoIn);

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

		// Rendu
		glViewport(0, 0, curW, curH);
		glMatrixMode(GL_PROJECTION);
		glLoadIdentity();
		glOrtho(0.0, sim::kWorldWidth, sim::kWorldHeight, 0.0, -1.0, 1.0);
		glMatrixMode(GL_MODELVIEW);
		glLoadIdentity();

		RenderWorld(sim);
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
