#include "Guests.h"
#include "Mutants.h"
#include "People.h"

#include "Engine.h"
#include "Forms.h"
#include "Places.h"
#include "Try.h"
#include "Session.h"
#include "poker/Game.h"

namespace Guests
{
	namespace
	{
		constexpr float         kNear = 5000.0f;  // about 70 m: they should get here before the player gets bored
		constexpr std::uint32_t kSettlers = 0x000337F3, kCompanion = 0x00023C01, kBeenCompanion = 0x000A1B85;  // WorkshopNPCFaction, CurrentCompanionFaction, HasBeenCompanionFaction
		constexpr std::uint32_t kPeople[]{ 0x00013746, 0x000EAFB6, 0x002261A4, 0x0001A009, 0x000DFB33, 0x000D8417 };                  // HumanRace, GhoulRace, SynthGen2RaceValentine, and SuperMutantRace (Strong), who can sit in a chair: kinds of body, see People::Sit

		constexpr std::uint32_t kMutant = 0x0001A009;  // SuperMutantRace
		constexpr std::uint32_t kRobots[]{ 0x000DFB33, 0x000D8417 };  // ProtectronRace, AssaultronRace, also of those built with Automatron
		constexpr float         kBehind = 45.0f;       // a robot stands so far behind the seat: just behind the chair, which is solid
		float                   g_standing{ 0.0f };    // how long one has waited at the table for the others to sit down
		std::array<RE::ObjectRefHandle, Poker::kSeats> g_robotAt{};  // by place: the robot that has been given it. One that only walks past a place isn't at the table (robots1)
		constexpr float         kAskAgain = 10.0f;
		std::array<float, Poker::kSeats + 1> g_without{};  // by slot: how long somebody who was called has stood still without a seat
		std::array<RE::NiPoint3, Poker::kSeats + 1> g_stood{};  // and where

		RE::NiPoint3 Standing(RE::TESObjectREFR* a_table, int a_place)
		{
			return Places::ToWorld(a_table->GetPosition(), a_table->data.angle.z, Places::FromSeat(a_place, 0.0f, Try::robotsSit ? 0.0f : -kBehind, 0.0f));
		}
		float                   g_look{ 0.0f };
		std::vector<RE::ObjectRefHandle> g_tried;  // SeatNext: who has been put on a chair since they were called
		RE::ObjectRefHandle     g_lastPut;
		float                   g_lastFor{ 0.0f };
		RE::ObjectRefHandle     g_big, g_bigTable;  // the super mutant in one of our chairs, until he is out of it again
		int                     g_bigPlace{ -1 };

		bool In(RE::Actor* a_actor, std::uint32_t a_faction)
		{
			const auto faction = RE::TESForm::GetFormByID<RE::TESFaction>(a_faction);
			return faction && a_actor->IsInFaction(faction);
		}

		bool Belongs(RE::Actor* a_actor) { return In(a_actor, kSettlers) || In(a_actor, kCompanion) || In(a_actor, kBeenCompanion); }

		// Why somebody can't play now, null: he can. For the log too: in Arli's game of 2026-12-26 Mama Murphy wasn't asked, and nothing said why
		const char* WhyNot(RE::Actor* a_actor)
		{
			if (!a_actor || a_actor->IsDeleted() || a_actor->IsDisabled() || a_actor->IsDead(true) || !a_actor->Get3D() || static_cast<int>(a_actor->lifeState) != 0) {
				return "not here, or not on his feet";
			}
			if (RE::PowerArmor::ActorInPowerArmor(*a_actor)) {
				return "in a power armor";  // nobody sits down in one
			}
			if (a_actor->IsInCombat()) {
				return "in a fight";
			}
			if (a_actor->GetCurrentScene()) {
				return "in a scene";
			}
			if (!a_actor->race || std::ranges::find(kPeople, a_actor->race->GetFormID()) == std::end(kPeople)) {
				return "no body for a chair";
			}
			if (Engine::Sitting(a_actor) >= RE::SIT_SLEEP_STATE::kWantToSleep) {
				return "asleep, or going to bed";
			}
			return Belongs(a_actor) ? nullptr : "a stranger";
		}

		std::string Named(RE::Actor* a_actor) { return std::format("{} ({:08X})", a_actor->GetDisplayFullName(), a_actor->GetFormID()); }

		// Whether those who were called get here (Lost). Until build 54 an evening's game was called off after 112 s though two of the three were still on their way (Arli, 2026-12-26)
		constexpr float kStuck = 25.0f, kNoNearer = 45.0f;  // seconds: standing still, asked again twice meanwhile; walking, but no nearer than he has been (the way round a house, over a bridge)
		constexpr float kThere = 200.0f, kNoSeat = 60.0f;   // at the table: a robot or a super mutant waits for his chair there, somebody else may find his seat taken
		struct Way
		{
			std::uint32_t who{ 0 };
			float         nearest{ 0.0f }, no_nearer{ 0.0f }, still{ 0.0f };
		};
		std::array<Way, Poker::kSeats + 1> g_way{};  // by slot
	}

	bool Travels(RE::Actor* a_actor)
	{
		return a_actor && In(a_actor, kCompanion);
	}

	// The game links whoever has a guard post or the artillery to it, so that he stays near it in a fight (WorkshopObjectScript, AssignedActorLinkKeyword)
	bool Guard(RE::Actor* a_actor)
	{
		return Try::guards && a_actor && std::ranges::any_of(std::array{ 0x001DE912u, 0x001DE911u }, [&](std::uint32_t a_id) {  // WorkshopLinkGuardPost, WorkshopLinkArtillery
			const auto link = RE::TESForm::GetFormByID<RE::BGSKeyword>(a_id);
			return link && a_actor->GetLinkedRef(link);
		});
	}

