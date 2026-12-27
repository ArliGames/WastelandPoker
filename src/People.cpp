#include "HandTrace.h"
#include "People.h"

#include "Engine.h"
#include "Forms.h"
#include "Guests.h"
#include "Mutants.h"
#include "Try.h"
#include "poker/Player.h"

#include <array>
#include <cmath>
#include <numbers>
#include <random>
#include <span>
#include <utility>

namespace People
{
	namespace
	{
		struct Info
		{
			const char* name;
			bool        loop;
			float       seconds[2];
		};
		constexpr Info kInfo[]{
#define POSE(a_name, a_loop, a_man, a_woman) { #a_name, a_loop, { a_man, a_woman } },
#include "Poses.inc"
#undef POSE
		};

		// Our own ways of sitting (Try::rest). Each has its own gestures, which begin and end in it, and its own way to every other one.
		constexpr int kFirstOwn = static_cast<int>(Pose::kOwn) + 1;
		constexpr const char* kRestNames[]{
#define REST(a_name) #a_name,
#define DOES(a_rest, a_name, a_seconds)
#define GOES(a_from, a_to, a_seconds)
#include "Rests.inc"
#undef REST
#undef DOES
#undef GOES
		};
		constexpr int  kRests = static_cast<int>(std::size(kRestNames));
		constexpr float kRestSeconds = 20.0f;
		struct Movement { Pose rest; std::string_view name; float seconds; };
		constexpr Movement kMovements[]{
#define REST(a_name)
#define DOES(a_rest, a_name, a_seconds) { Pose::k##a_rest, #a_name, a_seconds },
#define GOES(a_from, a_to, a_seconds)
#include "Rests.inc"
#undef REST
#undef DOES
#undef GOES
		};
		struct Way { Pose from, to; float seconds; };
		constexpr Way kWays[]{
#define REST(a_name)
#define DOES(a_rest, a_name, a_seconds)
#define GOES(a_from, a_to, a_seconds) { Pose::k##a_from, Pose::k##a_to, a_seconds },
#include "Rests.inc"
#undef REST
#undef DOES
#undef GOES
		};

		// when in the loop of a way of sitting the head is where every movement out of it begins
		struct Home
		{
			Pose  rest;
			float from, to;
		};
		constexpr Home kHomes[]{
#define HOME(way, from, to) { Pose::k##way, from, to },
#include "RestHomes.inc"
#undef HOME
		};

		constexpr bool IsOwn(Pose a_pose) { return static_cast<int>(a_pose) >= kFirstOwn && static_cast<int>(a_pose) < kFirstOwn + kRests; }

		// The game has two slots for animations played by name: one for gestures (played once) and one for ways of sitting (endless). From one slot to the other it blends as it should.
		// But a slot takes a new animation only when its last one has quite faded out; asked earlier the game says yes and shows the old one again (tap5, tap6, ways1, 2026-12-20).
		// So: gesture - way of sitting - gesture, and from one way of sitting to another by way of the gestures' slot, which shows the new one first.
		constexpr float kFades = 0.6f;
		constexpr float kBlend = 0.5f;  // the game takes about this long from one animation to the next
		// What a key asks of the player's own body exists for both slots (tools\esp\poses.py, BOTH: the same order), and the free one takes it at once, out of whatever the hand is at (Try::slots).
		// Before, a small movement had to go back to the way of sitting first and a change of sitting to its end: up to 1.9 s from the button to the hand (the checking session, 2026-12-21)
		constexpr std::string_view kBoth[]{ "Tap", "Knock", "Push", "Fold", "Look", "Lower" };
		constexpr float kHolds = 0.6f;  // tools\anim\rest.py, HOLDS: Lay and the ways back stand still so long at their end, while the next comes in

		struct Person
		{
			RE::ObjectRefHandle who;
			bool            woman{ false };
			bool            poses{ true };          // the poses are made for people's skeletons
			bool            me{ false };            // the player, seen from outside
			bool            robot{ false };         // on a chair, with two animations of its own: Guests
			bool            mutant{ false };        // on a chair as people are, with movements of his own: Mutants
			int             manner{ 0 };
			Pose            sits{ Pose::kNone };    // the way of sitting they are in or go back to
			Pose            playing{ Pose::kNone };  // what is seen
			bool            gesture{ false };       // it plays in the gestures' slot
			bool            other{ false };         // a movement in the slot that isn't its own (kBoth)
			Pose            from{ Pose::kNone };     // while they change from one of our ways of sitting to another: the one it began in
			Pose            once{ Pose::kNone };     // a gesture they are to make as soon as they can
			float           left{ 0.0f };           // seconds until what plays in the gestures' slot is over
			float           takes{ 0.0f };          // how long the last gesture is
			float           gestureFades{ 0.0f }, sittingFades{ 0.0f };  // seconds until that slot takes something new
			float           calm{ 0.0f };           // seconds until they move of their own accord
			float           phase{ 0.0f };          // how long the loop they sit in has been going
			float           played{ 0.0f };         // how long what is seen has been going
			Pose            in{ Pose::kNone };      // of our own ways of sitting: the one the body is in now
			RE::ObjectRefHandle at;                 // whom they look at, or are about to
			How             how{ How::kTurn };
			float           lookAfter{ -1.0f }, headAfter{ -1.0f }, lookFor{ -1.0f };  // seconds until the eyes do, until the head follows, until both stop
			float           alone{ -1.0f };         // seconds until they look up by themselves
			float           enough{ 0.0f };         // Strong: seconds until he looks at somebody again
			float           stares{ 20.0f };        // and until he may look somebody down
		};
		std::array<Person, 6> g_people;
		RE::ObjectRefHandle   g_watched;         // who was looked at last because of the game
		float                 g_still{ 0.0f };  // the same for small movements
		float                 g_quiet{ 0.0f };  // seconds in which nobody looks up of their own accord: two heads that go up together look like a machine
		std::mt19937          g_random{ 20261219 };

