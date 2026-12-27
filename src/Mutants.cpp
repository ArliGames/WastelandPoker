#include "Mutants.h"

#include "Engine.h"
#include "Forms.h"
#include "Try.h"
#include "poker/Player.h"

#include <array>
#include <random>

namespace Mutants
{
	namespace
	{
		// Seconds, as in tools\anim\strong.py. All of them, the way of sitting too, are dyn_talkGeneric, as with robots: the behaviour a super mutant has in a chair (FurnitureNoMirrorBehavior) doesn't know people's endless
		// one, dyn_ActivationLoop, though the game says yes to it. So until build 48 he never sat in our way: after every movement he was back in the game's own, with his hands 8 to 16 units in the wood, until the
		// next one (strong6, strong7; Arli, 2026-12-25: "Strong's hands going into the table"). One goes straight into the next, half a second long, and in that time nothing new is taken (soon1)
		struct Movement
		{
			const char* name;
			float       seconds;
		};
		constexpr Movement kMovements[]{ { "Tap", 2.6f }, { "Push", 4.2f }, { "Win", 6.0f }, { "Sulk", 6.0f }, { "Scratch", 6.8f }, { "Stare1", 9.0f }, { "Stare2", 9.0f }, { "Stare3", 9.0f }, { "Stare4", 9.0f }, { "Stare5", 9.0f },
			{ "Stare1In", 9.0f }, { "Stare1Back", 9.0f }, { "Stare5In", 9.0f }, { "Stare5Back", 9.0f } };
		// While a clip gives way to the next, the game begins it anew, and a quarter of its first half second shows through: a clip has to end in the pose it began with, or he jerks towards that one (stage178, stage179)
		constexpr float    kSits = 40.0f, kOver = 1.0f, kBlends = 0.55f;
		constexpr float    kStill[]{ 1.4f, 1.5f, 1.5f, 1.3f, 1.3f, 1.3f, 1.3f, 1.3f, 1.3f, 1.3f, 1.3f, 1.3f, 1.3f, 1.3f };  // how long nothing moves at the end: there the way of sitting comes back in. Not later than a second before the end, or the game is quicker (strong8)

		struct Mutant
		{
			RE::ObjectRefHandle who;
			What                does{ What::kNothing }, next{ What::kNothing };
			float               left{ 0.0f };    // seconds until what he does is over, or his way of sitting has to begin again
			float               blends{ 0.0f };  // seconds until something new is taken
			float               calm{ 0.0f };    // seconds until he moves of his own accord
			bool                waits{ false };  // no game has him yet
		};
		std::array<Mutant, Poker::kSeats> g_mutants;
		std::mt19937                      g_random{ std::random_device{}() };

		float Between(float a_low, float a_high) { return std::uniform_real_distribution<float>(a_low, a_high)(g_random); }

		bool Staring(const Mutant& m) { return m.does >= What::kStare; }

		// Which of the stares at somebody beside him: leaning on the table or leaning back moves their face by 20 degrees for him, and one stare for all looked past it at the middle of the head (Arli, 2026-12-27).
		// The angles to his left are those of strong.py's STARES, his head is where it is in the middle of a stare
		struct Beside
		{
			int   movement;  // counted from kStare
			float faces;
		};
		constexpr Beside kLeft[]{ { 5, 44.4f }, { 0, 51.5f }, { 6, 59.6f } }, kRight[]{ { 7, -49.1f }, { 4, -54.4f }, { 8, -68.2f } };

		int Which(RE::Actor* a_actor, int a_chair, const RE::NiPoint3& a_face)
		{
			if (a_chair != 1 && a_chair != 5) {
				return a_chair - 1;
			}
			const bool  left = a_chair == 1;
			const float s = std::sin(a_actor->data.angle.z), c = std::cos(a_actor->data.angle.z);
			const auto  d = a_face - a_actor->data.location;
			const float right = d.x * c - d.y * s - (left ? -9.0f : 6.0f), ahead = d.x * s + d.y * c - 20.0f;
			const float is = std::atan2(-right, ahead) * 57.29578f;
			const auto  best = std::ranges::min_element(left ? kLeft : kRight, {}, [&](const Beside& b) { return std::abs(b.faces - is); });
			REX::INFO("their face is {:.0f} degrees to his left: the stare for {:.0f}", is, best->faces);
			return best->movement;
		}