	std::vector<RE::Actor*> Free(RE::TESObjectREFR* a_table, int a_most)
	{
		std::vector<std::pair<float, RE::Actor*>> found;
		std::string                               others;  // who belongs here and can't, for the log
		const auto                                lists = RE::ProcessLists::GetSingleton();
		// with Try::fadeIn nobody has to walk over: the settlers of the table's own settlement may come from anywhere in it (the workshop they and the table belong to)
		const auto settlement = RE::TESForm::GetFormByID<RE::BGSKeyword>(0x00054BA6);  // WorkshopItemKeyword, the game's own
		const auto home = Try::fadeIn && settlement && a_table ? a_table->GetLinkedRef(settlement) : nullptr;
		if (a_table && lists) {
			for (const auto* handles : { &lists->highActorHandles, &lists->middleHighActorHandles }) {
				for (const auto& handle : *handles) {
					const auto actor = handle.get();
					if (!actor) {
						continue;  // these lists have empty places: asked for its settlement, an empty one crashed the game (Arli, 16:43)
					}
					const float far = actor->GetPosition().GetDistance(a_table->GetPosition());
					if ((far < kNear || (home && actor->GetLinkedRef(settlement) == home)) && actor.get() != RE::PlayerCharacter::GetSingleton()) {
						if (const auto why = WhyNot(actor.get()); !why) {
							found.emplace_back(far, actor.get());
						} else if (!actor->IsDead(true) && Belongs(actor.get())) {
							others += std::format("{}{}: {}", others.empty() ? "; not " : ", ", Named(actor.get()), why);
						}
					}
				}
				if (!home) {
					break;  // as before: those near enough to walk over
				}
			}
		}
		std::ranges::sort(found, {}, &std::pair<float, RE::Actor*>::first);
		const auto guards = std::ranges::stable_partition(found, [](const auto& f) { return !Guard(f.second); });  // whoever stands guard comes last, however near (Arli, 2026-12-21)
		std::size_t friends = 0;
		if (Try::companionsFirst) {  // before all others the companion who is with her, then those who have been and are here now, the nearest first (Arli, 2026-12-25)
			std::ranges::stable_partition(found, [](const auto& f) { return Travels(f.second) || In(f.second, kBeenCompanion); });
			std::ranges::stable_partition(found, [](const auto& f) { return Travels(f.second); });
			friends = std::ranges::count_if(found, [](const auto& f) { return Travels(f.second) || In(f.second, kBeenCompanion); });
		}
		std::vector<RE::Actor*> out;
		for (const auto& [far, actor] : found) {
			if (static_cast<int>(out.size()) < a_most) {
				out.push_back(actor);
			}
		}
		const auto now = std::format("people who could play: {}, asked {}{}{}{}", found.size(), out.size(), guards.empty() ? "" : std::format("; guards among them: {}, asked last", guards.size()),
			friends == 0 ? "" : std::format("; companions among them: {}, asked first: {}", friends, found.front().second->GetDisplayFullName()), others);
		if (static std::string last; last != now) {  // it is asked every few seconds while there are too few
			last = now;
			REX::INFO("{}", now);
		}
		return out;
	}

	void OffTheChair(RE::Actor* a_actor);

	void Call(RE::TESObjectREFR* a_table, const std::vector<RE::Actor*>& a_who)
	{
		g_tried.clear();
		g_lastPut = {};
		const auto quest = Forms::Find<RE::TESQuest>(Forms::kQuest);
		std::vector<RE::Actor*> news = a_who;
		for (std::uint32_t slot = 1; quest && slot <= Poker::kSeats; ++slot) {  // who was called before keeps his place, or is let go: from the table he is at, so before the new one is named (two3)
			if (const auto actor = Engine::InSlot(quest, slot); actor && std::erase(news, actor) == 0) {
				Engine::ClearSlot(quest, slot);
				OffTheChair(actor);
				Engine::EvaluatePackage(actor);
			}
		}
		Join(a_table, news);
	}

	void Join(RE::TESObjectREFR* a_table, const std::vector<RE::Actor*>& a_who)
	{
		const auto quest = Forms::Find<RE::TESQuest>(Forms::kQuest);
		std::vector<RE::Actor*> news = a_who;
		Engine::ForceRefTo(quest, 0, a_table);
		for (std::uint32_t slot = 1; quest && slot <= Poker::kSeats && !news.empty(); ++slot) {
			if (!Engine::InSlot(quest, slot)) {
				Engine::ForceRefTo(quest, slot, news.front());
				Engine::EvaluatePackage(news.front());
				news.erase(news.begin());
			}
		}
	}

	bool IsCalled(RE::Actor* a_actor)
	{
		const auto quest = Forms::Find<RE::TESQuest>(Forms::kQuest);
		for (std::uint32_t slot = 1; a_actor && quest && slot <= Poker::kSeats; ++slot) {
			if (Engine::InSlot(quest, slot) == a_actor) {
				return true;
			}
		}
		return false;
	}

	// Robots on chairs (Try.h): two animations of their own (tools\anim\moves.py). The game plays each once, so sitting begins again shortly before its end; its first and last picture are the same.
	constexpr float                     kSits = 8.0f, kRests = 16.0f, kMoreRests[2][2]{ { 11.0f, 20.0f }, { 12.0f, 19.0f } }, kTaps = 2.6f, kNods = 6.0f, kPushes = 4.2f, kOver = 1.6f;  // seconds; the game begins to let go a good second before the end (robotsit4), and nothing moves in that part
	std::array<int, Poker::kSeats>      g_waits{};                                 // which of the three ways of waiting (Try::rest)
	std::array<float, Poker::kSeats>    g_sitsFor{};                               // until then
	std::array<float, Poker::kSeats>    g_length{};  // of the one they are at
	float                               g_hips{ 0.0f };
	std::array<float, Poker::kSeats>    g_turned{};  // degrees, as last written into the log
	float                               g_tableTurn{ 0.0f };