		float Between(float a_low, float a_high) { return std::uniform_real_distribution<float>(a_low, a_high)(g_random); }

		const Info& Of(Pose a_pose)
		{
			static constexpr Info own{ "own", true, { kRestSeconds, kRestSeconds } }, small{ "small", false, { 3.0f, 3.0f } };
			return IsOwn(a_pose) ? own : a_pose > Pose::kCount ? small : kInfo[static_cast<int>(a_pose)];
		}

		// the form to play for a pose, and how long it is
		struct Clip
		{
			std::uint32_t form;
			float         seconds;
			std::string   name;
		};

		std::string_view NameOf(Pose a_pose)
		{
			switch (a_pose) {
			case Pose::kTapCards: return "Tap";
			case Pose::kKnock: return "Knock";
			case Pose::kPush: case Pose::kHandsOnTable: return "Push";
			case Pose::kPeek: return "Peek";
			case Pose::kFold: return "Fold";
			case Pose::kShow: return "Show";
			case Pose::kTalk: case Pose::kTalkA: case Pose::kTalkB: case Pose::kTalkC: case Pose::kTalkD: return "Talk";
			case Pose::kPalm: case Pose::kFacePalm: case Pose::kBoo: return "Palm";
			case Pose::kGlad: case Pose::kClap: return "Glad";
			case Pose::kCheer: return "Win";
			case Pose::kNod: return "Nod";  // our own, calm (Arli, 2026-12-20); robots and bodies without it keep the game's cheer
			case Pose::kAround: return "Around";
			case Pose::kAside: return "Aside";
			case Pose::kLay: return "Lay";
			case Pose::kBring: return "Bring";
			case Pose::kLook: return "Look";
			case Pose::kLower: return "Lower";
			case Pose::kTurn0: return "Turn0";
			case static_cast<Pose>(static_cast<int>(Pose::kTurn0) + 1): return "Turn1";
			case static_cast<Pose>(static_cast<int>(Pose::kTurn0) + 2): return "Turn2";
			case static_cast<Pose>(static_cast<int>(Pose::kTurn0) + 3): return "Turn3";
			case static_cast<Pose>(static_cast<int>(Pose::kTurn0) + 4): return "Turn4";
			case static_cast<Pose>(static_cast<int>(Pose::kTurn0) + 5): return "Turn5";
			case static_cast<Pose>(static_cast<int>(Pose::kTurn0) + 6): return "Turn6";
			case static_cast<Pose>(static_cast<int>(Pose::kTurn0) + 7): return "Turn7";
			case static_cast<Pose>(static_cast<int>(Pose::kTurn0) + 8): return "Turn8";
			case Pose::kTurn9: return "Turn9";
			case Pose::kDrum: return "Drum";
			case Pose::kShift: case Pose::kSpread: case Pose::kShiftA: return "Shift";
			case Pose::kNeck: case Pose::kLeanIn: return "Neck";
			case Pose::kJaw: case Pose::kRubFace: return "Jaw";
			default: return {};
			}
		}

		// our own animations come in two sizes, made to the table's height: 1.00 (men) and 0.98 (women of the human race). A ghoul woman is as tall as a man: in the woman's her hands would hang 1.2 over the wood
		bool Small(const Person& a_person)
		{
			const auto actor = Engine::AsActor(a_person.who);
			const auto root = actor ? actor->Get3D() : nullptr;
			return root ? root->world.scale < 0.99f : a_person.woman;
		}

		bool Ends(Pose a_pose) { return a_pose == Pose::kLay || a_pose == Pose::kLower || (a_pose >= Pose::kTurn0 && a_pose <= Pose::kTurn9); }  // gestures that end by themselves before anything else is done; their own slot is the one of the ways of sitting

		Clip ClipOf(const Person& a_person, Pose a_pose, bool a_gesture)
		{
			const int  w = a_person.woman ? 1 : 0;
			const auto small = Small(a_person) ? 1u : 0u;
			if (IsOwn(a_pose)) {
				const int i = static_cast<int>(a_pose) - kFirstOwn;
				return { (a_gesture ? Forms::kFirstRestPassing : Forms::kFirstRest) + 2u * i + small, kRestSeconds, kRestNames[i] };
			}
			if (const auto name = NameOf(a_pose); IsOwn(a_person.in) && !name.empty()) {  // out of the way they sit in; if it has no such movement, another small one
				int found = -1;
				for (int i = 0; i < static_cast<int>(std::size(kMovements)); ++i) {
					if (kMovements[i].rest == a_person.in && (kMovements[i].name == name || (found < 0 && kMovements[i].name == "Shift"))) {
						found = i;
					}
				}
				if (const auto both = std::ranges::find(kBoth, name); found >= 0 && kMovements[found].name == name && a_gesture == Ends(a_pose) && both != std::end(kBoth)) {
					const auto rest = static_cast<std::uint32_t>(static_cast<int>(a_person.in) - kFirstOwn);
					return { Forms::kFirstOther + 2u * (rest * static_cast<std::uint32_t>(std::size(kBoth)) + static_cast<std::uint32_t>(both - std::begin(kBoth))) + small, kMovements[found].seconds, std::format("{}{}", kRestNames[rest], name) };
				}
				if (found >= 0) {
					return { Forms::kFirstRest + 2u * (kRests + found) + small, kMovements[found].seconds, std::format("{}{}", kRestNames[static_cast<int>(a_person.in) - kFirstOwn], kMovements[found].name) };
				}
			}
			if (a_pose > Pose::kCount || (a_person.in == Pose::kDown && !Of(a_pose).loop)) {  // with the head on the table nothing else is done
				return {};
			}
			return { (a_gesture && Of(a_pose).loop ? Forms::kFirstPassing : Forms::kFirstPose) + 2u * static_cast<std::uint32_t>(a_pose) + w, Of(a_pose).seconds[w], Of(a_pose).name };
		}

