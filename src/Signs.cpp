#include "Signs.h"

#include "Guests.h"
#include "Strip.h"
#include "Texts.h"
#include "Try.h"

namespace Signs
{
	namespace
	{
		using Event = Poker::Event;
		using Texts::Id;

		std::array<Strip::Sign, 6> g_signs;
		bool                       g_logged{ false };
		bool                       g_hidden{ false };

		void Put(int a_place, std::string a_what, std::string a_amount = {}, bool a_lit = false, bool a_dim = false)
		{
			if (a_place >= 0 && a_place < 6) {
				g_signs[a_place] = { std::move(a_what), std::move(a_amount), a_lit, a_dim };
			}
		}

		RE::NiPoint3 Head(RE::Actor* a_who)  // as Cuts.cpp
		{
			if (const float over = Guests::Over(a_who); over > 0.0f) {
				return Guests::Barrel(a_who, over);
			}
			const auto root = a_who->Get3D();
			const auto people = root ? root->GetObjectByName("HEAD") : nullptr;
			const auto head = people || !root ? people : root->GetObjectByName("HeadNod");  // people, robots
			return head ? head->world.translate : a_who->data.location + RE::NiPoint3(0.0f, 0.0f, 85.0f);
		}
	}

	void Saw(const Event& a_event)
	{
		if (!Try::signs) {
			return;
		}
		const int seat = a_event.seat;
		switch (a_event.type) {
		case Event::kHandStart:
			g_signs = {};
			break;
		case Event::kPostSmall:
			Put(seat, Texts::Say(Id::SignSmallBlind), Texts::Number(a_event.amount));
			break;
		case Event::kPostBig:
			Put(seat, Texts::Say(Id::SignBigBlind), Texts::Number(a_event.amount));
			break;
		case Event::kFold:
			Put(seat, Texts::Say(Id::SignFolded), {}, false, true);
			break;
		case Event::kCheck:
			Put(seat, Texts::Say(Id::SignCheck));
			break;
		case Event::kCall:
			Put(seat, Texts::Say(a_event.allIn ? Id::SignCallsAllIn : Id::SignCall), Texts::Number(a_event.amount));
			break;
		case Event::kBet:
			Put(seat, Texts::Say(a_event.allIn ? Id::SignAllIn : Id::SignBet), Texts::Number(a_event.to));
			break;
		case Event::kRaise:
			Put(seat, Texts::Say(a_event.allIn ? Id::SignAllIn : Id::SignRaiseTo), Texts::Number(a_event.to));
			break;
		case Event::kCollect:  // the round of bets is over: only who folded keeps a sign
			for (auto& s : g_signs) {
				if (!s.dim) {
					s = {};
				}
			}
			break;
		case Event::kShow:
			Put(seat, a_event.value ? Texts::Hand(a_event.value, Texts::As::kSign) : Texts::Say(Id::SignShows));  // "TWO PAIR", not which ones
			break;
		case Event::kMuck:
			Put(seat, Texts::Say(Id::SignMucks), {}, false, true);
			break;
		case Event::kWin:
			Put(seat, Texts::Say(Id::SignWins), Texts::Number(a_event.amount), true);
			break;
		case Event::kOut:
			Put(seat, Texts::Say(a_event.amount > 0 ? Id::SignOut : Try::backAtOnce ? Id::SignBroke : Id::SignSitsOut), {}, false, true);
			break;
		case Event::kBack:
			Put(seat, Texts::Say(Id::SignBuysIn), Texts::Number(a_event.amount));
			break;
		default:
			return;
		}
		Strip::SetSigns(g_signs);
	}

	void SitsOut(int a_place)
	{
		if (Try::signs) {
			Put(a_place, Texts::Say(Id::SignSitsOut), {}, false, true);
			Strip::SetSigns(g_signs);
		}
	}

	void Turn(int a_place, int a_player)
	{
		if (!Try::signs) {
			return;
		}
		for (auto& s : g_signs) {  // a win is lit too, but no turn comes while one is up
			s.lit = false;
		}
		if (a_place != a_player) {
			Put(a_place, Texts::Say(Id::SignThinking), {}, true);
		}
		Strip::SetSigns(g_signs);
	}

	void Hide(bool a_hide) { g_hidden = a_hide; }

	void Clear()
	{
		g_signs = {};
		g_hidden = false;
		Strip::SetSigns(g_signs);
		Strip::PlaceSigns({}, {});
	}

	void Update(const std::array<RE::Actor*, 6>& a_who)
	{
		if (!Try::signs) {
			return;
		}
		std::array<std::array<float, 3>, 6> at{};
		std::array<Strip::Body, 6>          bodies{};
		const auto                          camera = RE::Main::WorldRootCamera();
		for (int i = 0; i < 6 && camera && !g_hidden; ++i) {  // Drinking Buddy, with or without a sign of his own
			if (a_who[i] && a_who[i]->Get3D() && Guests::Over(a_who[i]) > 0.0f) {
				constexpr float kHalf = 30.0f;  // his lid
				const auto      lid = Guests::Barrel(a_who[i], 0.0f), low = Guests::Barrel(a_who[i], 90.0f);
				RE::NiPoint3    side{ lid.y - camera->world.translate.y, camera->world.translate.x - lid.x, 0.0f };
				side = side * (kHalf / std::max(1.0f, side.Length()));
				const auto&  port = camera->port;
				float        x[3]{}, y[3]{}, z[3]{};
				if (camera->WorldPtToScreenPt3(lid - side, x[0], y[0], z[0], 1e-5f) && camera->WorldPtToScreenPt3(lid + side, x[1], y[1], z[1], 1e-5f) && camera->WorldPtToScreenPt3(low, x[2], y[2], z[2], 1e-5f) &&
					z[0] > 0.0f && z[1] > 0.0f && z[2] > 0.0f) {
					const auto across = [&](int k) { return (x[k] - port.left) / (port.right - port.left); };
					const auto down = [&](int k) { return (port.top - y[k]) / (port.top - port.bottom); };
					bodies[i] = { std::min(across(0), across(1)), std::min(down(0), down(1)), std::max(across(0), across(1)), down(2), (a_who[i]->data.location - camera->world.translate).Length() };
				}
			}
		}
		for (int i = 0; i < 6 && camera; ++i) {
			if (g_signs[i].what.empty() || g_hidden || !a_who[i] || !a_who[i]->Get3D()) {
				continue;
			}
			float x = 0.0f, y = 0.0f, z = 0.0f;
			if (camera->WorldPtToScreenPt3(Head(a_who[i]) + RE::NiPoint3(0.0f, 0.0f, std::max(16.0f, Guests::Over(a_who[i]) + 2.0f)), x, y, z, 1e-5f) && z > 0.0f) {
				const auto& port = camera->port;  // the game's own: left 0, right 1, top 1, bottom 0
				const float across = (x - port.left) / (port.right - port.left), down = (port.top - y) / (port.top - port.bottom);
				if (!g_logged) {
					g_logged = true;
					REX::INFO("signs: the camera's port {:.2f} {:.2f} {:.2f} {:.2f}; the first sign at {:.3f} {:.3f}, {:.2f} deep", port.left, port.right, port.top, port.bottom, across, down, z);
				}
				if (across > -0.1f && across < 1.1f && down > -0.1f && down < 1.1f) {
					at[i] = { across, down, (a_who[i]->data.location - camera->world.translate).Length() };
				}
			}
		}
		Strip::PlaceSigns(at, bodies);
	}
}