	// What a robot is put together of (tools\\anim\\robots.py, HANGS): 0 or 8 for a Protectron's or an Assaultron's legs, 0 or 4 for such an upper body, and 1 for a right, 2 for a left arm that can lie on the table:
	// one of the same kind as the body, with a hand and not a gun or a saw. 3 and 15 are the robots as the game has them. Read from the joints: every part brings its own, and no two kinds the same
	// (the parts' models: a collar bone 6.0 back for a Protectron, 5.9 ahead for an Assaultron, 13.6 a Sentry Bot, 1.2 back a Robobrain; an upper arm of 18.6 or 20.6 to 20.9, a Sentry Bot's 24.2,
	// a Robobrain's 20.6 with the first piece twice as long; and all hands have a wrist "HandTurn", no weapon has)
	constexpr std::uint32_t kBuddy = 16;
	std::uint32_t BuiltAs(RE::Actor* a_robot)
	{
		const std::uint32_t legs = a_robot && a_robot->race && a_robot->race->GetFormID() == 0x000DFB33 ? 0u : 8u;
		const auto          root = a_robot ? a_robot->Get3D() : nullptr;
		if (!root || !Try::mixedRobots) {
			return legs ? 15u : 3u;
		}
		const auto along = [&](const char* a_bone) {
			const auto node = root->GetObjectByName(a_bone);
			return node ? node->local.translate.x : 0.0f;
		};
		const auto          close = [](float a, float b) { return std::abs(a - b) < 0.7f; };
		const float         collar = along("RClavicle");
		const std::uint32_t body = close(collar, 5.94f) ? 4u : 0u;
		if (!body && !close(collar, -6.05f)) {
			return legs;  // a body we have no pose for: both arms hang
		}
		std::uint32_t arms = 0, others = 0;
		for (const auto& [bit, first, second, wrist] : { std::tuple{ 1u, "RUpperArmTwist", "RForeArm1", "Pt_RHandTurn" }, std::tuple{ 2u, "LUpperArmTwist", "LForeArm1", "Pt_LHandTurn" } }) {
			const float a = along(first), b = along(second);
			if (a < 8.0f && close(a + b, body ? 20.75f : 18.6f) && root->GetObjectByName(wrist)) {
				arms |= bit;
			} else if (a < 8.0f && close(a + b, 20.75f) && root->GetObjectByName(wrist)) {
				others |= bit;  // an Assaultron's on a Protectron's body
			}
		}
		// Drinking Buddy: his barrel has the shoulders of a Protectron, but the arms, an Assaultron's, are mounted 36 from the collar bone instead of 19 (robots.py, BUDDY)
		if (const auto from = root->GetObjectByName("RClavicle"), to = root->GetObjectByName("RUpperArm"); !legs && !body && others == 3u && from && to &&
			(to->world.translate - from->world.translate).Length() > 28.0f * std::max(0.1f, from->world.scale)) {
			return kBuddy;
		}
		return legs | body | arms;
	}

	std::array<std::uint32_t, Poker::kSeats> g_built{};

	// Whoever speaks makes gestures with it: ActionTalking, for robots CreateABotTalkRoot (0019B2EF), and theirs are all for standing. They take the place of our way of sitting, so a robot got up with nearly
	// every line and was sat down again up to a second and a half later (robotvoice1, whole7; Arli, 2026-12-22: "sometimes when the robots speak, their characters stand up"). The game asks first whether the
	// body may be interrupted; while it sits here, it may not
	void OwnGestures(RE::Actor* a_actor, bool a_may)
	{
		if (a_actor && Try::robotsStay) {
			a_actor->SetGraphVariableBool("bDoNotInterrupt", !a_may);
		}
	}

	// A movement is blended in for half a second, and the game loses what is asked for meanwhile, though it says yes. Buddy's bet came 0.01 s after a new round of waiting and his claw stayed where it was
	// (strong4, 2026-12-22). Measured (soon1): lost up to 0.41 s after the last one, taken from 0.50 on. So what comes too soon waits here until StaySeated finds the time over
	enum class Does
	{
		kWaits,
		kTaps,
		kNods,
		kPushes
	};
	constexpr float                  kBlends = 0.55f;
	std::array<float, Poker::kSeats> g_blends{};  // seconds until the next one is taken
	std::array<Does, Poker::kSeats>  g_next{};