		RE::Actor* Actor(const Person& a_person) { return Engine::AsActor(a_person.who); }

		bool Play(Person& a_person, Pose a_pose, bool a_gesture, const Clip& a_clip);

		bool Play(Person& a_person, Pose a_pose, bool a_gesture)
		{
			return Play(a_person, a_pose, a_gesture, ClipOf(a_person, a_pose, a_gesture));
		}

		bool Play(Person& a_person, Pose a_pose, bool a_gesture, const Clip& a_clip)
		{
			const auto idle = Forms::Find<RE::TESIdleForm>(a_clip.form);
			const auto actor = Actor(a_person);
			const bool plays = actor && idle && Engine::PlayIdle(actor, idle);
			const bool other = !Of(a_pose).loop && a_gesture == Ends(a_pose);
			if (Try::tap || Try::rest || !plays) {
				REX::INFO("{}: {}{}", actor ? actor->GetDisplayFullName() : "nobody", a_clip.name, plays ? (other ? ", a gesture in the other slot" : a_gesture ? ", a gesture" : "") : " REFUSED");
			}
			if (plays) {
				if (a_person.playing != Pose::kNone && a_person.gesture != a_gesture) {
					(a_gesture ? a_person.sittingFades : a_person.gestureFades) = a_person.me && Try::slots ? Try::fades.load() : kFades;
				}
				a_person.other = other;
				a_person.from = Pose::kNone;
				a_person.playing = a_pose;
				a_person.gesture = a_gesture;
				a_person.played = 0.0f;
				if (IsOwn(a_pose)) {
					a_person.in = a_pose;
					a_person.phase = 0.0f;
				} else if (a_pose == Pose::kLower) {
					a_person.phase = 0.0f;  // the way of sitting goes on in it from its beginning
				} else if (a_clip.form < Forms::kFirstOther) {
					a_person.in = Pose::kNone;  // one of the game's: where it leaves the body isn't one of our ways
				}
			}
			return plays;
		}

		float Ease(float a_t) { return a_t * a_t * (3.0f - 2.0f * a_t); }

		float Curve(std::span<const std::pair<float, float>> a_points, float a_t)  // as curve() in tools\anim\moves.py
		{
			for (std::size_t i = 0; i + 1 < a_points.size(); ++i) {
				const auto [a, x] = a_points[i];
				const auto [b, y] = a_points[i + 1];
				if (a_t <= b) {
					return x + (y - x) * Ease(std::clamp((a_t - a) / (b - a), 0.0f, 1.0f));
				}
			}
			return a_points.back().second;
		}

		// A look round broken off: the head comes back from where it is, slowly, instead of the game's half second (round 7: 112 degrees a second).
		// The same numbers as ROUND and SIDE in tools\anim\rest.py (how far up, how far aside), and the nearest of the ways back made there (TURN_ASIDE, TURN_UP); kNone: near enough as it is
		Pose TurnBack(const Person& a_person)
		{
			static constexpr std::pair<float, float> kRoundUp[]{ { 0.0f, 0.0f }, { 0.2f, 0.0f }, { 2.0f, 1.0f }, { 4.9f, 0.9f }, { 6.9f, 0.0f }, { 7.2f, 0.0f } };
			static constexpr std::pair<float, float> kRoundAside[]{ { 0.0f, 0.0f }, { 0.3f, 0.0f }, { 2.4f, -23.0f }, { 3.2f, -24.0f }, { 5.5f, 18.0f }, { 7.2f, 0.0f } };
			static constexpr std::pair<float, float> kSideUp[]{ { 0.0f, 0.0f }, { 0.2f, 0.0f }, { 1.8f, 0.95f }, { 3.7f, 1.0f }, { 4.9f, 0.45f }, { 6.6f, 0.0f }, { 7.0f, 0.0f } };
			static constexpr std::pair<float, float> kSideAside[]{ { 0.0f, 0.0f }, { 0.25f, 0.0f }, { 2.1f, 23.0f }, { 3.7f, 26.0f }, { 5.7f, 5.0f }, { 7.0f, 0.0f } };
			static constexpr float kAside[]{ -24.0f, -12.0f, 0.0f, 12.0f, 24.0f }, kUp[]{ 0.5f, 1.0f };
			const auto& p = a_person;
			if (!p.gesture || (p.playing != Pose::kAround && p.playing != Pose::kAside)) {
				return Pose::kNone;
			}
			const bool  round = p.playing == Pose::kAround;
			const float up = round ? Curve(kRoundUp, p.played) : Curve(kSideUp, p.played), aside = round ? Curve(kRoundAside, p.played) : Curve(kSideAside, p.played);
			if (std::abs(aside) < 6.0f && up < 0.3f) {
				return Pose::kNone;
			}
			int   best = 0;
			float off = 1e9f;
			for (int a = 0; a < 5; ++a) {
				for (int u = 0; u < 2; ++u) {
					if (const float d = std::abs(aside - kAside[a]) + 16.0f * std::abs(up - kUp[u]); d < off) {
						off = d;
						best = 2 * a + u;
					}
				}
			}
			return static_cast<Pose>(static_cast<int>(Pose::kTurn0) + best);
		}

		bool TurnsBack(Person& a_person)
		{
			auto&      p = a_person;
			const auto back = TurnBack(p);
			if (back == Pose::kNone) {
				return false;
			}
			const auto clip = ClipOf(p, back, true);
			if (!clip.form || !clip.name.ends_with(NameOf(back)) || !Play(p, back, false, clip)) {  // in the slot of the ways of sitting: see Ends
				return false;
			}
			p.takes = clip.seconds;
			p.left = std::max(kFades, clip.seconds - kHolds);  // the next comes in when the head is back
			return true;
		}

