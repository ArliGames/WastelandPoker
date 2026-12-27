#include "Evenings.h"

#include "Engine.h"
#include "Forms.h"
#include "Guests.h"
#include "Play.h"
#include "Session.h"
#include "Settings.h"
#include "Try.h"

namespace Evenings
{
	namespace
	{
		constexpr float kFrom = 20.0f, kUntil = 24.0f;
		constexpr float kNear = 4000.0f, kGone = 5500.0f;  // the player's distance from the table: where it begins, where it ends
		constexpr float kPatience = 75.0f;                 // how long people may take to come
		constexpr float kRest = 25.0f;                     // between two games
		constexpr float kLongest = 300.0f;                 // nobody sits there longer than this waiting for a second one
		constexpr float kNotAgain = 2.0f / 24.0f;          // days: whoever couldn't get here isn't asked again for two hours of the game's time

		struct State
		{
			bool                on{ false };
			RE::ObjectRefHandle table;
			RE::NiPoint3        at;               // where it stood when they were called
			float               turn{ 0.0f };
			float               look{ 5.0f };     // until the next look round
			float               waited{ 0.0f };
			bool                playing{ false };  // a game has begun
		};
		struct Lost
		{
			std::uint32_t who{ 0 };
			float         when{ 0.0f };  // days since the game began
		};
		std::vector<Lost> g_lost;  // who couldn't get to the table
		State        g;
		std::mt19937 g_random{ std::random_device{}() };

		float Hour()
		{
			const auto calendar = RE::Calendar::GetSingleton();
			return calendar && calendar->gameHour ? calendar->gameHour->value : 0.0f;
		}

		float Today()
		{
			const auto calendar = RE::Calendar::GetSingleton();
			return calendar && calendar->gameDaysPassed ? calendar->gameDaysPassed->value : 0.0f;
		}

		std::string Names(const std::vector<RE::Actor*>& a_who)
		{
			std::string all;
			for (const auto actor : a_who) {
				all += std::format("{}{}", all.empty() ? "" : ", ", actor->GetDisplayFullName());
			}
			return all;
		}

		// who can be asked, in any order: not always the same ones
		std::vector<RE::Actor*> Asks(RE::TESObjectREFR* a_table)
		{
			const float now = Today();
			std::erase_if(g_lost, [&](const Lost& l) { return now - l.when > kNotAgain || now < l.when; });
			auto who = Guests::Free(a_table, 64);
			std::erase_if(who, [](RE::Actor* a) {  // a companion stays with the player: our order is stronger than the one to follow (make_esp.py, 95)
				return Guests::Travels(a) || Guests::IsCalled(a) || std::ranges::find(g_lost, a->GetFormID(), &Lost::who) != g_lost.end();
			});
			std::ranges::shuffle(who, g_random);
			std::ranges::stable_partition(who, [](RE::Actor* a) { return !Guests::Guard(a); });  // guards only when there are too few others
			return who;
		}

		RE::TESObjectREFR* Nearest()
		{
			const auto world = RE::TES::GetSingleton();
			const auto me = RE::PlayerCharacter::GetSingleton();
			const auto kinds = Forms::Tables();
			RE::TESObjectREFR* best = nullptr;
			float              far = kNear;
			if (world && me) {
				world->ForEachReferenceInRange(me, kNear, [&](RE::TESObjectREFR* a_ref) {
					if (a_ref && Forms::IsTable(a_ref->GetObjectReference(), kinds) && !a_ref->IsDeleted() && !a_ref->IsDisabled() && a_ref->Get3D()) {
						if (const float d = a_ref->GetPosition().GetDistance(me->GetPosition()); d < far) {
							far = d;
							best = a_ref;
						}
					}
					return RE::BSContainer::ForEachResult::kContinue;
				});
			}
			return best;
		}

		// Somebody has rung the settlement's bell, or its siren goes: the game calls everybody there to it for half an hour of its time. Our order is the stronger one, so four of five played on
		// (bell1, 2026-12-21, 06:52). Both quests have their workshop in alias 3 as long as they run.
		bool Bell(RE::TESObjectREFR* a_table)
		{
			const auto settlement = RE::TESForm::GetFormByID<RE::BGSKeyword>(0x00054BA6);  // WorkshopItemKeyword
			const auto home = settlement ? a_table->GetLinkedRef(settlement) : nullptr;
			for (const auto id : { 0x000C4435u, 0x000C4436u }) {  // WorkshopSummonedByBell, WorkshopSummonedByAlarm
				const auto quest = RE::TESForm::GetFormByID<RE::TESQuest>(id);
				const auto rung = quest ? quest->GetAliasedRef(3).get() : nullptr;
				if (rung && (!home || home == rung.get())) {
					return true;
				}
			}
			return false;
		}