	bool Moves(int a_place, Does a_what)
	{
		const bool a_tap = a_what == Does::kTaps, a_nod = a_what == Does::kNods, a_push = a_what == Does::kPushes;
		if (a_what != Does::kWaits && g_blends[a_place] > 0.0f) {
			REX::INFO("place {}: movement {} waits {:.2f} s", a_place, static_cast<int>(a_what), g_blends[a_place]);
			g_next[a_place] = a_what;
			return true;
		}
		g_next[a_place] = Does::kWaits;
		g_blends[a_place] = kBlends;
		const auto actor = Engine::AsActor(g_robotAt[a_place]);
		const bool protectron = actor && actor->race && actor->race->GetFormID() == 0x000DFB33;
		OwnGestures(actor, false);
		const auto built = BuiltAs(actor);
		if (built != g_built[a_place]) {
			g_built[a_place] = built;
			REX::INFO("{} in place {} is built as {:X}", actor ? actor->GetDisplayFullName() : "nobody", a_place, built);
		}
		if (Try::rest && built != (protectron ? 3u : 15u)) {  // of mixed parts: one way of waiting, Drinking Buddy has three, and the same three movements
			auto& way = g_waits[a_place];
			way = built == kBuddy ? (way + 1) % 3 : 0;
			const bool waits = !(a_tap || a_nod || a_push);
			const bool ok = Engine::PlayIdle(actor, Forms::Find<RE::TESIdleForm>(Forms::kMixedRobot + built * 4 + (a_tap ? 1u : a_nod ? 2u : a_push ? 3u : way ? 3u + static_cast<std::uint32_t>(way) : 0u)));
			g_length[a_place] = waits && way ? kMoreRests[0][way - 1] : kRests;
			g_sitsFor[a_place] = !ok ? 0.5f : (a_tap ? kTaps : a_nod ? kNods : a_push ? kPushes : g_length[a_place]) - kOver;
			return ok;
		}
		auto&      waits = g_waits[a_place];
		if (Try::rest && !(a_tap || a_nod || a_push)) {  // another one than the last, or a robot turns the same way at the same second for ever
			static std::minstd_rand random{ std::random_device{}() };
			waits = (waits + std::uniform_int_distribution<int>(1, 2)(random)) % 3;
		}
		const bool more = Try::rest && !(a_tap || a_nod || a_push) && waits > 0;
		const auto form = a_push ? Forms::kRobotPush + (protectron ? 0u : 1u) : a_nod ? Forms::kRobotNod + (protectron ? 0u : 1u) : more ? Forms::kMoreRobotRest + (protectron ? 0 : 2) + static_cast<std::uint32_t>(waits - 1) : (Try::rest ? Forms::kFirstRobotRest : Forms::kFirstRobotPose) + (protectron ? 0 : 2) + (a_tap ? 1 : 0);
		const bool ok = Engine::PlayIdle(actor, Forms::Find<RE::TESIdleForm>(form));
		g_length[a_place] = more ? kMoreRests[protectron ? 0 : 1][waits - 1] : Try::rest ? kRests : kSits;
		if (Try::rest && !(a_tap || a_nod || a_push)) {
			REX::INFO("{} in place {} waits, way {} of 3{}", actor ? actor->GetDisplayFullName() : "nobody", a_place, waits + 1, ok ? "" : " REFUSED");
		}
		g_sitsFor[a_place] = !ok ? 0.5f : (a_tap ? kTaps : a_nod ? kNods : a_push ? kPushes : g_length[a_place]) - kOver;
		return ok;
	}

	constexpr float kUp = 58.0f;  // higher than this its hips are when it stands

	float HipsOf(RE::Actor* a_actor)
	{
		const auto root = a_actor ? a_actor->Get3D() : nullptr;
		const auto hips = root ? root->GetObjectByName("COM") : nullptr;
		return hips ? hips->world.translate.z - a_actor->GetPosition().z : 0.0f;  // 38 on the chair, 64 to 76 on its feet
	}

	bool SitDown(int a_place) { return Try::robotsSit && Moves(a_place, Does::kWaits); }

	float Over(RE::Actor* a_robot)
	{
		for (int i = 0; i < Poker::kSeats; ++i) {
			if (g_built[i] == kBuddy && a_robot && Engine::AsActor(g_robotAt[i]) == a_robot) {
				return 36.0f;
			}
		}
		return 0.0f;
	}

	RE::NiPoint3 Barrel(RE::Actor* a_buddy, float a_down)
	{
		const auto root = a_buddy ? a_buddy->Get3D() : nullptr;
		const auto hips = root ? root->GetObjectByName("COM") : nullptr;
		const auto chest = root ? root->GetObjectByName("Chest") : nullptr;
		if (!hips || !chest) {
			return a_buddy ? a_buddy->data.location + RE::NiPoint3(0.0f, 0.0f, 132.0f - a_down) : RE::NiPoint3();
		}
		const auto up = chest->world.translate - hips->world.translate;  // he leans as he bets, and the lid goes with him
		return chest->world.translate + up * ((64.0f - a_down) / std::max(1.0f, up.Length()));
	}

	bool BuddySits()
	{
		for (int i = 0; i < Poker::kSeats; ++i) {
			if (g_built[i] == kBuddy && Engine::AsActor(g_robotAt[i])) {
				return true;
			}
		}
		return false;
	}

	void RobotTaps(int a_place)
	{
		if (Try::robotsSit) {
			Moves(a_place, Does::kTaps);
		}
	}

	void RobotNods(int a_place)
	{
		if (Try::robotsSit) {
			Moves(a_place, Does::kNods);
		}
	}

	void RobotPushes(int a_place)
	{
		if (Try::robotsSit && Try::robotPush) {
			Moves(a_place, Does::kPushes);
		}
	}

	void StaySeated(float a_seconds)
	{
		if (!Try::robotsSit) {
			return;
		}
		g_hips += a_seconds;
		const bool look = g_hips > (Try::robotsStay ? 0.2f : 0.5f);
		for (int i = 0; i < Poker::kSeats; ++i) {
			const auto actor = Engine::AsActor(g_robotAt[i]);
			if (!actor) {
				continue;
			}
			g_sitsFor[i] -= a_seconds;
			g_blends[i] = std::max(0.0f, g_blends[i] - a_seconds);
			if (g_next[i] != Does::kWaits && g_blends[i] <= 0.0f) {
				Moves(i, g_next[i]);
			}
			const float high = look && g_sitsFor[i] < g_length[i] - kOver - (Try::robotsStay ? 0.4f : 1.5f) ? HipsOf(actor) : 0.0f;  // 0.4 s after an order that was taken they are at 53 at most
			if (look) {
				const float turned = std::remainder(actor->data.angle.z - g_tableTurn - Places::Of(i).heading, 6.2831853f) * 57.29578f;
				if (std::abs(turned - g_turned[i]) > 8.0f) {
					REX::INFO("{} in place {} looks {:.0f} degrees past the table (hips {:.0f} high)", actor->GetDisplayFullName(), i, turned, high);
					g_turned[i] = turned;
				}
			}
			if (g_sitsFor[i] <= 0.0f || high > kUp) {
				const float left = g_sitsFor[i];
				const bool  ok = Moves(i, Does::kWaits);
				if (high > kUp || !ok) {
					REX::INFO("{} in place {} {} (hips {:.0f} high, {:.1f} s before the time): sits down again: {}", actor->GetDisplayFullName(), i, ok ? "was on its feet" : "didn't take the order", high, left, ok);
				}
			}
		}
		if (look) {
			g_hips = 0.0f;
		}
	}