		// her cards are laid down and the hands back: from there on Lower is the way of sitting it leads to (tools\anim\rest.py), and any gesture may come out of it
		bool Lowered(const Person& a_person) { return a_person.playing == Pose::kLower && a_person.played > 2.0f; }

		// what the player is to do goes into the free slot: nothing has to end first (a look round has a way back of its own)
		bool AtOnce(const Person& a_person, Pose a_once)
		{
			return Try::slots && a_person.me && IsOwn(a_person.in) && a_person.in != Pose::kDown && std::ranges::find(kBoth, NameOf(a_once)) != std::end(kBoth) && TurnBack(a_person) == Pose::kNone;
		}

		float FreeIn(const Person& a_person) { return a_person.gesture ? a_person.sittingFades : a_person.gestureFades; }  // seconds until the slot takes something that isn't in use now

		// the next animation on the way to what they are to do, if its slot is free
		// A super mutant's behaviour lets the head follow as long as he sits, whatever we say (LookAt_IsActive in FurnitureNoMirrorBehavior writes bAllowHeadTracking), and the game itself turned him to whoever spoke, the
		// chest too, up to 212 degrees a second (strong8, 2026-12-25). So between his looks at people there is no way for him to go. Set once, not again and again; People::Leave gives the game's own numbers back
		void KeepsStill(Person& a_person) { Engine::HeadTurns(Actor(a_person), 0.01f, 0.014f, 0.0f, true); }

		void Step(Person& a_person)
		{
			auto&      p = a_person;
			const auto sit = [&] {
				const Pose now = IsOwn(p.sits) && IsOwn(p.in) ? p.in : p.sits;  // out of a gesture back into the way it began in; from there to another one is a movement of its own
				if (now != Pose::kNone && p.sittingFades <= 0.0f && !Play(p, now, false)) {
					p.sittingFades = 0.5f;  // not now
				}
			};
			if (p.once != Pose::kNone && AtOnce(p, p.once)) {
				if ((Ends(p.playing) && !Lowered(p) && p.left > 0.0f) || FreeIn(p) > 0.0f) {
					return;  // her cards are laid down first
				}
				if (p.from != Pose::kNone && p.played < 0.5f * p.takes) {  // in the first half of a change of sitting the body is nearer to where it began: it stays there
					p.in = p.sits = p.from;
				}
				const bool gesture = !p.gesture;
				const auto pose = std::exchange(p.once, Pose::kNone);
				const auto clip = ClipOf(p, pose, gesture);
				if (clip.form && Play(p, pose, gesture, clip)) {
					p.takes = clip.seconds;
					p.left = std::max(kFades, clip.seconds - (Ends(pose) ? kHolds : kBlend));
				}
			} else if (p.once != Pose::kNone) {
				if (((p.gesture && IsOwn(p.playing)) || (Ends(p.playing) && !Lowered(p))) && p.left > 0.0f) {
					return;  // on the way to another way of sitting: that ends first, about a second at most, or the body snaps over (hand6, 2026-12-20: Chips to Cheek); so do a lay-down and a way back
				}
				if (p.gesture) {
					if (!TurnsBack(p)) {
						sit();  // out of the one they are at; a look round has a way back of its own
					}
				} else if (p.gestureFades <= 0.0f) {
					const auto pose = std::exchange(p.once, Pose::kNone);
					const auto clip = ClipOf(p, pose, true);
					if (clip.form && Play(p, pose, true, clip)) {
						p.takes = clip.seconds;
						p.left = std::max(kFades, clip.seconds - kBlend);  // the way of sitting comes in before the gesture is quite over, or the game puts their hands in the lap
					}
				}
			} else if ((Ends(p.playing) || p.other) && p.left > 0.0f) {
				// a lay-down or a way back plays to its end; it is in the slot of the ways of sitting, because the game takes no gesture while one plays (round 7: Lay after Peek was never seen)
			} else if (p.gesture) {
				if (p.left <= 0.0f) {
					sit();
				}
			} else if (const auto way = std::ranges::find_if(kWays, [&](const Way& w) { return w.from == p.in && w.to == p.sits; }); way != std::end(kWays) && p.gestureFades <= 0.0f) {
				const auto i = static_cast<std::uint32_t>(way - std::begin(kWays));
				const auto from = p.in;
				if (Play(p, p.sits, true, { Forms::kFirstGoing + 2 * i + (Small(p) ? 1u : 0u), way->seconds, std::format("{} to {}", kRestNames[static_cast<int>(way->from) - kFirstOwn], kRestNames[static_cast<int>(way->to) - kFirstOwn]) })) {
					p.left = way->seconds - kBlend;
					p.takes = way->seconds;
					p.from = from;
				} else {
					p.gestureFades = 0.5f;
				}
			} else if (p.sits != Pose::kNone && p.playing != p.sits && p.gestureFades <= 0.0f) {
				if (Play(p, p.sits, true)) {
					p.left = kFades;
				} else {
					p.gestureFades = 0.5f;
				}
			}
		}

