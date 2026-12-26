#include "Doors.h"

#include "Engine.h"
#include "Forms.h"
#include "Platform.h"
#include "Sounds.h"
#include "Try.h"

namespace Doors
{
	namespace
	{
		constexpr float kNear = 1200.0f;     // the sounds reach 900 units (SOMMono00900, as the game's own doors)
		constexpr float kLook = 1.0f;        // seconds between two looks round for doors
		constexpr float kPace = 3.2f;        // the swing's own: 0.98 s from side to side (doors5, doors6)
		constexpr float kFull = 214.0f;      // degrees a second: the hard push Arli heard; slower is softer by 20 log10 of it
		constexpr float kSlowest = 25.0f;    // slower than this nothing is heard
		constexpr float kBase = 6.0f;        // dB: all three alike, the balance Arli chose is in the files. 1 in build 39; Arli (2026-12-25): "bring down the overall volume of the door some"
		constexpr float kHigh = 65.0f;       // the leaves' middle over the floor

		struct Leaf
		{
			std::array<std::pair<double, float>, 32> last{};  // the newest first: when, how far open (degrees)
			int    known{ 0 };
			float  angle{ 0.0f };
			float  quick{ 0.0f };                             // degrees a second, over two or three pictures: known at once, but up to twice too much
			float  speed{ 0.0f }, middle{ 0.0f };             // the same over the last 0.06 s, and how far open it was in the middle of that time
			double when{ 0.0 };                               // the middle of that time
			float  wide{ 0.0f };      // how far it would swing out from here if nobody touched it: it only ever grows when somebody pushes
			float  least{ 0.0f };     // the smallest that was since the last push
			float  rest{ 0.0f };      // it is within a degree of this ...
			double restAt{ 0.0 };     // ... since then
			double still{ -9.0 };     // when it last hung still, shut
			float  most{ 0.0f };      // while it is being pushed
			double grew{ 0.0 };
			bool   pushed{ false };
			bool   passed{ false };   // its creak for this way through the middle has begun
			float  side{ 0.0f };
		};
		struct Pair
		{
			RE::ObjectRefHandle ref;
			RE::NiPoint3        at, turn;
			std::array<Leaf, 2> leaf;
			double              since{ 0.0 };      // seen, or moved in the workshop
			double              pushedAt{ -9.0 };  // the last push that was heard
			double              gauge{ -1.0 };     // a push has begun: how fast it is, is known a moment later
			float               fastest{ 0.0f };
			double              creakOut{ -1.0 };  // the first creak, just after the push
			float               creakSoft{ 0.0f };
			double              heardAt{ -9.0 };   // the last creak
			int                 passes{ 0 };       // through the middle since the push
			int                 leads{ -1 };       // the leaf whose passes are heard: one sound for the pair
			bool                here{ false };
		};
		std::vector<Pair> g_pairs;
		float             g_look{ 0.0f };
		double            g_now{ 0.0 };  // the game's own time, summed up
		int               g_heard{ 0 };

		float Softer(float a_speed) { return kBase + 20.0f * std::log10(kFull / std::clamp(a_speed, 1.0f, kFull)); }

		void Hear(const Pair& a_pair, std::uint32_t a_which, float a_softer, float a_pitch)
		{
			Sounds::Door(a_which, a_pair.at + RE::NiPoint3{ 0.0f, 0.0f, kHigh }, static_cast<int>(a_softer * 100.0f), a_pitch, Try::doorTrace || g_heard < 60);  // the log needn't have every door of a settlement for hours
			++g_heard;
		}

		void LookRound()
		{
			const auto world = RE::TES::GetSingleton();
			const auto me = RE::PlayerCharacter::GetSingleton();
			const std::array<const RE::TESForm*, 3> kinds{ Forms::Find<RE::TESForm>(Forms::kSaloonDoors), Forms::Find<RE::TESForm>(Forms::kSaloonDoors + 2), Forms::Find<RE::TESForm>(Forms::kSaloonDoors + 4) };
			for (auto& p : g_pairs) {
				p.here = false;
			}
			if (world && me) {
				world->ForEachReferenceInRange(me, kNear, [&](RE::TESObjectREFR* a_ref) {
					const auto base = a_ref ? a_ref->GetObjectReference() : nullptr;
					if (base && std::ranges::find(kinds, base) != kinds.end() && !a_ref->IsDeleted() && !a_ref->IsDisabled() && a_ref->Get3D()) {
						const auto known = std::ranges::find_if(g_pairs, [&](const Pair& p) { return p.ref.get().get() == a_ref; });
						if (known != g_pairs.end()) {
							known->here = true;
						} else {
							Pair p;
							p.ref = Engine::HandleOf(a_ref);
							p.at = a_ref->GetPosition();
							p.turn = a_ref->data.angle;
							p.since = g_now;
							p.here = true;
							g_pairs.push_back(p);
						}
					}
					return RE::BSContainer::ForEachResult::kContinue;
				});
			}
			std::erase_if(g_pairs, [](const Pair& p) { return !p.here; });
		}