	// A walk he had begun, or was about to begin, goes on when he is put on a chair: he can't leave it and turns on the spot, up to his back to the table (turned, 2026-12-20).
	// At a chair his order is another, to stay where he is (WP_RobotStays in make_esp.py). Asked here, it holds at once and not when the game next looks
	// A body that still walks or turns doesn't take the order to sit, and the game says yes to it all the same: the first was lost nearly every time, and the next came 1.5 seconds later, when the picture was
	// back already: robots stood at the start of a game and then sat down (watched, 2026-12-22). A walk ends with this event; a turn can't be cut short (turnStop and SetHeading tried), it takes up to two
	// seconds. So StaySeated asks again soon, until he is down. It may be seen: the black is only for the way to the table (Arli, 2026-12-22)
	void Arrives(RE::Actor* a_actor)
	{
		Engine::EvaluatePackage(a_actor, true, true);
		if (Try::robotsStay) {
			Engine::Event(a_actor, "moveStop");
		}
	}

	// The step he was in still turns him for up to two seconds
	bool Moved(RE::Actor* a_actor, RE::TESObjectREFR* a_table, int a_place)
	{
		return Standing(a_table, a_place).GetDistance(a_actor->GetPosition()) > 4.0f || std::abs(std::remainder(a_actor->data.angle.z - a_table->data.angle.z - Places::Of(a_place).heading, 6.2831853f)) > 0.1f;
	}

	// The place behind whose chair a robot happens to stand, -1: none. They are 115 apart.
	int Near(RE::Actor* a_actor, RE::TESObjectREFR* a_table)
	{
		for (int i = 0; i < Poker::kSeats; ++i) {
			if (Standing(a_table, i).GetDistance(a_actor->GetPosition()) < 40.0f) {
				return i;
			}
		}
		return -1;
	}

	// The game doesn't know that a robot sits on a chair, and gave it to the next one who came: he pushed the robot off, and it was sent away (V-139, Arli, 2026-12-21, build 25).
	// So the chair is reserved for it, as the game itself does for whoever is on his way to one; and given back when it sits there no more
	void Reserves(RE::TESObjectREFR* a_table)
	{
		for (int i = 0; Try::robotsSit && a_table && i < Poker::kSeats; ++i) {
			const auto robot = Engine::AsActor(g_robotAt[i]);
			// Reserved was not enough: a settler asked to the empty chair of a cash game walked past it and sat down in V-139's (Arli, 2026-12-22). A robot that sits there has the chair as anybody has who sits
			if (const auto sits = Try::uses ? Engine::UsedBy(a_table, i) : nullptr; Try::uses && sits != robot && (!sits || Stands(sits))) {
				if (sits) {
					REX::INFO("the chair of place {} isn't {}'s any more: {}", i, sits->GetDisplayFullName(), Engine::Use(a_table, i, sits, false));
				}
				if (robot) {
					REX::INFO("the chair of place {} is {}'s: {}", i, robot->GetDisplayFullName(), Engine::Use(a_table, i, robot, true));
				}
			}
			const auto now = Engine::ReservedFor(a_table, i);
			if (now && now != robot && Stands(now)) {
				REX::INFO("the chair of place {} isn't kept for {} any more: {}", i, now->GetDisplayFullName(), Engine::Reserve(a_table, i, now, false));
			}
			if (robot && now != robot && (!now || Stands(now))) {
				REX::INFO("the chair of place {} is kept for {}: {}", i, robot->GetDisplayFullName(), Engine::Reserve(a_table, i, robot, true));
			}
		}
	}

	// a robot is put at a place: on its chair (Try::robotsSit) or behind it
	void PutRobot(RE::Actor* a_actor, RE::TESObjectREFR* a_table, int a_place)
	{
		for (auto& robot : g_robotAt) {
			if (Engine::AsActor(robot) == a_actor) {
				robot = {};
			}
		}
		g_robotAt[a_place] = Engine::HandleOf(a_actor);
		Reserves(a_table);
		if (Try::robotsSit) {
			Engine::Firm(a_actor, true);
		}
		Engine::PutAt(a_actor, Standing(a_table, a_place), a_table->data.angle.z + Places::Of(a_place).heading);
		if (Try::robotsSit) {
			Arrives(a_actor);
			REX::INFO("{} sits at place {} now: {}", a_actor->GetDisplayFullName(), a_place, SitDown(a_place));
		} else {
			REX::INFO("{} stands at the table now, behind the chair of place {}", a_actor->GetDisplayFullName(), a_place);
		}
	}