		// the ways of sitting a manner likes, the likeliest first
		Pose Likes(const Person& a_person)
		{
			static constexpr Pose ways[Poker::kManners][4]{
				{ Pose::kArmsUp, Pose::kArms, Pose::kHandsOut, Pose::kSlumped },       // careful
				{ Pose::kArms, Pose::kArmsUp, Pose::kHandsOut, Pose::kHeadInHand },    // solid
				{ Pose::kArmsUp, Pose::kHeadInHand, Pose::kArms, Pose::kUpright },     // sharp
				{ Pose::kHeadInHand, Pose::kHandsOut, Pose::kArms, Pose::kArmsUp },    // curious
				{ Pose::kHandsOut, Pose::kArmsUp, Pose::kHeadInHand, Pose::kArms },    // bully
				{ Pose::kHeadInHand, Pose::kHandsOut, Pose::kSlumped, Pose::kArmsUp }, // reckless
				{ Pose::kArmsUp, Pose::kArms, Pose::kHeadInHand, Pose::kUpright }    // expert
			};
			static constexpr Pose own[Poker::kManners][4]{
				{ Pose::kFolded, Pose::kGuard, Pose::kBack, Pose::kChin },    // careful
				{ Pose::kGuard, Pose::kFolded, Pose::kChips, Pose::kCheek },  // solid
				{ Pose::kChin, Pose::kGuard, Pose::kChips, Pose::kBack },     // sharp
				{ Pose::kCheek, Pose::kFolded, Pose::kGuard, Pose::kChips },  // curious
				{ Pose::kBack, Pose::kChips, Pose::kGuard, Pose::kChin },     // bully
				{ Pose::kChips, Pose::kCheek, Pose::kBack, Pose::kFolded },   // reckless
				{ Pose::kGuard, Pose::kBack, Pose::kChin, Pose::kFolded }     // expert
			};
			const float r = Between(0.0f, 1.0f);
			return (Try::rest ? own : ways)[a_person.manner % Poker::kManners][r < 0.42f ? 0 : r < 0.70f ? 1 : r < 0.88f ? 2 : 3];
		}

		// with our own ways of sitting: what the game's stand for. Forearms on the table, head up or down: they stay as they are
		Pose OwnFor(const Person& a_person, Pose a_pose)
		{
			if (!Try::rest || IsOwn(a_pose) || a_pose == Pose::kNone) {
				return a_pose;
			}
			switch (a_pose) {
			case Pose::kArms: case Pose::kArmsUp: case Pose::kStudy: return IsOwn(a_person.sits) ? a_person.sits : Pose::kGuard;
			case Pose::kHandsOut: return Pose::kFolded;
			case Pose::kDespair: return Pose::kDown;
			case Pose::kHeadInHand: return Pose::kCheek;
			case Pose::kSlumped: case Pose::kUpright: return Pose::kBack;
			default: return a_pose;
			}
		}

		// a way of sitting nobody else has just now, as far as possible
		Pose OwnWay(const Person& a_person)
		{
			Pose way = Likes(a_person);
			for (int tries = 0; tries < 8; ++tries) {
				const auto others = std::ranges::count_if(g_people, [&](const Person& p) { return &p != &a_person && p.who && p.sits == way; });
				if (way != a_person.sits && others < (tries < 5 ? 1 : 2)) {
					break;
				}
				way = Likes(a_person);
			}
			return way;
		}
	}

	void Forget()
	{
		g_people = {};
		Mutants::Forget();
	}

	void Drop(int a_place)
	{
		g_people[a_place] = {};
		Mutants::Drop(a_place);
	}

	void Reset()
	{
		for (int i = 0; i < 6; ++i) {
			Leave(i);
		}
	}

	void Sit(int a_place, RE::Actor* a_actor, int a_manner)
	{
		auto& p = g_people[a_place];
		p = {};
		if (!a_actor) {
			return;
		}
		p.who = Engine::HandleOf(a_actor);
		const auto npc = a_actor->GetNPC();
		p.woman = npc && npc->GetSex() == RE::SEX::kFemale;
		p.manner = a_manner;
		p.me = a_actor == RE::PlayerCharacter::GetSingleton();
		p.poses = !Guests::Stands(a_actor) && (!a_actor->race || a_actor->race->GetFormID() != 0x0001A009);  // SuperMutantRace: one way of sitting, the game's own; robots stand
		p.calm = Between(8.0f, 25.0f);
		p.alone = Between(4.0f, 18.0f);
		p.robot = Try::robotsSit && Guests::Stands(a_actor);
		p.mutant = Mutants::Is(a_actor);
		if (p.mutant) {
			p.alone = Between(15.0f, 40.0f);
			if (Try::mutantLooks && Try::rest) {
				KeepsStill(p);
			}
			Mutants::Sit(a_place, a_actor);
		}
		Do(a_place, Pose::kHandsOnTable, OwnWay(p));
	}

	void Leave(int a_place)
	{
		auto& p = g_people[a_place];
		if (const auto actor = Actor(p)) {
			if (p.playing != Pose::kNone) {
				Engine::Event(actor, "idleStop");
			}
			if (p.mutant) {
				Mutants::Leave(a_place);
			}
			if (!p.me) {
				Engine::StopLooking(actor);
				if (Try::rest) {
					Engine::HeadFollows(actor, false);
					Engine::HeadTurns(actor, 0.0f, 0.0f);
				}
			}
		}
		p = {};
	}

	bool Here(int a_place)
	{
		return g_people[a_place].who && Actor(g_people[a_place]);
	}

	bool Poses(int a_place) { return Here(a_place) && g_people[a_place].poses; }

	void Settle(int a_place, Pose a_pose, bool a_now)
	{
		auto& p = g_people[a_place];
		if (p.mutant && a_pose == Pose::kDespair) {
			Mutants::Do(a_place, Mutants::What::kSulk);
		}
		if (!Actor(p) || !p.poses) {
			return;
		}
		p.sits = OwnFor(p, a_pose);
		if (a_pose == Pose::kDespair) {
			p.calm = Between(15.0f, 30.0f);  // head on the table for a while, then he sits up and watches (whole2: it was eleven minutes)
		}
		if (a_now) {  // out of a gesture too; otherwise its end leads there
			p.once = Pose::kNone;
			p.left = 0.0f;
			p.calm = std::max(p.calm, 5.0f);  // and no small movement while they hold their cards up (own6)
		}
		Step(p);
	}