		// How far a leaf is open, in degrees: turned against the node its hinge hangs on
		bool Angle(RE::NiAVObject* a_root, const RE::BSFixedString& a_name, float& a_out)
		{
			const auto leaf = a_root->GetObjectByName(a_name);
			if (!leaf || !leaf->parent) {
				return false;
			}
			const auto &p = leaf->parent->world.rotate.entry, &l = leaf->world.rotate.entry;
			a_out = std::atan2(p[0].x * l[0].y + p[1].x * l[1].y + p[2].x * l[2].y, p[0].x * l[0].x + p[1].x * l[1].x + p[2].x * l[2].x) * 57.29578f;
			return std::isfinite(a_out);
		}

		void Follow(Leaf& a_leaf, float a_angle)
		{
			std::ranges::shift_right(a_leaf.last, 1);
			a_leaf.last[0] = { g_now, a_angle };
			a_leaf.known = std::min(a_leaf.known + 1, static_cast<int>(a_leaf.last.size()));
			a_leaf.angle = a_angle;
			// The leaves move in the physics' steps, the time goes by the pictures': from one picture to the next the speed jumps by half (doors9, 2026-12-25). So the straight line that lies best through the last few places
			const auto line = [&](double a_seconds, float& a_speed, float* a_middle, double* a_when) {
				double t = 0.0, d = 0.0, tt = 0.0, td = 0.0;
				int    n = 0;
				for (; n < a_leaf.known && (n < 3 || g_now - a_leaf.last[n].first <= a_seconds); ++n) {
					const double at = a_leaf.last[n].first - g_now, open = a_leaf.last[n].second;
					t += at;
					d += open;
					tt += at * at;
					td += at * open;
				}
				const double spread = tt - t * t / n;
				a_speed = spread > 1e-9 ? static_cast<float>((td - t * d / n) / spread) : 0.0f;
				if (a_middle) {
					*a_middle = static_cast<float>(d / n);
					*a_when = g_now + t / n;
				}
			};
			line(0.028, a_leaf.quick, nullptr, nullptr);
			line(0.06, a_leaf.speed, &a_leaf.middle, &a_leaf.when);
			a_leaf.wide = std::hypot(a_leaf.middle, a_leaf.speed / kPace);
			if (std::abs(a_angle - a_leaf.rest) > 1.0f) {
				a_leaf.rest = a_angle;
				a_leaf.restAt = g_now;
			} else if (g_now - a_leaf.restAt > 0.2 && std::abs(a_angle) < 6.0f) {
				a_leaf.still = g_now;
			}
		}