	// Robots come to the table by themselves (their order in make_esp.py). When the others sit, each gets a place that is left and stands behind its chair.
	void PlaceRobots(RE::TESQuest* a_quest, RE::TESObjectREFR* a_table)
	{
		g_tableTurn = a_table->data.angle.z;
		std::array<RE::Actor*, Poker::kSeats> at{};
		std::vector<RE::Actor*>               waits;
		bool                                  coming = false;
		const auto                            sits = [&](RE::Actor* a_actor) {
            if (const int m = a_actor && Engine::FurnitureOf(a_actor) == a_table ? Engine::MarkerOf(a_actor) : -1; m >= 0 && m < Poker::kSeats) {
                at[m] = a_actor;
                return true;
            }
            return false;
		};
		sits(RE::PlayerCharacter::GetSingleton());
		for (std::uint32_t slot = 1; slot <= Poker::kSeats; ++slot) {
			if (const auto actor = Engine::InSlot(a_quest, slot); actor && !Stands(actor)) {
				coming = !sits(actor) || coming;
			}
		}
		for (std::uint32_t slot = 1; slot <= Poker::kSeats; ++slot) {
			const auto actor = Engine::InSlot(a_quest, slot);
			if (!actor || !Stands(actor)) {
				continue;
			}
			const int place = Near(actor, a_table);
			const auto back = [&](int a_place) {
				if (Try::robotsSit) {
					Engine::Firm(actor, true);
				}
				Engine::PutAt(actor, Standing(a_table, a_place), a_table->data.angle.z + Places::Of(a_place).heading);
				if (Try::robotsSit) {
					Arrives(actor);
				}
				SitDown(a_place);
				REX::INFO("{} is put back {} place {}", actor->GetDisplayFullName(), Try::robotsSit ? "on the chair of" : "behind the chair of", a_place);
			};
			if (const int own = Session::PlaceOf(actor); own >= 0) {  // in a game he keeps his place and is put back if something has pushed or turned him
				at[own] = actor;
				if (place != own || (Try::robotsSit && Moved(actor, a_table, own))) {
					back(own);
				}
			} else if (place >= 0 && !at[place]) {
				at[place] = actor;
				if (Try::robotsSit && Engine::AsActor(g_robotAt[place]) == actor && Moved(actor, a_table, place)) {  // sits and waits for the others
					back(place);
				}
			} else if (actor->GetPosition().GetDistance(a_table->GetPosition()) < 190.0f && (!Try::robotsSit || actor->GetPosition().GetDistance(g_stood[slot]) < 2.0f)) {  // one that still walks would walk on off the chair
				waits.push_back(actor);
			}
		}
		for (int i = 0; i < Poker::kSeats; ++i) {
			if (const auto was = Engine::AsActor(g_robotAt[i]); was && std::ranges::find(at, was) == at.end()) {  // gone by itself
				OwnGestures(was, true);
			}
			g_robotAt[i] = at[i] && Stands(at[i]) ? Engine::HandleOf(at[i]) : RE::ObjectRefHandle{};
		}
		Reserves(a_table);
		g_standing = waits.empty() ? 0.0f : g_standing + 1.0f;
		if (waits.empty() || (coming && g_standing < 40.0f)) {
			return;
		}
		for (const auto actor : waits) {
			int best = -1;
			for (int i = 0; i < Poker::kSeats; ++i) {
				if (!at[i] && (best < 0 || Standing(a_table, i).GetDistance(actor->GetPosition()) < Standing(a_table, best).GetDistance(actor->GetPosition()))) {
					best = i;
				}
			}
			if (best < 0) {
				return;
			}
			at[best] = actor;
			PutRobot(actor, a_table, best);
		}
	}

	// The game's way into a chair at once (SnapInto) chooses the chair itself, always the first that is free: asked for three in the same moment it gave all three the same one (fade1, 16:34).
	// So one after the other, each when the one before is all the way down; and since build 26 into the chair chosen here, or the first one with a robot on it was the one it chose.
	bool SeatNext(RE::TESObjectREFR* a_table, float a_seconds)
	{
		const auto quest = Forms::Find<RE::TESQuest>(Forms::kQuest);
		if (!quest || !a_table) {
			return true;
		}
		if (const auto last = Engine::AsActor(g_lastPut); last && !AtTable(last, a_table) && (g_lastFor += a_seconds) < 1.0f) {
			return false;  // the one before is still on his way in
		}
		g_lastPut = {};
		g_lastFor = 0.0f;
		g_tableTurn = a_table->data.angle.z;
		std::array<bool, Poker::kSeats> taken{};
		if (const int m = Engine::FurnitureOf(RE::PlayerCharacter::GetSingleton()) == a_table ? Engine::MarkerOf(RE::PlayerCharacter::GetSingleton()) : -1; m >= 0 && m < Poker::kSeats) {
			taken[m] = true;
		}
		for (std::uint32_t slot = 1; slot <= Poker::kSeats; ++slot) {  // those who sit already, as from an evening game, keep their chairs
			if (const int m = PlaceOf(Engine::InSlot(quest, slot), a_table); m >= 0 && m < Poker::kSeats) {
				taken[m] = true;
			}
		}
		for (std::uint32_t slot = 1; slot <= Poker::kSeats; ++slot) {
			const auto actor = Engine::InSlot(quest, slot);
			if (!actor || AtTable(actor, a_table) || std::ranges::find(g_tried, Engine::HandleOf(actor)) != g_tried.end()) {
				continue;
			}
			g_tried.push_back(Engine::HandleOf(actor));
			const int  going = Engine::FurnitureOf(actor) == a_table ? Engine::MarkerOf(actor) : -1;  // the chair he was walking to (the first second of the walk is in the black already)
			const auto free = std::ranges::find(taken, false);
			const int  place = going >= 0 && going < Poker::kSeats && !taken[going] ? going : free != taken.end() ? static_cast<int>(free - taken.begin()) : -1;
			if (place < 0) {
				return true;
			}
			if (Stands(actor)) {
				PutRobot(actor, a_table, place);
			} else {  // a step behind the chair, then into it at once the way the game's own quests do it (as Strong, below)
				const auto behind = Places::FromSeat(place, 0.0f, -75.0f, 0.0f);
				Engine::PutAt(actor, Places::ToWorld(a_table->GetPosition(), a_table->data.angle.z, behind), a_table->data.angle.z + Places::Of(place).heading);
				REX::INFO("{} is put behind the chair of place {} and into the table: {}", actor->GetDisplayFullName(), place, Engine::SnapInto(actor, a_table, place));
				g_lastPut = Engine::HandleOf(actor);
			}
			return false;
		}
		return true;
	}