	void Do(int a_place, Pose a_once, Pose a_then)
	{
		auto& p = g_people[a_place];
		if (p.robot && Actor(p) && (a_once == Pose::kNod || a_once == Pose::kCheer)) {  // a robot's win is the quiet one (Arli, 2026-12-20: "which would fit the robots")
			Guests::RobotNods(a_place);
			return;
		}
		if (p.robot && Actor(p) && a_once == Pose::kPush) {
			Guests::RobotPushes(a_place);
			return;
		}
		if (p.mutant) {
			Mutants::Do(a_place, a_once == Pose::kPush ? Mutants::What::kPush : a_once == Pose::kNod || a_once == Pose::kCheer || a_once == Pose::kClap ? Mutants::What::kWin : a_once == Pose::kFacePalm || a_once == Pose::kBoo ? Mutants::What::kSulk : a_once == Pose::kJaw ? Mutants::What::kScratch : Mutants::What::kNothing);
			return;
		}
		if (!Actor(p) || !p.poses || Of(a_once).loop) {
			return;
		}
		if (a_then != Pose::kNone) {
			p.sits = OwnFor(p, a_then);
		}
		p.once = a_once;
		Step(p);
	}

	void Look(int a_place, RE::TESObjectREFR* a_at, How a_how, float a_after)
	{
		auto&      p = g_people[a_place];
		const auto actor = Actor(p);
		if (!actor || p.me) {
			return;
		}
		const bool big = p.mutant && Try::mutantLooks;
		if (big && StaresFor(a_place) > 0.0f) {  // nobody takes him off it
			return;
		}
		if (!Try::rest || !(p.poses || big)) {
			a_at && a_at != actor ? Engine::LookAt(actor, a_at) : Engine::StopLooking(actor);
			return;
		}
		// With his head so far in front of him every look is seen from afar. The game turned him to whoever's turn it was, chest and all, at once, until the caps went to the middle (Arli, 2026-12-25). Now a look
		// ends as it does with people, one is over before the next begins, and he lets many of them go by; not the big moments
		if (big && a_at && (p.lookAfter >= 0.0f || p.lookFor >= 0.0f || (a_how == How::kGlance && (p.enough > 0.0f || Between(0.0f, 1.0f) < 0.3f)))) {
			return;
		}
		p.at = a_at && a_at != actor ? Engine::HandleOf(a_at) : RE::ObjectRefHandle{};
		p.how = a_how;
		p.lookAfter = a_after;
		if (p.at) {
			g_watched = p.at;
		}
	}

	void HisTurn(int a_place)
	{
		if (const auto& p = g_people[a_place]; p.mutant && (p.lookAfter >= 0.0f || p.lookFor >= 0.0f)) {
			Look(a_place, nullptr);  // so that he is back over his caps when he bets
		}
	}

	float StaresFor(int a_place) { return g_people[a_place].mutant ? Mutants::StaresFor(a_place) : 0.0f; }

	void NoStare(int a_place, float a_seconds)
	{
		if (auto& p = g_people[a_place]; p.mutant) {
			HisTurn(a_place);
			p.stares = std::max(p.stares, 15.0f + a_seconds);  // Stares above: at the big moments from 15 on
		}
	}

	bool Does(int a_place, Pose a_once) { return (g_people[a_place].gesture || g_people[a_place].other) && g_people[a_place].playing == a_once; }

	float Begins(int a_place, Pose a_once) { return Does(a_place, a_once) && g_people[a_place].once == Pose::kNone ? g_people[a_place].takes : 0.0f; }

	namespace
	{
		RE::TESObjectREFR* SomebodyElse(const Person& a_person)
		{
			const auto me = Actor(a_person);
			const auto watched = g_watched.get();
			std::vector<RE::TESObjectREFR*> can;
			for (const auto& o : g_people) {
				if (const auto a = Actor(o); a && a != me) {
					if (a == watched.get() && Between(0.0f, 1.0f) < 0.5f) {
						return a;
					}
					can.push_back(a);
				}
			}
			return can.empty() ? nullptr : can[static_cast<std::size_t>(Between(0.0f, 0.999f) * static_cast<float>(can.size()))];
		}

		// Strong looks somebody down: head and neck, and the chest a little ("A minimal torso movement, with the rest being with the head and neck"), all of it in the animation, one for each chair, so the game's own
		// following has nothing to add (HeadTurns stays shut). The game had him do it all the time: "if he does it sometimes, it'll make sure he doesn't look like he's mainly just looking forward" (Arli,
		// 2026-12-25). At the big moments (somebody all in, somebody wins) unless he has just done it, and at every second look when the last time is a while ago
		bool Stares(Person& a_person, RE::TESObjectREFR* a_at)
		{
			if (!Try::mutantStares || (!Try::staresNow && (a_person.how == How::kTurn ? a_person.stares > 15.0f : a_person.stares > 0.0f || Between(0.0f, 1.0f) < 0.5f))) {
				return false;
			}
			const int here = static_cast<int>(&a_person - g_people.data());
			int       chairs = 1;  // the next one on his left has the next number
			while (chairs < 6 && Actor(g_people[(here + chairs) % 6]) != a_at) {
				++chairs;
			}
			const auto root = a_at->Get3D();
			const auto head = root ? root->GetObjectByName("HEAD") : nullptr;  // the bone is in the middle of the head, the eyes 8 ahead of it
			const auto turn = a_at->data.angle.z;
			if (!Mutants::Stares(here, chairs, (head ? head->world.translate : a_at->data.location + RE::NiPoint3(std::sin(turn), std::cos(turn), 0.0f) * 14.0f) + RE::NiPoint3(std::sin(turn), std::cos(turn), 0.0f) * 8.0f)) {
				return false;
			}
			a_person.stares = Between(30.0f, 50.0f);
			return true;
		}