		bool Play(Mutant& m, RE::Actor* a_actor, What a_what)  // kNothing: the way of sitting
		{
			a_actor->SetGraphVariableBool("bDoNotInterrupt", !m.waits);  // or the game's gesture for every line he says takes the place of ours, as with robots (Guests.cpp, OwnGestures)
			const int  i = static_cast<int>(a_what), stare = i - static_cast<int>(What::kStare);
			const auto idle = Forms::Find<RE::TESIdleForm>(stare >= 0 ? Forms::kMutantStares + static_cast<std::uint32_t>(stare) : Forms::kMutant + static_cast<std::uint32_t>(i + 1));
			const bool ok = Engine::PlayIdle(a_actor, idle);
			REX::INFO("{}: {}{}", a_actor->GetDisplayFullName(), i < 0 ? "sits" : kMovements[i].name, ok ? "" : " REFUSED");
			m.blends = kBlends;
			if (ok) {
				m.does = a_what;
				m.left = i < 0 ? kSits - kOver : kMovements[i].seconds - std::max(kBlends, kStill[i]);
			}
			return ok;
		}

		void Step(Mutant& m, RE::Actor* a_actor)
		{
			if (m.blends > 0.0f || (m.does != What::kNothing && m.left > 0.0f)) {
				return;
			}
			if (m.next != What::kNothing) {
				if (Play(m, a_actor, m.next)) {
					m.next = What::kNothing;
				}
			} else if (m.left <= 0.0f) {
				Play(m, a_actor, What::kNothing);
			}
		}
	}

	bool Is(RE::Actor* a_actor) { return Try::mutants && a_actor && a_actor->race && a_actor->race->GetFormID() == 0x0001A009; }  // SuperMutantRace

	void Sit(int a_place, RE::Actor* a_actor)
	{
		auto& m = g_mutants[a_place];
		m = {};
		m.who = Engine::HandleOf(a_actor);
		m.calm = Between(20.0f, 40.0f);
		Step(m, a_actor);
	}

	void Waits(int a_place, RE::Actor* a_actor, float a_seconds)
	{
		if (!Is(a_actor) || a_place < 0 || a_place >= Poker::kSeats) {
			return;
		}
		auto& m = g_mutants[a_place];
		if (Engine::AsActor(m.who) != a_actor) {
			m = {};
			m.who = Engine::HandleOf(a_actor);
			m.waits = true;
		}
		if (m.waits) {
			m.left -= a_seconds;
			m.blends -= a_seconds;
			Step(m, a_actor);
		}
	}

	void Leave(int a_place)
	{
		if (const auto actor = Engine::AsActor(g_mutants[a_place].who)) {
			Engine::Event(actor, "idleStop");
			actor->SetGraphVariableBool("bDoNotInterrupt", false);
		}
		g_mutants[a_place] = {};
	}

	void Forget() { g_mutants = {}; }

	void Drop(int a_place) { g_mutants[a_place] = {}; }

	void Do(int a_place, What a_what)
	{
		auto&      m = g_mutants[a_place];
		const auto actor = Engine::AsActor(m.who);
		if (!actor || a_what == What::kNothing || a_what == m.does || (a_what == What::kSulk && Staring(m))) {  // whoever took his caps is looked down already
			return;
		}
		m.next = a_what;
		if (m.does == What::kScratch || m.does == What::kSulk || m.does >= What::kStare) {
			m.left = std::min(m.left, 0.0f);  // what he does for himself gives way
		}
		m.calm = std::max(m.calm, 12.0f);
		Step(m, actor);
	}

	float StaresFor(int a_place) { return Staring(g_mutants[a_place]) ? std::max(0.01f, g_mutants[a_place].left) : 0.0f; }

	bool Stares(int a_place, int a_chair, const RE::NiPoint3& a_face)
	{
		auto&      m = g_mutants[a_place];
		const auto actor = Engine::AsActor(m.who);
		if (!actor || a_chair < 1 || a_chair > 5 || m.waits || m.does != What::kNothing || m.next != What::kNothing || m.blends > 0.0f) {
			return false;
		}
		m.calm = std::max(m.calm, 15.0f);
		return Play(m, actor, static_cast<What>(static_cast<int>(What::kStare) + Which(actor, a_chair, a_face)));
	}

	void Update(float a_seconds)
	{
		for (auto& m : g_mutants) {
			const auto actor = Engine::AsActor(m.who);
			if (!actor || m.waits) {
				continue;
			}
			for (const auto f : { &Mutant::left, &Mutant::blends, &Mutant::calm }) {
				m.*f = std::max(0.0f, m.*f - a_seconds);
			}
			if (m.calm <= 0.0f) {
				m.calm = Between(35.0f, 75.0f);
				if (m.does == What::kNothing && m.next == What::kNothing) {
					m.next = What::kScratch;
				}
			}
			Step(m, actor);
		}
	}
}