	// The only way a super mutant knows into a chair begins a step in front of it, and there the table is. When he stands at the table he is put into the nearest free chair the way the game's
	// own quests do it (Papyrus: SnapIntoInteraction).
	void Update(float a_seconds)
	{
		// His way out of a chair leads forwards too, onto the table: as soon as he is up he is put behind his chair.
		if (const auto big = Engine::AsActor(g_big); big && g_bigPlace >= 0 && !big->IsDead(true)) {
			const auto at = g_bigTable.get();
			if (!at) {
				g_bigPlace = -1;
			} else if (Engine::Sitting(big) == RE::SIT_SLEEP_STATE::kNormal && Engine::FurnitureOf(big) != at.get()) {
				const auto behind = Places::FromSeat(g_bigPlace, 0.0f, -75.0f, 0.0f);
				Engine::PutAt(big, Places::ToWorld(at->GetPosition(), at->data.angle.z, behind), at->data.angle.z + Places::Of(g_bigPlace).heading);
				REX::INFO("{} is up and is put behind his chair (place {})", big->GetDisplayFullName(), g_bigPlace);
				if (!People::Here(g_bigPlace)) {
					Mutants::Drop(g_bigPlace);
				}
				g_bigPlace = -1;
			}
		}
		StaySeated(a_seconds);
		g_look += a_seconds;
		if (g_look < 1.0f) {
			return;
		}
		g_look = 0.0f;
		const auto quest = Forms::Find<RE::TESQuest>(Forms::kQuest);
		const auto table = quest ? quest->GetAliasedRef(0).get() : nullptr;
		if (table) {
			PlaceRobots(quest, table.get());
		}
		// Somebody else was quicker to the seat he had chosen: the game lets him stand there for more than a minute before he looks for another (whole2),
		// and he may still think that seat is his, when Strong was put into it (robots3). He is asked again sooner.
		for (std::uint32_t slot = 1; slot <= Poker::kSeats; ++slot) {
			const auto  actor = table ? Engine::InSlot(quest, slot) : nullptr;
			const float moved = actor ? actor->GetPosition().GetDistance(g_stood[slot]) : 0.0f;  // since a second ago
			const bool waits = actor && !Stands(actor) && (!actor->race || actor->race->GetFormID() != kMutant) && Engine::HasOrder(actor, Forms::kSitPackage) &&
				Engine::Sitting(actor) == RE::SIT_SLEEP_STATE::kNormal && moved < 20.0f;  // still on his way: let him walk
			if (actor) {
				g_stood[slot] = actor->GetPosition();
			}
			g_without[slot] = waits ? g_without[slot] + 1.0f : 0.0f;
			if (g_without[slot] >= kAskAgain) {
				g_without[slot] = 0.0f;
				REX::INFO("{} ({:08X}) stands about and is asked again, {:.0f} away", actor->GetDisplayFullName(), actor->GetFormID(), actor->GetPosition().GetDistance(table->GetPosition()));
				Engine::EvaluatePackage(actor, true, true);
			}
			auto& way = g_way[slot];
			if (!actor || AtTable(actor, table.get())) {
				way = {};
				continue;
			}
			const float far = actor->GetPosition().GetDistance(table->GetPosition());
			if (way.who != actor->GetFormID()) {
				way = { actor->GetFormID(), far };
				continue;
			}
			way.still = moved < 20.0f ? way.still + 1.0f : 0.0f;
			way.no_nearer += 1.0f;
			if (far < way.nearest - 40.0f) {
				way.nearest = far;
				way.no_nearer = 0.0f;
			}
		}
		for (std::uint32_t slot = 1; table && slot <= Poker::kSeats; ++slot) {
			const auto actor = Engine::InSlot(quest, slot);
			if (actor && actor->race && actor->race->GetFormID() == kMutant && Engine::Sitting(actor) == RE::SIT_SLEEP_STATE::kNormal && actor->GetPosition().GetDistance(table->GetPosition()) < 190.0f) {
				if (!Engine::HasOrder(actor, Forms::kSitPackage)) {
					continue;  // still the order to walk here; when that changes while he sits he gets up again
				}
				REX::INFO("{} stands at the table and is put into a chair: {}", actor->GetDisplayFullName(), Engine::SnapInto(actor, table.get()));
			} else if (actor && actor->race && actor->race->GetFormID() == kMutant && AtTable(actor, table.get())) {
				g_big = Engine::HandleOf(actor);
				g_bigTable = Engine::HandleOf(table.get());
				g_bigPlace = Engine::MarkerOf(actor);
				if (Engine::Sitting(actor) == RE::SIT_SLEEP_STATE::kIsSitting && !People::Here(g_bigPlace) && Engine::HasOrder(actor, Forms::kSitPackage)) {  // until the first hand he would sit with his hands in the table
					Mutants::Waits(g_bigPlace, actor, 1.0f);
				}
			}
		}
	}

	// A robot's way of sitting has an end and has to be begun again; during a conversation nothing did, and K-L-E-0 got up (talk2, 2026-12-21)
	void Wait(float a_seconds)
	{
		StaySeated(a_seconds);
	}

	// Nothing did this before: a save from before a game, loaded during it, got a robot pulled back onto the chair by himself, and there he stayed (hush2, 2026-12-21)
	void Forget()
	{
		g_robotAt = {};
		g_standing = 0.0f;
		g_without = {};
		g_stood = {};
		g_way = {};
		g_tried.clear();
		g_lastPut = {};
		g_lastFor = 0.0f;
		g_big = g_bigTable = {};
		g_bigPlace = -1;
		g_sitsFor = {};
		g_blends = {};
		g_next = {};
		g_turned = {};
	}