		// Most of a look is done by the eyes; the head follows half a second later, a little and slowly, and goes back to what the pose looks at.
		// Not only for looks: the game needs that long to take the new one in, and a head let go at once starts off toward the one before (heads3, 2026-12-20)
		void Looks(Person& a_person, float a_seconds)
		{
			auto&      p = a_person;
			const auto passed = [&](float& a_left) { return a_left >= 0.0f && (a_left -= a_seconds) < 0.0f && (a_left = -1.0f, true); };
			const bool held = p.sits == Pose::kCheek || p.sits == Pose::kChin;  // the head lies on a hand
			const bool turns = p.how == How::kTurn;
			p.enough = std::max(0.0f, p.enough - a_seconds);
			p.stares = std::max(0.0f, p.stares - a_seconds);
			if (p.sits == Pose::kDown) {
				p.lookAfter = -1.0f;
				p.alone = Between(9.0f, 28.0f);
			}
			if ((p.gesture && (p.playing == Pose::kAround || p.playing == Pose::kAside)) || (p.playing >= Pose::kTurn0 && p.playing <= Pose::kTurn9)) {
				p.alone = std::max(p.alone, 2.0f);  // the head is on its way already
			}
			if (p.lookAfter < 0.0f && p.lookFor < 0.0f && passed(p.alone)) {  // of their own, now and then
				if (g_quiet > 0.0f) {
					p.alone = g_quiet + 0.1f;
				} else {
					p.alone = p.mutant ? Between(25.0f, 50.0f) : Between(7.0f, 20.0f);
					if (const auto one = SomebodyElse(p)) {
						p.at = Engine::HandleOf(one);
						p.how = How::kGlance;
						p.lookAfter = 0.0f;
						g_quiet = Between(1.5f, 4.0f);
					}
				}
			}
			if (passed(p.lookAfter)) {
				if (const auto at = p.at.get()) {
					// The game takes in somebody new only while the head may follow (heads3): so it may at once, but by nothing yet. Without gentle limits for this one
					// the head stays where it is and only the eyes look: the game's own way throws it round
					if (p.lookFor < 0.0f) {
						Engine::HeadFollows(Actor(p), Engine::HeadTurns(Actor(p), 0.01f, 0.03f, 0.0f, p.mutant));
					}
					Engine::LookAt(Actor(p), at.get());
					p.headAfter = p.lookFor < 0.0f ? Between(0.45f, 0.75f) : 0.0f;
					p.lookFor = p.how == How::kTurn ? Between(3.5f, 6.5f) : Between(3.0f, 6.5f);
				} else {
					p.lookFor = 0.0f;
				}
			}
			if (passed(p.headAfter)) {
				const auto at = p.at.get();
				const bool stares = p.mutant && at && Stares(p, at.get());
				if (stares) {
					p.lookFor = 5.3f;  // then he turns back (tools\anim\strong.py, STARE)
				}
				const bool gently = stares || (p.mutant ? Engine::HeadTurns(Actor(p), turns ? 46.0f : 30.0f, turns ? 0.016f : 0.014f, 20.0f, true) : Engine::HeadTurns(Actor(p), held ? 5.0f : p.how == How::kTurn ? 38.0f : 17.0f, p.how == How::kTurn ? 0.04f : 0.03f, held ? 4.0f : 20.0f));  // up as far as the other's face: from the cards that is more than sideways
				REX::INFO("{} {} {}{}", Actor(p)->GetDisplayFullName(), stares ? "stares at" : p.how == How::kTurn ? "turns to" : "glances at", at ? at->GetDisplayFullName() : "nobody", gently ? "" : ", with the eyes only");
			}
			if (passed(p.lookFor)) {
				p.headAfter = -1.0f;
				p.enough = Between(9.0f, 20.0f);
				if (p.mutant) {
					KeepsStill(p);
				}
				Engine::HeadFollows(Actor(p), false);  // the head goes back as slowly as it came; the eyes are let go at once
				Engine::StopLooking(Actor(p));
			}
		}
	}

	bool Ready(int a_place)
	{
		auto& p = g_people[a_place];
		if (!Actor(p) || !p.poses || (!p.gesture && p.gestureFades <= 0.0f) || Ends(p.playing) || (p.gesture && IsOwn(p.playing))) {
			return true;  // the cards laid down early, a head on its way back, a change of sitting: it ends by itself, nobody waits for it, and what comes next comes after it (round 8: a check 0.6 s into Back to Cheek cut it, 76 degrees a second)
		}
		p.once = Pose::kNone;
		if (AtOnce(p, Pose::kPush)) {
			return FreeIn(p) <= 0.0f;
		}
		if (TurnsBack(p)) {
			return true;
		}
		p.left = 0.0f;
		Step(p);
		return false;
	}

	bool Instead(int a_place, Pose a_once)
	{
		auto& p = g_people[a_place];
		if (!Actor(p) || !p.poses || !(p.gesture || p.other) || p.playing == a_once) {
			return false;
		}
		const bool gesture = p.other ? !p.gesture : !Ends(a_once);
		const auto clip = ClipOf(p, a_once, gesture);
		if (!clip.form || !clip.name.ends_with(NameOf(a_once)) || !Play(p, a_once, gesture, clip)) {  // not another one in its place (ClipOf finds Shift where a way of sitting has no such movement). The game takes no gesture while one plays: Lay goes into the other slot
			return false;
		}
		p.once = Pose::kNone;
		p.takes = clip.seconds;
		p.left = std::max(kFades, clip.seconds - (Ends(a_once) ? kHolds : kBlend));  // the next comes in when it stands still
		return true;
	}

	// The game blends from one animation into the next, 0.3 s, and a slot has to be free first. When the view changes all that can go by between two pictures: her animations are moved on (Arli, 2026-12-22: "Since we
	// snap to the camera angle of the cards, it won't matter if we do the same to show the hand there already"). In two parts: what is asked for begins with the body's next own update, one picture later; moved on
	// in the same one, the way was still to be seen (look8m, leap1). And what it is moved to is seen one picture after that (look9)
	bool Jump(int a_place, Pose a_once)
	{
		auto&      p = g_people[a_place];
		const auto actor = Actor(p);
		if (!actor || !p.me || !p.poses || !IsOwn(p.in) || p.in == Pose::kDown || p.once == Pose::kPush || p.once == Pose::kKnock || p.once == Pose::kTapCards) {  // caps wait for a push that hasn't begun
			return false;
		}
		if (p.from != Pose::kNone && p.played < 0.5f * p.takes) {  // as in Step
			p.in = p.sits = p.from;
		}
		const bool gesture = !p.gesture;
		const auto clip = ClipOf(p, a_once, gesture);
		if (!clip.form || !clip.name.ends_with(NameOf(a_once))) {
			return false;
		}
		Engine::Forward(actor, FreeIn(p));
		if (!Play(p, a_once, gesture, clip)) {
			return false;
		}
		HandTrace::Mark("ASKED FOR");
		p.once = Pose::kNone;
		p.takes = clip.seconds;
		p.left = clip.seconds - (Ends(a_once) ? kHolds : kBlend);
		return true;
	}

