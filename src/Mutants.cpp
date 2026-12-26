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
		// seconds, as in tools\anim\strong.py. One plays once (dyn_Activation), the way of sitting for ever (dyn_ActivationLoop): two slots, and a slot takes something new only when its last one has faded out, as with people (People.cpp)
		struct Movement
		{
			const char* name;
			float       seconds;
		};
		constexpr Movement kMovements[]{ { "Tap", 2.6f }, { "Push", 4.2f }, { "Win", 6.0f }, { "Sulk", 5.2f }, { "Scratch", 6.0f } };
		constexpr float    kFades = 0.6f, kBlend = 0.5f;
		constexpr float    kStill[]{ 1.4f, 1.5f, 1.5f, 0.6f, 0.4f };  // how long nothing moves at the end: there the way of sitting may come back in

		struct Mutant
		{
			RE::ObjectRefHandle who;
			bool                sits{ false };     // in our way of sitting, or on the way back into it
			What                does{ What::kNothing }, next{ What::kNothing };
			float               left{ 0.0f };      // seconds until what he does is over
			float               sitting{ 0.0f }, doing{ 0.0f };  // seconds until that slot takes something new
			float               calm{ 0.0f };      // seconds until he moves of his own accord
		};
		std::array<Mutant, Poker::kSeats> g_mutants;
		std::mt19937                      g_random{ std::random_device{}() };

		float Between(float a_low, float a_high) { return std::uniform_real_distribution<float>(a_low, a_high)(g_random); }

		bool Play(RE::Actor* a_actor, int a_which)  // -1: the way of sitting
		{
			const auto idle = Forms::Find<RE::TESIdleForm>(Forms::kMutant + static_cast<std::uint32_t>(a_which + 1));
			const bool ok = Engine::PlayIdle(a_actor, idle);
			REX::INFO("{}: {}{}", a_actor->GetDisplayFullName(), a_which < 0 ? "sits" : kMovements[a_which].name, ok ? "" : " REFUSED");
			return ok;
		}

		void Step(Mutant& m, RE::Actor* a_actor)
		{
			if (m.does != What::kNothing) {
				if (m.left > 0.0f) {
					return;
				}
				m.sits = Play(a_actor, -1);
				if (m.sits) {
					m.does = What::kNothing;
					m.doing = kFades;
				} else {
					m.left = 0.5f;
				}
			} else if (!m.sits) {
				if (m.sitting <= 0.0f && !(m.sits = Play(a_actor, -1))) {
					m.sitting = 0.5f;
				}
			} else if (m.next != What::kNothing && m.doing <= 0.0f) {
				const int i = static_cast<int>(m.next);
				if (Play(a_actor, i)) {
					m.does = std::exchange(m.next, What::kNothing);
					m.left = std::max(kFades, kMovements[i].seconds - std::max(kBlend, kStill[i]));
					m.sits = false;
				} else {
					m.doing = 0.5f;
				}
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

	void Leave(int a_place)
	{
		if (const auto actor = Engine::AsActor(g_mutants[a_place].who)) {
			Engine::Event(actor, "idleStop");
		}
		g_mutants[a_place] = {};
	}

	void Forget() { g_mutants = {}; }

	void Drop(int a_place) { g_mutants[a_place] = {}; }

	void Do(int a_place, What a_what)
	{
		auto&      m = g_mutants[a_place];
		const auto actor = Engine::AsActor(m.who);
		if (!actor || a_what == What::kNothing || a_what == m.does) {
			return;
		}
		m.next = a_what;
		if (m.does == What::kScratch || m.does == What::kSulk) {
			m.left = std::min(m.left, 0.0f);  // what he does for himself gives way
		}
		m.calm = std::max(m.calm, 12.0f);
		Step(m, actor);
	}

	void Update(float a_seconds)
	{
		for (auto& m : g_mutants) {
			const auto actor = Engine::AsActor(m.who);
			if (!actor) {
				continue;
			}
			for (const auto f : { &Mutant::left, &Mutant::sitting, &Mutant::doing, &Mutant::calm }) {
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