	// a robot that sat: behind its chair, and a body like any other again
	void OffTheChair(RE::Actor* a_actor)
	{
		const auto quest = Forms::Find<RE::TESQuest>(Forms::kQuest);
		const auto table = quest ? quest->GetAliasedRef(0).get() : nullptr;
		if (!Try::robotsSit || !Stands(a_actor) || !table) {
			return;
		}
		for (auto& robot : g_robotAt) {
			if (Engine::AsActor(robot) == a_actor) {
				robot = {};
			}
		}
		Reserves(table.get());
		OwnGestures(a_actor, true);
		Engine::Event(a_actor, "idleStop");
		if (const int place = Near(a_actor, table.get()); place >= 0) {
			Engine::PutAt(a_actor, Places::ToWorld(table->GetPosition(), table->data.angle.z, Places::FromSeat(place, 0.0f, -kBehind, 0.0f)), a_actor->data.angle.z);
		}
		Engine::Firm(a_actor, false);
	}

	void LetGo(RE::Actor* a_actor)
	{
		const auto quest = Forms::Find<RE::TESQuest>(Forms::kQuest);
		for (std::uint32_t slot = 1; a_actor && quest && slot <= Poker::kSeats; ++slot) {
			if (Engine::InSlot(quest, slot) == a_actor) {
				Engine::ClearSlot(quest, slot);
				OffTheChair(a_actor);
				Engine::EvaluatePackage(a_actor);
			}
		}
	}

	void SendAway()
	{
		const auto quest = Forms::Find<RE::TESQuest>(Forms::kQuest);
		for (std::uint32_t slot = 1; quest && slot <= Poker::kSeats; ++slot) {
			if (const auto actor = Engine::InSlot(quest, slot)) {
				Engine::ClearSlot(quest, slot);
				OffTheChair(actor);
				Engine::EvaluatePackage(actor);
			}
		}
	}

	void TravellersGo()
	{
		const auto quest = Forms::Find<RE::TESQuest>(Forms::kQuest);
		for (std::uint32_t slot = 1; quest && slot <= Poker::kSeats; ++slot) {
			if (const auto actor = Engine::InSlot(quest, slot); Travels(actor)) {
				REX::INFO("{} goes with the player and is let go", actor->GetDisplayFullName());
				LetGo(actor);
			}
		}
	}

	bool Fight()
	{
		const auto quest = Forms::Find<RE::TESQuest>(Forms::kQuest);
		for (std::uint32_t slot = 1; quest && slot <= Poker::kSeats; ++slot) {
			if (const auto actor = Engine::InSlot(quest, slot); actor && actor->IsInCombat() && !actor->IsDead(true)) {
				REX::INFO("{} has to fight", actor->GetDisplayFullName());
				return true;
			}
		}
		return false;
	}

	bool FightNear(RE::TESObjectREFR* a_table)
	{
		const auto lists = RE::ProcessLists::GetSingleton();
		if (!lists || !a_table) {
			return false;
		}
		return std::ranges::any_of(lists->highActorHandles, [&](const auto& a_handle) {
			const auto actor = a_handle.get();
			return actor && actor->Get3D() && actor->IsInCombat() && !actor->IsDead(true) && actor->GetPosition().GetDistance(a_table->GetPosition()) < kNear;
		});
	}

	std::vector<RE::Actor*> Lost(RE::TESObjectREFR* a_table)
	{
		const auto              quest = Forms::Find<RE::TESQuest>(Forms::kQuest);
		std::vector<RE::Actor*> out;
		for (std::uint32_t slot = 1; a_table && quest && slot <= Poker::kSeats; ++slot) {
			const auto  actor = Engine::InSlot(quest, slot);
			const auto& way = g_way[slot];
			if (!actor || way.who != actor->GetFormID() || AtTable(actor, a_table)) {
				continue;
			}
			const float far = actor->GetPosition().GetDistance(a_table->GetPosition());
			const bool  there = far < kThere;
			if (there ? !Stands(actor) && actor->race && actor->race->GetFormID() != kMutant && way.no_nearer >= kNoSeat : way.still >= kStuck || way.no_nearer >= kNoNearer) {
				REX::INFO("{} doesn't get to the table: {:.0f} away, stands still for {:.0f} s, no nearer for {:.0f} s", Named(actor), far, way.still, way.no_nearer);
				out.push_back(actor);
			}
		}
		return out;
	}

	int Called()
	{
		const auto quest = Forms::Find<RE::TESQuest>(Forms::kQuest);
		int        n = 0;
		for (std::uint32_t slot = 1; quest && slot <= Poker::kSeats; ++slot) {
			n += Engine::InSlot(quest, slot) ? 1 : 0;
		}
		return n;
	}

	bool AtTable(RE::Actor* a_actor, RE::TESObjectREFR* a_table)
	{
		return PlaceOf(a_actor, a_table) >= 0;
	}

	bool Stands(RE::Actor* a_actor)
	{
		return a_actor && a_actor->race && std::ranges::find(kRobots, a_actor->race->GetFormID()) != std::end(kRobots);
	}

	int PlaceOf(RE::Actor* a_actor, RE::TESObjectREFR* a_table)
	{
		if (!a_actor || !a_table) {
			return -1;
		}
		if (Stands(a_actor)) {
			const int place = Near(a_actor, a_table);
			return place >= 0 && Engine::AsActor(g_robotAt[place]) == a_actor ? place : -1;
		}
		return Engine::FurnitureOf(a_actor) == a_table && Engine::Sitting(a_actor) == RE::SIT_SLEEP_STATE::kIsSitting ? Engine::MarkerOf(a_actor) : -1;
	}

	int Seated(RE::TESObjectREFR* a_table)
	{
		const auto quest = Forms::Find<RE::TESQuest>(Forms::kQuest);
		int        n = 0;
		for (std::uint32_t slot = 1; quest && slot <= Poker::kSeats; ++slot) {
			const auto actor = Engine::InSlot(quest, slot);
			n += AtTable(actor, a_table) ? 1 : 0;
		}
		return n;
	}
}