		void Step(Pair& a_pair, RE::TESObjectREFR* a_ref)
		{
			static const RE::BSFixedString names[2]{ "LeafL", "LeafR" };
			const auto                     root = a_ref->Get3D();
			std::array<float, 2>           open{};
			if (!root || !Angle(root, names[0], open[0]) || !Angle(root, names[1], open[1])) {
				a_pair.since = g_now;
				return;
			}
			if (a_ref->GetPosition().GetDistance(a_pair.at) > 0.5f || (a_ref->data.angle - a_pair.turn).Length() > 0.01f) {  // carried about in the workshop
				a_pair.at = a_ref->GetPosition();
				a_pair.turn = a_ref->data.angle;
				a_pair.since = g_now;
			}
			for (int i = 0; i < 2; ++i) {
				Follow(a_pair.leaf[i], open[i]);
			}
			if (Try::doorTrace) {
				REX::INFO("DOOR {:.3f} {:.1f} {:.1f} speed {:.0f} {:.0f} wide {:.1f} {:.1f}", g_now, open[0], open[1], a_pair.leaf[0].speed, a_pair.leaf[1].speed, a_pair.leaf[0].wide, a_pair.leaf[1].wide);
			}
			if (g_now - a_pair.since < 0.7) {  // just there, just loaded or just put down: they settle
				for (auto& l : a_pair.leaf) {
					l.least = l.wide;
					l.pushed = false;
				}
				a_pair.gauge = a_pair.creakOut = -1.0;
				return;
			}

			// a push: a leaf would swing out farther than a moment ago
			for (auto& l : a_pair.leaf) {
				if (l.pushed) {
					if (l.wide > l.most + 0.5f) {
						l.most = l.wide;
						l.grew = g_now;
					} else if (g_now - l.grew > 0.15) {
						l.pushed = false;
						l.least = l.wide;
					}
					continue;
				}
				l.least = std::min(l.least, l.wide);
				const bool rested = g_now - l.still < 0.25;  // else it swings, or somebody stands against it: only what is clearly a new push
				if (rested ? std::hypot(l.angle, l.quick / kPace) > l.least + 8.0f && std::abs(l.quick) > kSlowest : l.wide > l.least + 15.0f && std::abs(l.speed) > 60.0f) {
					l.pushed = true;
					l.most = l.wide;
					l.grew = g_now;
					if (a_pair.gauge < 0.0 && g_now - std::max(a_pair.pushedAt, a_pair.heardAt) > 0.3) {
						a_pair.gauge = g_now;
						a_pair.fastest = 0.0f;
					}
				}
			}
			if (a_pair.gauge >= 0.0) {
				a_pair.fastest = std::max({ a_pair.fastest, std::abs(a_pair.leaf[0].quick), std::abs(a_pair.leaf[1].quick) });
				if (g_now - a_pair.gauge >= Try::doorGauge || a_pair.fastest >= kFull) {
					const float softer = Softer(a_pair.fastest);
					Hear(a_pair, Forms::kDoorPush, softer, 1.0f);
					a_pair.pushedAt = g_now;
					a_pair.creakOut = g_now + 0.02;
					a_pair.creakSoft = softer;
					a_pair.passes = 0;
					a_pair.leads = -1;
					a_pair.gauge = -1.0;
				}
			}
			if (a_pair.creakOut >= 0.0 && g_now >= a_pair.creakOut) {
				Hear(a_pair, Forms::kDoorCreakOut, a_pair.creakSoft, 1.0f);
				a_pair.creakOut = -1.0;
				a_pair.heardAt = g_now;
			}

			// through the middle: the creak begins a little before it
			for (int i = 0; i < 2; ++i) {
				auto&       l = a_pair.leaf[i];
				const auto& other = a_pair.leaf[1 - i];
				const float fast = std::abs(l.speed), through = l.wide * kPace;  // how fast it is now, and in the middle
				if (l.passed && l.angle * l.side < 0.0f && std::abs(l.angle) > 2.0f) {
					l.passed = false;  // on the other side now
				}
				if (l.passed || l.angle * l.speed >= 0.0f || fast < kSlowest || through < kSlowest || std::atan2(kPace * std::abs(l.middle), fast) / kPace - (g_now - l.when) > Try::doorAhead) {
					continue;
				}
				l.passed = true;
				l.side = l.angle;
				// the two leaves are up to a fifth of a second apart (doors7): one of them is heard, the first that comes through after the push, unless it hardly moves beside the other
				const bool much = l.wide > 0.6f * other.wide;
				if (!much || (a_pair.leads == 1 - i && other.wide > 0.6f * l.wide) || a_pair.gauge >= 0.0 || g_now - std::max(a_pair.pushedAt, a_pair.heardAt) < 0.3) {
					continue;
				}
				constexpr float pitch[2]{ 0.95f, 1.02f }, little[3]{ 1.0f, 1.015f, 0.99f };  // as Arli heard them
				const int       n = a_pair.passes++;
				a_pair.leads = i;
				a_pair.heardAt = g_now;
				Hear(a_pair, n % 2 ? Forms::kDoorCreakOut : Forms::kDoorCreakBack, Softer(through), pitch[n % 2] * little[n % 3]);
			}
		}
	}

	void Forget()
	{
		g_pairs.clear();
		g_look = 0.0f;
	}

	void Update(float a_seconds)
	{
		if (!Try::doorSounds || a_seconds <= 0.0f) {
			return;
		}
		g_now += a_seconds;
		g_look -= a_seconds;
		if (g_look <= 0.0f) {
			g_look = kLook;
			LookRound();
		}
		for (auto& p : g_pairs) {
			if (const auto ref = p.ref.get(); ref && !ref->IsDeleted() && !ref->IsDisabled()) {
				Step(p, ref.get());
			}
		}
	}
}