		void End(const char* a_why)
		{
			REX::INFO("the evening's game is over: {}", a_why);
			if (Session::On() && Session::PlayerPlace() < 0) {
				Session::Stop(a_why);
			}
			Guests::SendAway();
			g = {};
			g.look = 30.0f;
		}
	}

	bool On() { return g.on; }

	void Forget()
	{
		g = {};
		g_lost.clear();
	}

	void Over()
	{
		if (g.on) {
			REX::INFO("the player joins the evening's table");
			g = {};
			g.look = 30.0f;
		}
	}

	void Update(float a_seconds)
	{
		const auto me = RE::PlayerCharacter::GetSingleton();
		if (Play::Now() != Play::Phase::kAway || !me || !me->Get3D()) {
			return;
		}
		if (!g.on) {
			g.look -= a_seconds;
			if (g.look > 0.0f) {
				return;
			}
			g.look = 10.0f;
			const float hour = Hour();
			if (!Settings::Evenings() || hour < kFrom || hour >= kUntil - 0.5f || Session::On() || me->IsInCombat() || Guests::Called() > 0) {
				return;
			}
			const auto table = Nearest();
			if (!table || Guests::FightNear(table) || Bell(table)) {
				return;
			}
			auto who = Asks(table);
			if (const std::size_t most = std::uniform_int_distribution<std::size_t>(3, 5)(g_random); who.size() > most) {
				who.resize(most);
			}
			if (who.size() < 2) {
				return;
			}
			Guests::Call(table, who);
			g = {};
			g.on = true;
			g.table = Engine::HandleOf(table);
			g.at = table->GetPosition();
			g.turn = table->data.angle.z;
			REX::INFO("the evening's game: {} people called to the table, hour {:.1f}: {}", who.size(), hour, Names(who));
			return;
		}
		const auto table = g.table.get();
		if (!table || table->IsDeleted() || table->IsDisabled()) {
			End("the table is gone");
			return;
		}
		if ((table->GetPosition() - g.at).Length() > 2.0f || std::abs(table->data.angle.z - g.turn) > 0.02f) {
			End("the table was moved");  // in the workshop: they are called to where it stands now, after a while
			return;
		}
		const float hour = Hour();
		if (hour < kFrom) {
			End("it is late");
			return;
		}
		if (!Settings::Evenings()) {
			End("switched off");
			return;
		}
		if (me->IsInCombat() || Guests::Fight()) {  // one of them too: they stayed called, and those still in their chairs were dealt new cards after kRest, in the middle of an attack (seen in the source, 2026-12-21)
			End("a fight");
			return;
		}
		if (Bell(table.get())) {
			End("the settlement's bell");
			return;
		}
		if (table->GetPosition().GetDistance(me->GetPosition()) > kGone) {
			End("nobody is there to see it");
			return;
		}
		Guests::TravellersGo();
		if (Session::On()) {
			g.playing = true;
			g.waited = 0.0f;
			return;
		}
		g.waited += a_seconds;
		if (!g.playing) {  // whoever can't get here goes back to his own life, and somebody else is asked in his place
			if (const auto lost = Guests::Lost(table.get()); !lost.empty()) {
				for (const auto actor : lost) {
					g_lost.push_back({ actor->GetFormID(), Today() });
					Guests::LetGo(actor);
				}
				auto who = Asks(table.get());
				if (who.size() > lost.size()) {
					who.resize(lost.size());
				}
				if (!who.empty()) {
					REX::INFO("asked in their place: {}", Names(who));
					Guests::Join(table.get(), who);
				}
			}
		}
		const int called = Guests::Called(), seated = Guests::Seated(table.get());
		if (called < 2) {
			End("not enough people");
			return;
		}
		if (g.playing ? g.waited > kRest && seated >= 2 : (seated == called && g.waited > 3.0f) || (g.waited > kPatience && seated >= 2)) {
			Session::Setup setup;
			setup.backs = Try::buyBack ? 1 : 0;
			setup.handsPerLevel = Settings::HandsPerLevel() > 0 ? Settings::HandsPerLevel() : 6;  // with blinds that stay a game among themselves could go on all night with two of them left (117 hands in the middle)
			Session::Start(table.get(), setup);
			return;
		}
		if (g.waited > kLongest) {  // as long as somebody still comes nearer they are waited for (Lost); until build 54 it was over after 112 s
			End("they didn't come");
		}
	}
}