	bool Arrive(int a_place, float a_on)
	{
		auto&      p = g_people[a_place];
		const auto actor = Actor(p);
		if (Engine::Loads(actor)) {
			HandTrace::Mark("IS READ");
			return false;
		}
		HandTrace::Mark("SENT AHEAD");
		Engine::Forward(actor, kFades + a_on);
		p.left = std::max(0.0f, p.left - kFades - a_on);
		p.played += kFades + a_on;
		p.gestureFades = p.sittingFades = 0.0f;
		return true;
	}

	void Hurry(int a_place)
	{
		if (auto& p = g_people[a_place]; Ends(p.playing)) {
			p.left = 0.0f;
		}
	}

	void Unask(int a_place, Pose a_once)
	{
		if (auto& p = g_people[a_place]; p.once == a_once) {
			p.once = Pose::kNone;
		}
	}

	bool Acts(int a_place)
	{
		const auto& p = g_people[a_place];
		const auto  is = [](Pose a_pose) { return a_pose == Pose::kPush || a_pose == Pose::kKnock || a_pose == Pose::kTapCards; };
		return is(p.once) || ((p.gesture || p.other) && is(p.playing) && p.left > 0.0f);
	}

	bool Busy(int a_place) { return g_people[a_place].once != Pose::kNone || ((g_people[a_place].gesture || g_people[a_place].other) && g_people[a_place].left > 0.0f); }

	void Update(float a_seconds)
	{
		g_quiet = std::max(0.0f, g_quiet - a_seconds);
		g_still = std::max(0.0f, g_still - a_seconds);
		Mutants::Update(a_seconds);
		for (int i = 0; i < 6; ++i) {
			auto& p = g_people[i];
			if (!Actor(p) || !p.poses) {
				if (p.mutant && Try::mutantLooks && Try::rest && Actor(p)) {
					Looks(p, a_seconds);
				}
				continue;
			}
			for (const auto f : { &Person::left, &Person::gestureFades, &Person::sittingFades }) {
				p.*f = std::max(0.0f, p.*f - a_seconds);
			}
			if (Try::rest && !p.me) {
				Looks(p, a_seconds);
			}
			p.phase += a_seconds;
			p.played += a_seconds;
			Step(p);
			if (p.gesture || p.other || p.once != Pose::kNone || Ends(p.playing)) {  // nor while the cards are laid down: what she decided comes right after it (keys7, 23:12: it had to wait for a movement of the head)
				continue;
			}
			p.calm -= a_seconds;
			if (p.calm <= 0.0f && Try::rest) {  // rarely, and small; now and then another way of sitting. Never two at once
				if (g_still > 0.0f) {
					p.calm = g_still + 0.1f;
					continue;
				}
				if (const float at = std::fmod(p.phase, kRestSeconds); IsOwn(p.in) && std::ranges::none_of(kHomes, [&](const Home& h) { return h.rest == p.in && at >= h.from && at <= h.to; })) {
					p.calm = 0.1f;  // the head is elsewhere in its loop and would jump to where the movement begins
					continue;
				}
				g_still = Between(2.5f, 5.0f);
				p.calm = Between(11.0f, 30.0f);
				static constexpr Pose own[kRests][3]{ { Pose::kDrum, Pose::kShift, Pose::kJaw }, { Pose::kShift, Pose::kNeck, Pose::kJaw }, { Pose::kDrum, Pose::kShift, Pose::kNeck }, { Pose::kDrum, Pose::kShift, Pose::kJaw },
					{ Pose::kDrum, Pose::kShift, Pose::kShift }, { Pose::kShift, Pose::kNeck, Pose::kShift }, {} };
				const bool  free = p.in != Pose::kCheek && p.in != Pose::kChin;  // the head isn't held
				const float r = Between(0.0f, 1.0f);
				if (!IsOwn(p.in) || p.in == Pose::kDown || r < (free ? 0.22f : 0.5f)) {
					Settle(i, OwnWay(p));
				} else if (free && Try::looks && r < 0.72f) {  // without them (Arli's choice) the small movements of the way of sitting
					Do(i, r < 0.47f ? Pose::kAround : Pose::kAside);
				} else {
					Do(i, own[static_cast<int>(p.in) - kFirstOwn][std::uniform_int_distribution<int>(0, 2)(g_random)]);
				}
				continue;
			}
			if (p.calm <= 0.0f) {
				p.calm = Between(14.0f, 38.0f);
				static constexpr Pose small[]{ Pose::kRubFace, Pose::kSpread, Pose::kLeanIn, Pose::kShiftA, Pose::kSpread };
				Do(i, small[std::uniform_int_distribution<int>(0, 4)(g_random)], OwnWay(p));
			}
		}
	}

	void Tap(int a_place, int a_how)
	{
		auto& p = g_people[a_place];
		if (p.robot) {
			Guests::RobotTaps(a_place);
		} else if (p.mutant && a_how > 0) {
			Mutants::Do(a_place, Mutants::What::kTap);
		} else if (a_how > 0) {
			Do(a_place, a_how == 1 || (a_how == 3 && a_place & 1) ? Pose::kTapCards : Pose::kKnock);
		}
	}
}
