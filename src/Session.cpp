#include "Session.h"

#include "Cuts.h"
#include "Engine.h"
#include "Forms.h"
#include "Glow.h"
#include "Guests.h"
#include "Mutants.h"
#include "People.h"
#include "Places.h"
#include "Play.h"
#include "Signs.h"
#include "Sounds.h"
#include "Texts.h"
#include "Try.h"
#include "TableTop.h"
#include "Voices.h"
#include "poker/Player.h"

#include <random>

namespace Session
{
	using Poker::Event;
	using Poker::Move;
	using Texts::Id;

	namespace
	{
		struct Chair
		{
			RE::ObjectRefHandle who;
			int             manner{ 0 };
			bool            player{ false };
			bool            in{ false };       // still in the tournament, as far as it was shown
			bool            sits{ false };     // but without caps for now: sits out and buys back in later
			float           buys{ 0.0f };      // buys back in now: how long the caps have waited for the hand; 0 doesn't
			int             with{ 0 };         // with so many
			bool            peeked{ false };   // has looked at his cards in this hand
			int             before{ 0 };       // chips when the hand began
			float           gone{ 0.0f };      // for how long he hasn't been at the table
			float           goes{ 0.0f };      // out for good: gets up and leaves the table in so many seconds (Try::leaves)
		};

		enum class Think
		{
			kNo,
			kPeek,   // lifts his cards first
			kWeigh,  // thinks
			kPlayer  // the game waits for her
		};

		struct State
		{
			bool                   on{ false };
			RE::ObjectRefHandle    table;
			RE::NiPoint3           at;               // where it stood when the game began
			float                  turn{ 0.0f };
			Setup                  setup;
			Poker::Game            game;
			Poker::Random          random;
			std::array<Chair, 6>   chair{};
			TableTop               top;
			float                  wait{ 0.0f };   // until the next thing happens
			Think                  think{ Think::kNo };
			float                  peek{ 0.0f };   // how far into the peek
			float                  peekFor{ 0.0f };
			float                  late{ 0.0f };     // how long something has waited for somebody's hand
			bool                   laying{ false };  // the one who acts lays the cards down early (People::kLay): they stay up kLayHolds, while the game blends over
			struct Own  // her look at her own cards (Try::looksAt)
			{
				enum class Stage
				{
					kNo,
					kUp,
					kDown
				};
				Stage      stage{ Stage::kNo };
				Cuts::Held held{ Cuts::Held::kNo };  // the button
				bool       byHand{ false };          // the hand lays them down; it doesn't if it never got to them
				bool       asked{ false };           // the hand is to come
				float      hand{ 0.0f };             // on its way to them, and there, for so long
				float      from{ 0.0f };             // how far up they were when this stage began
				bool       boardLit{ false };
				bool       jumps{ false };           // the view is about to change to them, and with it the cards are up and the hand is there (Try::jumps)
				bool       ready{ true };            // the hand is there: now it may change
				bool       close{ false };           // it has changed
				bool       with{ false };            // the hand is with the cards: her body may be drawn
				bool       rises{ false };           // the view has cut into the lift: hand and cards come up the rest of the way before her eyes
				bool       enough{ false };          // as long as the hand holds them; the button has to be let go first
				float      time{ 0.0f };             // in this stage
			};
			Own                    own;
			std::optional<Event>   next;             // has happened by the rules, but waits until her cards lie on the table
			int                    pushes{ -1 };     // whose caps have to be there before anything else happens
			int                    acts{ -1 };       // who is about to act: their hand has to be free first (Try::hands)
			float                  hers{ 0.0f };   // for how long the player has been thinking
			int                    called{ 0 };    // how often somebody has asked her to hurry
			Poker::Decision        decision;
			int                    player{ -1 };
			bool                   over{ false };
			float                  speed{ 1.0f };
			std::array<Poker::Card, 2> mine{ Poker::kNoCard, Poker::kNoCard };  // the player's, as far as dealt
			bool                   folded{ false };
			bool                   decided{ true };  // as seen: no hand is running, or somebody has won it
			int                    result{ 0 };
			std::string            line;
			Won                    won;              // the message about whoever has just won, and for how much longer
			float                  wonFor{ 0.0f };
			std::vector<Poker::Card> board;  // as far as it was shown
			struct Coming  // a cash game: asked to an empty chair, on the way or sitting and waiting for the next hand
			{
				RE::ObjectRefHandle who;
				float               for_{ 0.0f };
			};
			std::vector<Coming>        coming;
			std::vector<std::uint32_t> gone;  // a cash game: who has left it, or didn't come; not asked again
			float                      asked{ 99.0f };  // since empty chairs were last offered
			bool                       rejoin{ false };  // she buys back in with the next hand
			bool                       adds{ false };    // she puts more caps before her with the next hand
			bool                       brought{ false };  // she has just done one of the two: they are hers, though they aren't seen on the table yet. Until the hand begins
			bool                       short_{ false };  // too few to play: waits for somebody to sit down
			int                        first{ 0 };  // who sat down when it began
		};
		State g;
		int   g_left{ 0 };  // what the player had when the last game went off, with that hand's bets

		std::mt19937 g_dice{ 7 };
		float        Between(float a_low, float a_high) { return std::uniform_real_distribution<float>(a_low, a_high)(g_dice); }
		bool         Chance(float a_share) { return Between(0.0f, 1.0f) < a_share; }

		RE::Actor* Who(int a_place) { return a_place >= 0 && a_place < 6 ? Engine::AsActor(g.chair[a_place].who) : nullptr; }

		constexpr float kAskEvery = 5.0f;  // a cash game: how often empty chairs are offered, at most
		constexpr float kComing = 90.0f;   // how long somebody asked to an empty chair may take to sit down

		// somebody plays at this place from now on, looked after here
		void Seat(int a_place, RE::Actor* a_actor, RE::TESObjectREFR* a_table)
		{
			auto& c = g.chair[a_place];
			c = {};
			c.who = Engine::HandleOf(a_actor);
			c.player = a_actor == RE::PlayerCharacter::GetSingleton();
			c.manner = Poker::MannerFor(a_actor->GetFormID());
			c.in = true;
			if (c.player) {
				g.player = a_place;
				return;
			}
			const auto  p = Places::Of(a_place);
			const auto  seat = Places::ToWorld(a_table->GetPosition(), a_table->data.angle.z, p.at);
			const float off = a_actor->GetPosition().GetDistance(seat);
			if (off > 8.0f && !Guests::Stands(a_actor)) {  // pushed aside while sitting down: once in about sixty
				REX::INFO("{} sat {:.0f} beside place {} and is put right", a_actor->GetDisplayFullName(), off, a_place);
				Engine::PutAt(a_actor, seat, a_table->data.angle.z + p.heading);
			}
			People::Sit(a_place, a_actor, c.manner);
		}

		void Gone(RE::Actor* a_actor)
		{
			if (a_actor && g.setup.cash && std::ranges::find(g.gone, a_actor->GetFormID()) == g.gone.end()) {
				g.gone.push_back(a_actor->GetFormID());
			}
		}

		std::string Name(int a_place)
		{
			const auto actor = Who(a_place);
			return actor ? std::format("{} ({})", actor->GetDisplayFullName(), a_place) : std::format("place {}", a_place);
		}

		// everybody but one looks at him; some a little later or not at all
		void AllLook(int a_at, float a_share = 0.8f, People::How a_how = People::How::kGlance)
		{
			for (int i = 0; i < 6; ++i) {
				if (i != a_at && g.chair[i].in && !g.chair[i].player && Chance(Try::rest && a_how == People::How::kGlance ? a_share * 0.6f : a_share)) {
					People::Look(i, Who(a_at), a_how, Try::rest ? Between(0.2f, 1.6f) : 0.0f);
				}
			}
		}

		// whoever pays a blind in the next hand: his look is over by then, and Strong stares at nobody meanwhile (his way back takes three seconds)
		void PayersLookAway()
		{
			const auto in = std::ranges::count_if(g.chair, [](const auto& a_chair) { return a_chair.in; });
			for (int k = 1, found = 0; k <= 6 && found < 3; ++k) {
				const int s = (g.game.Button() + k) % 6;  // the first is the next button, the second and the third pay; with two left both do
				if (g.chair[s].in && (++found > 1 || in == 2)) {
					People::NoStare(s, 8.0f);
				}
			}
		}

		void NobodyLooks()
		{
			for (int i = 0; i < 6; ++i) {
				if (!g.chair[i].player) {
					People::Look(i, nullptr);
				}
			}
		}

		void PutIn(int a_place, int a_amount)
		{
			g.top.Bet(a_place, g.top.Amount(TableTop::Pile::kBank, a_place) - a_amount, g.top.Amount(TableTop::Pile::kBet, a_place) + a_amount, People::Poses(a_place));
		}

		// somebody at the table but this one; -1: nobody
		int Another(int a_but)
		{
			std::vector<int> can;
			for (int i = 0; i < 6; ++i) {
				if (i != a_but && g.chair[i].in && !g.chair[i].player) {
					can.push_back(i);
				}
			}
			return can.empty() ? -1 : can[static_cast<std::size_t>(Between(0.0f, 0.999f) * static_cast<float>(can.size()))];
		}

		void Speak(int a_seat, Voices::Moment a_moment, float a_chance, int a_to = -1, float a_in = 0.0f)
		{
			if (a_seat >= 0 && !g.chair[a_seat].player) {
				Voices::Say(Who(a_seat), a_moment, a_chance, a_to >= 0 ? Who(a_to) : nullptr, a_in);
			}
		}

		// what is said when something happens. Not every time: a table where everybody comments on everything is no poker table
		void Comment(const Event& a_event)
		{
			using M = Voices::Moment;
			const int  seat = a_event.seat;
			const int  blind = std::max(1, g.game.Now().big);
			switch (a_event.type) {
			case Event::kHandStart:
				if (const int one = Another(-1); one >= 0 && Chance(0.4f)) {
					const int other = Another(one);
					Speak(one, M::kTalk, 1.0f, other, 1.0f);
					Speak(other, Chance(0.3f) ? M::kLaugh : M::kTalk, 0.35f, one, 5.5f);
				}
				break;
			case Event::kFold:
				Speak(seat, M::kFold, 0.35f, -1, 0.3f);
				break;
			case Event::kCheck:
				Speak(seat, M::kCall, 0.1f);
				break;
			case Event::kCall:
				Speak(seat, a_event.allIn ? M::kAllIn : M::kCall, a_event.allIn ? 0.9f : 0.3f);
				break;
			case Event::kBet:
			case Event::kRaise:
				Speak(seat, a_event.allIn ? M::kAllIn : M::kRaise, a_event.allIn ? 1.0f : 0.5f);
				if (a_event.allIn) {
					Speak(Another(seat), M::kReact, 0.4f, seat, 3.2f);
				}
				break;
			case Event::kWin: {
				const bool big = a_event.amount >= 10 * blind;
				Speak(seat, M::kWin, big ? 0.85f : 0.3f, -1, 0.5f);
				if (big) {
					for (int i = 0; i < 6; ++i) {  // the one who paid for it
						const auto& c = g.chair[i];
						if (i != seat && c.in && !c.player && c.before > 0 && g.top.Amount(TableTop::Pile::kBank, i) < c.before / 2) {
							Speak(i, M::kLose, 0.7f, seat, 3.4f);
							break;
						}
					}
					Speak(Another(seat), Chance(0.2f) ? M::kLaugh : M::kReact, 0.4f, seat, 4.4f);
				}
				break;
			}
			case Event::kOut:
				Speak(seat, a_event.amount > 0 && (Try::leaves || Chance(0.5f)) ? M::kLeave : M::kLose, 0.9f, -1, 0.4f);  // who comes back later doesn't say goodbye; who gets up does
				break;
			case Event::kGameOver:
				Speak(seat, M::kWin, 1.0f, -1, 0.6f);
				break;
			case Event::kJoin:  // somebody new at the table
				Speak(seat, M::kGreet, 0.9f, g.player, 0.6f);
				break;
			default:
				break;
			}
		}

		std::string Called(int a_place) { return Who(a_place) ? std::string(Who(a_place)->GetDisplayFullName()) : Texts::Say(Id::Somebody); }

		// the camera: for how long this deserves a look at somebody, 0 not at all
		float Look(const Event& a_event)
		{
			const int seat = a_event.seat;
			if (seat < 0 || g.player < 0 || g.chair[seat].player) {
				return 0.0f;
			}
			const int blind = std::max(1, g.game.Now().big);
			switch (a_event.type) {
			case Event::kCall:
				return a_event.allIn ? 3.2f : 0.0f;
			case Event::kBet:
			case Event::kRaise:
				return a_event.allIn ? 3.4f : a_event.to >= 10 * blind && Chance(0.5f) ? 2.6f : 0.0f;  // small ones go by without: with a look at most of them the table is never seen (up to build 31 it was 0.8 and 0.4, but never seen: Cuts::To)
			case Event::kWin:
				return Try::winners ? 0.0f : Chance(a_event.amount >= 10 * blind ? 0.85f : 0.2f) ? 3.2f : 0.0f;
			case Event::kOut:
				return Try::leaves && a_event.amount > 0 ? 6.5f : 3.6f;  // until he is up
			case Event::kGameOver:
				return 5.0f;
			default:
				return 0.0f;
			}
		}

		// Somebody has won: from before him, with a message (Arli, 2026-12-22: "put the camera in front of the winner briefly with enough cam space to show the cards and then a message"). Always when the
		// cards were shown, hers too; when all others folded there is nothing to see, and it is only done for a big one
		void ShowWinner(RE::TESObjectREFR* a_table, const Event& a_event)
		{
			constexpr float kFor = 4.0f;
			const int       seat = a_event.seat;
			if (!Try::winners || g.player < 0 || seat < 0 || !Who(seat) || a_event.to < 0 || (a_event.value == 0 && a_event.amount < 10 * std::max(1, g.game.Now().big))) {
				return;
			}
			const bool me = seat == g.player;
			const auto amount = Texts::Number(a_event.amount);
			g.won.who = me ? Texts::Say(Id::BigYouWin, { { "amount", amount } }) : Texts::Say(Id::BigTheyWin, { { "name", Who(seat)->GetDisplayFullName() }, { "amount", amount } });
			if (a_event.to > 0) {  // shared: one look and one message for all of them, not one after the other (cuts2, 2026-12-22: three of them, eight seconds)
				bool                     hers = false;
				std::vector<std::string> names;  // of the others
				for (int i = 0; i < Poker::kSeats; ++i) {
					if (a_event.to >> i & 1) {
						hers = hers || i == g.player;
						if (i != g.player) {
							names.push_back(Called(i));
						}
					}
				}
				const auto many = names.size() + (hers ? 1 : 0);
				if (many == 2 && hers) {
					g.won.who = Texts::Say(Id::BigYouShare, { { "name", names[0] }, { "amount", amount } });
				} else if (many == 2 && names[0] != names[1]) {
					g.won.who = Texts::Say(Id::BigTheyShare, { { "name", names[0] }, { "other", names[1] }, { "amount", amount } });
				} else {
					constexpr Id kMany[]{ Id::BigTwoShare, Id::BigThreeShare, Id::BigFourShare, Id::BigFiveShare, Id::BigSixShare };
					g.won.who = Texts::Say(kMany[std::clamp<std::size_t>(many, 2, 6) - 2], { { "amount", amount } });
				}
			}
			g.won.with = a_event.value ? Texts::Hand(a_event.value, Texts::As::kWin) : "";
			g.won.seen = (!me || People::Here(seat)) && Cuts::Winner(a_table, Who(seat), seat, g.player, kFor / g.speed);
			REX::INFO("{}: {}", g.won.who, g.won.seen ? "seen from before the winner" : "the message only");
			g.wonFor = kFor / g.speed;
			Signs::Hide(g.won.seen);
			g.wait = std::max(g.wait, kFor);
		}

		// the near edge of the two cards comes up and goes down again
		// With Try::hands a hand does it, and the cards go with it (tools\anim\moves.py, LIFT): they wait until the hand is seen to come
		float LiftBegins() { return Try::hands ? 0.6f : 0.5f; }
		constexpr float kBringTakes = 2.4f, kBringLies = 0.74f;  // tools\anim\rest.py, bring(): from a hand that lies near
		constexpr float kLayHolds = 0.35f;  // tools\anim\rest.py, LAY_HOLDS: the cards laid down early stay up so long, then go down with the hand
		float LiftEnds() { return LiftBegins() + g.peekFor; }

		void Lift(int a_place, float a_seconds)
		{
			if (Try::hands) {
				if (g.peek <= 0.0f && !People::Does(a_place, People::Pose::kPeek) && (g.late += a_seconds) < 2.0f) {
					return;
				}
				const auto smooth = [](float a_t) { const float t = std::clamp(a_t, 0.0f, 1.0f); return t * t * (3.0f - 2.0f * t); };
				g.peek += a_seconds;
				g.top.Peek(a_place, std::min(smooth((g.peek - LiftBegins()) / 0.35f), smooth((LiftEnds() - g.peek) / 0.3f)));
				return;
			}
			g.peek += a_seconds;
			const float in = std::clamp((g.peek - 0.5f) / 0.35f, 0.0f, 1.0f), out = std::clamp((0.5f + g.peekFor - g.peek) / 0.3f, 0.0f, 1.0f);
			g.top.Peek(a_place, std::min(in, out));
		}

		// Her own cards, up for as long as she holds the button (tools\anim\rest.py, Look and Lower: the same numbers), on her own time: others may be at it meanwhile
		using Stage = State::Own::Stage;
		// Since build 26 (Arli, 2026-12-21: "it waits on the animation to play but players at first might think the button doesn't work"): the view changes with the button and the cards come up at once,
		// on their own time. The hand comes to them when it is free, about half a second later; until it is there her body isn't drawn in that view, or an arm on its way passes right before the camera
		// Since build 42 the view cuts into the lift (Arli, 2026-12-25: "we catch the middle of the lifting cards animation instead of showing them already lifted"): Look stands still at kLiftFrom of the lift's time while the
		// game blends over to it, then lifts them in kLiftTakes (tools\anim\moves.py, looked: LOOK_WAITS is People's kFades, LOOK_FROM, LOOK_RISES)
		constexpr float kLiftFrom = 0.4f, kLiftTakes = 0.35f;
		constexpr float kLookUp = 0.26f, kLookDown = 0.26f, kLookMost = 12.0f, kReads = 0.15f, kLowers = 0.35f + 1.65f, kLookLight = 0.45f;

		bool MayLook() { return g.player >= 0 && g.acts != g.player && g.chair[g.player].in && !g.folded && !g.over && !g.next && g.mine[0] != Poker::kNoCard && g.mine[1] != Poker::kNoCard && g.top.Lies(g.player); }

		void OwnLook(float a_seconds)
		{
			auto& o = g.own;
			if (!Try::looksAt || g.player < 0) {
				return;
			}
			const auto smooth = [](float a_t) { const float t = std::clamp(a_t, 0.0f, 1.0f); return t * t * (3.0f - 2.0f * t); };
			const auto lift = [&](float a_amount) {
				g.top.Peek(g.player, a_amount);
				g.top.Light(g.player, a_amount * Try::handLight);
			};
			if (o.held != Cuts::Held::kCards) {
				o.enough = false;
			}
			const bool wants = MayLook() && !o.enough && o.held == Cuts::Held::kCards;
			const auto up = [&] {
				// the hand comes to where her body holds it, and a woman who has sat down is 0.7 further back than a man: her middle finger came through the card (Arli, build 25; look6f, look6m)
				if (const auto player = RE::PlayerCharacter::GetSingleton()) {
					const auto seat = Places::Of(g.player);
					const auto off = player->GetPosition() - Places::ToWorld(g.at, g.turn, seat.at), ahead = Places::ToWorld({}, g.turn, { std::sin(seat.heading), std::cos(seat.heading), 0.0f });
					const float is = off.x * ahead.x + off.y * ahead.y;
					g.top.HeldAt(Try::handSits && std::abs(is) < 4.0f ? is : 0.0f);
					REX::INFO("her body sits {:.2f} ahead of her place", is);
				}
				o.stage = Stage::kUp;
				o.time = 0.0f;
				o.from = g.top.Peeked(g.player);
				o.hand = 0.0f;
				o.jumps = Try::jumps && People::Jump(g.player, People::Pose::kLook);
				o.with = o.rises = false;
				o.ready = !o.jumps;
				o.asked = o.jumps || People::Does(g.player, People::Pose::kLower) && People::Instead(g.player, People::Pose::kLook);  // she wants to see them again while the hand still lays them down
				g.chair[g.player].peeked = true;
			};
			const auto down = [&](bool a_byHand) {
				o.stage = Stage::kDown;
				o.time = 0.0f;
				o.from = g.top.Peeked(g.player);
				o.byHand = a_byHand;
			};
			o.time += a_seconds;
			switch (o.stage) {
			case Stage::kNo:
				if (wants) {
					up();
				}
				break;
			case Stage::kUp: {
				if (o.jumps && !o.close && wants) {  // the camera is there with the next picture (Engine::CameraTo), and so is what her body is told now (look9); her cards move at once and lie still until then
					break;
				}
				if (std::exchange(o.jumps, false)) {
					o.ready = true;
					if (o.close) {  // otherwise she has let go before the view changed: they come up where they lie, and go down again
						o.hand = 1.0f;
						o.from = 1.0f;
						o.with = true;
						o.rises = Try::risesInView;
						REX::INFO("her hand and her cards are {} with the view, {:.3f} s after the button", o.rises ? "coming up" : "up", o.time);
						o.time = o.rises ? 0.0f : o.time;
					}
				}
				lift(o.rises ? smooth(kLiftFrom + (1.0f - kLiftFrom) * std::min(1.0f, o.time / kLiftTakes)) : o.from + (1.0f - o.from) * smooth(o.time / kLookUp));
				if (const float whole = o.rises ? kLiftTakes : kLookUp; o.time >= whole && o.time - a_seconds < whole) {
					REX::INFO("her cards are up, {:.2f} s after the button", o.time);
				}
				if (o.time > kLookMost) {
					o.enough = true;
				}
				if (wants && !o.asked && People::Poses(g.player) && !People::Acts(g.player)) {  // what the hand is at, a bet or a check, is done first (cards4, 23:00: the caps went on without it)
					People::Do(g.player, People::Pose::kLook);
					o.asked = true;
				}
				const bool there = o.asked && People::Does(g.player, People::Pose::kLook);
				if (there) {
					if (o.hand <= 0.0f) {
						REX::INFO("her hand is on its way to them, {:.2f} s after the button", o.time);
					}
					// the hand was busy when the view changed and the cards are up by themselves: it is with them at once, nobody sees the way. Not in the picture in which the gesture begins: nothing of it runs yet that could be
					// sent ahead, and the hand came through the cards (look13, 2026-12-25)
					if (const bool runs = o.hand > 0.0f; runs && !o.with && o.time >= kLookUp && People::Arrive(g.player, kLiftTakes)) {
						o.with = true;
						REX::INFO("her hand is with them, {:.2f} s after the button", o.time);
					}
					o.hand += a_seconds;
				}
				if (o.hand > 0.0f && !there) {  // something has taken the hand away
					REX::INFO("her look at her cards was broken off");
					o.enough = true;
					down(false);
				} else if (o.time > kLookUp && !wants) {
					if (o.asked && !there) {
						People::Unask(g.player, People::Pose::kLook);  // or the hand comes up later, without the cards (whole7, 22:53)
					}
					down(there && People::Instead(g.player, People::Pose::kLower));
				}
				break;
			}
			case Stage::kDown:
				// laid down by the hand they are up first: Lower begins with them up, and she may have let go while they still came
				lift((o.byHand ? o.from + (1.0f - o.from) * smooth(o.time / kLayHolds) : o.from) * (1.0f - smooth(o.byHand ? (o.time - kLayHolds) / 0.3f : o.time / kLookDown)));
				if (wants) {
					up();
				} else if (o.time > (o.byHand ? kLowers : kLookDown)) {
					lift(0.0f);
					o.stage = Stage::kNo;
				}
				break;
			}
		}

		// what isn't shown while her cards are up: her hand is needed for it, or they go
		bool WaitsForCards(const Event& a_event)
		{
			switch (a_event.type) {
			case Event::kWin: case Event::kOut: case Event::kBack: case Event::kJoin: case Event::kHandEnd: case Event::kHandStart: case Event::kGameOver:
				return true;
			case Event::kTurn: case Event::kHoleCard:
				return false;
			default:
				return a_event.seat == g.player;
			}
		}

		void React(const Event& a_event)
		{
			const int seat = a_event.seat;
			const bool someone = seat >= 0 && (!g.chair[seat].player || People::Here(seat));  // she too, when she is seen from outside
			switch (a_event.type) {
			case Event::kFold:
				if (someone && Try::hands) {
					People::Do(seat, People::Pose::kFold, Chance(0.35f) ? (Chance(0.5f) ? People::Pose::kHeadInHand : People::Pose::kHandsOut) : People::Pose::kNone);
				} else if (someone && Chance(0.35f)) {
					People::Do(seat, Chance(0.5f) ? People::Pose::kRubFace : People::Pose::kSpread, Chance(0.5f) ? People::Pose::kHeadInHand : People::Pose::kHandsOut);
				}
				break;
			case Event::kMuck:
			case Event::kShow:
				if (someone && Try::hands) {
					People::Do(seat, a_event.type == Event::kShow ? People::Pose::kShow : People::Pose::kFold);
					if (const int other = Another(seat); Try::rest && a_event.type == Event::kShow && other >= 0) {
						People::Look(seat, Who(other), People::How::kGlance, Between(0.9f, 1.4f));
					}
				}
				break;
			case Event::kCheck:
				if (someone && Try::tap > 0) {
					People::Tap(seat, Try::tap);
					g.top.Taps(seat, (Try::robotsSit && Guests::Stands(Who(seat))) || Mutants::Is(Who(seat)));  // his fist lands when their hands do
				}
				break;
			case Event::kPostSmall:
			case Event::kPostBig:
				if (someone && Try::push && Try::rest) {  // caps don't go by themselves
					People::Do(seat, People::Pose::kPush);
				}
				break;
			case Event::kBet:
			case Event::kRaise:
			case Event::kCall:
				if (someone) {
					People::Do(seat, Try::push ? People::Pose::kPush : a_event.allIn ? People::Pose::kSpread : People::Pose::kHandsOnTable, a_event.allIn ? People::Pose::kHandsOut : People::Pose::kNone);
					if (const int other = Another(seat); Try::rest && other >= 0 && Chance(0.5f)) {  // and sees how they take it
						People::Look(seat, Who(other), People::How::kGlance, Between(1.0f, 1.8f));
					}
				}
				if (a_event.allIn || a_event.type != Event::kCall) {
					AllLook(seat, 0.8f, a_event.allIn ? People::How::kTurn : People::How::kGlance);
				}
				break;
			case Event::kWin: {
				const int blind = std::max(1, g.game.Now().big);
				if (someone && a_event.amount >= 6 * blind) {
					People::Do(seat, a_event.amount >= 25 * blind || Chance(0.25f) ? (Try::rest && Chance(0.5f) ? People::Pose::kNod : People::Pose::kCheer) : People::Pose::kClap, People::Pose::kArmsUp);
				}
				for (int i = 0; i < 6; ++i) {  // whoever lost a good part of his chips
					const auto& c = g.chair[i];
					if (i != seat && c.in && !c.player && c.before > 0 && g.top.Amount(TableTop::Pile::kBank, i) < c.before / 2 && !People::Busy(i)) {
						People::Do(i, Chance(0.6f) ? People::Pose::kFacePalm : People::Pose::kBoo, People::Pose::kSlumped);
					}
				}
				PayersLookAway();
				AllLook(seat, 0.6f, People::How::kTurn);
				break;
			}
			case Event::kOut:
				if (someone && a_event.amount == 0) {
					People::Do(seat, Chance(0.6f) ? People::Pose::kFacePalm : People::Pose::kBoo, People::Pose::kSlumped);  // for a few hands only: the head doesn't go down on the arms
				} else if (someone && Try::leaves && !g.chair[seat].player) {
					People::Do(seat, Chance(0.6f) ? People::Pose::kFacePalm : People::Pose::kBoo, People::Pose::kSlumped);  // and gets up after it
				} else if (someone) {
					People::Settle(seat, People::Pose::kDespair);
				}
				AllLook(seat, 0.9f, People::How::kTurn);
				break;
			case Event::kBack:
			case Event::kJoin:
			case Event::kAdd:
				if (someone && Try::rest && People::Poses(seat)) {
					People::Do(seat, People::Pose::kBring, People::Pose::kArmsUp);
				} else if (someone && Try::robotsSit && Guests::Stands(Who(seat))) {
					People::Tap(seat, 1);  // the only thing a robot does with its hand on the table
				} else if (someone && Mutants::Is(Who(seat))) {
					People::Do(seat, People::Pose::kPush);
				}
				break;
			case Event::kGameOver:
				if (someone) {
					People::Do(seat, (Try::rest && Chance(0.5f) ? People::Pose::kNod : People::Pose::kCheer), People::Pose::kArmsUp);
				}
				break;
			default:
				break;
			}
		}

		// what the strip says about it; nothing for what doesn't need words
		std::string Words(const Event& a_event)
		{
			if (a_event.seat >= 0 && !g.chair[a_event.seat].in) {
				return {};  // has left; the rules still fold his hand for him
			}
			const bool me = a_event.seat == g.player;
			const auto who = a_event.seat >= 0 ? Called(a_event.seat) : std::string{};
			const auto say = [&](Id a_you, Id a_they, int a_amount = 0) {
				return Texts::Say(me ? a_you : a_they, { { "name", who }, { "amount", std::to_string(a_amount) }, { "hand", a_event.value ? Texts::Hand(a_event.value, Texts::As::kSays) : "" } });
			};
			switch (a_event.type) {
			case Event::kHandStart:
				return Texts::Say(Id::HandBegins, { { "number", std::to_string(a_event.amount) }, { "small", std::to_string(g.game.Now().small) }, { "big", std::to_string(g.game.Now().big) } });
			case Event::kFold:
				return say(Id::YouFold, Id::TheyFold);
			case Event::kCheck:
				return say(Id::YouCheck, Id::TheyCheck);
			case Event::kCall:
				return a_event.allIn ? say(Id::YouCallAllIn, Id::TheyCallAllIn) : say(Id::YouCall, Id::TheyCall);
			case Event::kBet:
				return a_event.allIn ? say(Id::YouAllIn, Id::TheyAllIn, a_event.to) : say(Id::YouBet, Id::TheyBet, a_event.to);
			case Event::kRaise:
				return a_event.allIn ? say(Id::YouAllIn, Id::TheyAllIn, a_event.to) : say(Id::YouRaise, Id::TheyRaise, a_event.to);
			case Event::kShow:
				return a_event.value ? say(Id::YouHave, Id::TheyHave) : say(Id::YouShow, Id::TheyShow);
			case Event::kWin:
				return a_event.value ? say(Id::YouWinWith, Id::TheyWinWith, a_event.amount) : say(Id::YouWin, Id::TheyWin, a_event.amount);
			case Event::kOut:
				return say(Id::YouOut, a_event.amount > 0 ? Id::TheyOut : Id::TheyBroke);
			case Event::kBack:
				return say(Id::YouBuyBack, Id::TheyBuyBack);
			case Event::kJoin:
				return say(Id::YouBuyBack, Id::TheySitDown);
			case Event::kAdd:
				return say(Id::YouAdd, Id::TheyAdd, a_event.amount);
			default:
				return {};
			}
		}

		// shows one event and says how long it takes
		float Happens(const Event& a_event)
		{
			const int seat = a_event.seat;
			auto&     top = g.top;
			const float reach = Try::hands && seat >= 0 && People::Poses(seat) ? 0.6f : 0.0f;  // until the hand has the cards
			Signs::Saw(a_event);
			if (a_event.type != Event::kHoleCard) {
				REX::INFO("hand {}: {}{}{}{}{}{}", g.game.Hand(), seat >= 0 ? Name(seat) + " " : "", Poker::EventName(a_event.type), a_event.card != Poker::kNoCard ? " " + Poker::CardName(a_event.card) : "",
					a_event.amount ? std::format(" {}", a_event.amount) : "", a_event.to && a_event.type != Event::kWin ? std::format(" to {}", a_event.to) : "", a_event.value ? " " + Poker::HandName(a_event.value) : "");
			}
			if (auto words = Words(a_event); !words.empty()) {
				g.line = std::move(words);
			}
			React(a_event);
			Comment(a_event);
			switch (a_event.type) {
			case Event::kHandStart: {
				g.mine = { Poker::kNoCard, Poker::kNoCard };
				g.folded = false;
				g.decided = false;
				g.board.clear();
				top.Gather();
				top.Chips(TableTop::Pile::kPot, 0, 0);
				g.brought = false;
				for (int i = 0; i < 6; ++i) {
					auto& c = g.chair[i];
					c.peeked = false;
					c.before = g.game.At(i).atStart;
					c.in = c.in && (c.before > 0 || c.sits);
					if (c.in && c.sits) {
						Signs::SitsOut(i);
					}
					top.Chips(TableTop::Pile::kBank, i, c.before);
					top.Chips(TableTop::Pile::kBet, i, 0);
				}
				top.Button(seat);
				NobodyLooks();
				return 1.5f;
			}
			case Event::kPostSmall:
			case Event::kPostBig:
				PutIn(seat, a_event.amount);
				g.pushes = a_event.type == Event::kPostBig ? seat : -1;
				return 0.45f;
			case Event::kHoleCard:
				if (Try::decoys && seat != g.player) {
					top.Deal(seat, a_event.index, a_event.card, 0.0f, a_event.decoy);
					REX::INFO("hand {}: {} is dealt {}; {} lies there until it is shown", g.game.Hand(), Name(seat), Poker::CardName(a_event.card), Try::blurred ? "a blurred card"s : std::string(Poker::CardName(a_event.decoy)));
				} else {
					top.Deal(seat, a_event.index, a_event.card);
				}
				if (seat == g.player) {
					g.mine[a_event.index] = a_event.card;
				}
				return 0.2f;
			case Event::kFold:
				top.Fold(seat, reach);
				g.folded = g.folded || seat == g.player;
				return 0.9f + reach;
			case Event::kCheck:
				return 0.8f;
			case Event::kCall:
			case Event::kBet:
			case Event::kRaise:
				PutIn(seat, a_event.amount);
				g.pushes = seat;
				return a_event.allIn ? 1.9f : 1.1f;
			case Event::kGiveBack:
				PutIn(seat, -a_event.amount);
				return 0.6f;
			case Event::kCollect: {
				std::array<int, 6> bets{};
				for (int i = 0; i < 6; ++i) {
					bets[i] = top.Amount(TableTop::Pile::kBet, i);
				}
				top.Collect(bets, a_event.amount);
				NobodyLooks();
				return 0.9f;
			}
			case Event::kBoard:
				top.Board(a_event.index, a_event.card);
				g.board.push_back(a_event.card);
				return a_event.index < 2 ? 0.35f : 1.1f;
			case Event::kShow:
				top.Show(seat, reach);
				return 1.4f + reach;
			case Event::kMuck:
				top.Fold(seat, reach);
				return 0.8f + reach;
			case Event::kWin:
				g.decided = true;
				top.Win(seat, top.Amount(TableTop::Pile::kPot, 0) - a_event.amount, top.Amount(TableTop::Pile::kBank, seat) + a_event.amount, a_event.amount);
				return 2.8f;
			case Event::kBack:  // the caps come with the hand: Update
			case Event::kJoin:  // sits down at an empty place, or she buys back in (a cash game): the same
			case Event::kAdd:   // puts more to what he has
				g.chair[seat].sits = false;
				g.chair[seat].buys = 0.001f;
				g.chair[seat].with = a_event.type == Event::kAdd ? a_event.to : a_event.amount;
				return 1.0f;
			case Event::kOut:
				if (a_event.amount == 0) {
					g.chair[seat].sits = true;
					return 2.5f;
				}
				g.chair[seat].in = g.chair[seat].sits = false;
				if (seat == g.player) {
					g.result = a_event.amount;
				} else if (Try::leaves) {
					g.chair[seat].goes = 3.4f;  // Update
				}
				return 2.5f;
			case Event::kHandEnd:
				g.decided = true;
				return 1.0f;
			case Event::kGameOver:
				g.over = true;
				if (seat == g.player) {
					g.result = 1;
				}
				return 6.0f;
			default:
				return 0.3f;
			}
		}

		void BeginTurn(int a_seat)
		{
			Signs::Turn(a_seat, g.player);
			auto& c = g.chair[a_seat];
			if (c.player) {
				g.think = Think::kPlayer;
				g.hers = 0.0f;
				g.called = 0;
				g.peek = 99.0f;
				if (Try::looksAt && Try::hands) {
					c.peeked = true;  // she looks when Arli holds the button: by herself too, she was still laying them down when it was pressed (cards1, 22:30)
				} else if (People::Here(a_seat) && !c.peeked) {  // seen from outside she lifts her cards like the others
					c.peeked = true;
					g.peek = 0.0f;
					g.peekFor = 1.8f;
					g.late = 0.0f;
					Try::hands ? People::Do(a_seat, People::Pose::kPeek, People::Pose::kArms) : People::Settle(a_seat, People::Pose::kArms, true);
				}
				Cuts::End();
				AllLook(a_seat, 0.7f);
				return;
			}
			g.decision = Poker::Decide(g.game, Poker::MannerOf(c.manner), g.random, Try::calm, Try::shovers);
			const bool look = People::Poses(a_seat) && (!c.peeked || (g.game.BoardCount() >= 3 && Chance(0.16f)));
			c.peeked = true;
			if (look) {
				g.think = Think::kPeek;
				g.peek = 0.0f;
				g.peekFor = Try::hands ? 1.8f : Between(1.5f, 2.4f);
				g.late = 0.0f;
				People::Look(a_seat, nullptr);
				Try::hands ? People::Do(a_seat, People::Pose::kPeek, People::Pose::kArms) : People::Settle(a_seat, People::Pose::kArms, true);  // bent over the cards, a hand on each side of them
			} else {
				g.think = Think::kWeigh;
				g.wait = std::max(g.decision.think, People::StaresFor(a_seat) + 0.3f);  // Strong looks somebody down first, then he bets
				People::HisTurn(a_seat);
			}
			AllLook(a_seat, 0.5f);
			if (g.decision.think > 2.5f) {
				Speak(a_seat, Voices::Moment::kHmm, 0.2f, -1, 1.0f);
			}
		}
	}

	bool               On() { return g.on; }
	bool               Over() { return g.on && g.over; }
	int                PlayerPlace() { return g.on ? g.player : -1; }
	bool               PlayersTurn() { return g.on && g.think == Think::kPlayer; }
	const Poker::Game& Rules() { return g.game; }
	RE::TESObjectREFR* Table() { return g.on ? g.table.get().get() : nullptr; }
	RE::Actor*         At(int a_place) { return g.on ? Who(a_place) : nullptr; }

	std::array<Poker::Card, 2> PlayerCards() { return g.mine; }
	bool                       PlayerFolded() { return g.folded; }
	std::vector<Poker::Card>   Board() { return g.on ? g.board : std::vector<Poker::Card>{}; }
	int                        PlayerResult() { return g.on ? g.result : 0; }
	Won                        Winner() { return g.on ? g.won : Won{}; }
	const std::string&         Line() { return g.line; }
	int                        ShownChips(int a_place) { return g.top.Amount(TableTop::Pile::kBank, a_place); }

	void ShowBet(int a_place, int a_amount)
	{
		if (g.on && a_place >= 0 && a_place < Poker::kSeats && g.chair[a_place].in) {
			People::Do(a_place, People::Pose::kPush);
			PutIn(a_place, a_amount);
		}
	}

	void ShowPile(int a_pile, int a_place, int a_amount)
	{
		if (g.on && a_pile >= 0 && a_pile <= 2 && a_place >= 0 && a_place < Poker::kSeats) {
			g.top.Chips(static_cast<TableTop::Pile>(a_pile), a_place, std::max(0, a_amount));
		}
	}

	bool Pushed(int a_place, RE::NiPoint3& a_at, int& a_size)
	{
		const auto at = g.top.Pushed(a_place, a_size);
		a_at = at.value_or(RE::NiPoint3{});
		a_size = at ? a_size : 0;
		return g.on && g.top.Pushing(a_place);
	}

	int ShownPot()
	{
		int sum = g.top.Amount(TableTop::Pile::kPot, 0);
		for (int i = 0; i < 6; ++i) {
			sum += g.top.Amount(TableTop::Pile::kBet, i);
		}
		return sum;
	}

	float CardsHeldAt() { return g.top.HeldAt(); }
	int Peeking() { return g.on && g.think == Think::kPeek ? g.game.Turn() : -1; }

	float Speed(float a_factor)
	{
		if (a_factor > 0.0f) {
			g.speed = a_factor;
		}
		return g.speed;
	}

	bool Start(RE::TESObjectREFR* a_table, const Setup& a_setup, const Kept* a_goOn)
	{
		if (g.on) {
			Stop("another game begins");
		}
		Signs::Clear();
		Glow::Off();
		const float speed = g.speed;
		g = {};
		g.speed = speed;
		g.setup = a_setup;
		g.setup.cash = a_goOn ? a_goOn->cash : a_setup.cash;
		g.gone = a_goOn ? a_goOn->gone : std::vector<std::uint32_t>{};
		g.table = Engine::HandleOf(a_table);
		g.at = a_table->GetPosition();
		g.turn = a_table->data.angle.z;
		const int startChips = a_goOn ? a_goOn->state.startChips : a_setup.startChips;
		if (g.setup.cash && startChips != Setup{}.startChips) {
			g.top.Real(startChips, Poker::CashRules(startChips).step);
		}
		if (!g.top.Take(a_table)) {
			return false;
		}
		std::array<bool, Poker::kSeats> who{};
		const auto                      me = RE::PlayerCharacter::GetSingleton();
		int                             count = 0;
		const auto                      add = [&](RE::Actor* a_actor) {
            const int place = Guests::PlaceOf(a_actor, a_table);
            if (a_goOn && place >= 0 && place < 6 && (a_actor == me ? a_goOn->player != place : a_goOn->who[place] != a_actor->GetFormID())) {
                return;  // not who sat there
            }
            if (!a_actor || place < 0 || place >= 6 || who[place]) {
                return;
            }
            who[place] = true;
            ++count;
            Seat(place, a_actor, a_table);
		};
		const auto quest = Forms::Find<RE::TESQuest>(Forms::kQuest);
		add(me);
		for (std::uint32_t slot = 1; slot <= 6; ++slot) {
			add(Engine::InSlot(quest, slot));
		}
		if (count < 2) {
			REX::INFO("no game: {} at the table", count);
			People::Reset();
			g = {};
			g.speed = speed;
			return false;
		}
		g.random.state = std::random_device{}() ^ (static_cast<std::uint64_t>(std::random_device{}()) << 32);
		g_dice.seed(std::random_device{}());
		g.top.FacePlace(g.player >= 0 ? g.player : 0);
		g.top.Clear();
		Poker::Backs backs;
		for (int i = 0; i < 6; ++i) {
			backs.left[i] = static_cast<std::int8_t>(who[i] && i != g.player ? a_setup.backs : 0);
		}
		g.game.Start(who, { .startChips = startChips, .handsPerLevel = a_setup.handsPerLevel, .backAtOnce = Try::backAtOnce, .cash = g.setup.cash }, g.random.Next(), backs);
		if (a_goOn) {
			g.game.Restore(a_goOn->state, a_goOn->backs);
			for (int i = 0; i < 6; ++i) {
				g.chair[i].sits = g.game.SitsOut(i);
				if (!a_goOn->Plays(i)) {
					g.chair[i].in = false;  // was out already
				} else if (!who[i]) {
					g.game.Leave(i);  // isn't here any more
				}
			}
		}
		for (int i = 0; i < 6; ++i) {
			g.top.Chips(TableTop::Pile::kBank, i, g.game.At(i).in ? g.game.At(i).chips : 0);
		}
		g.first = a_goOn && a_goOn->first > 0 ? a_goOn->first : g.game.Entrants();
		g.on = true;
		for (std::uint32_t slot = 1; slot <= 6; ++slot) {  // who hasn't come by now is let go, or he takes a place in the middle of the game
			if (const auto late = Engine::InSlot(quest, slot); late && PlaceOf(late) < 0) {
				REX::INFO("{} hasn't come in time and is let go", late->GetDisplayFullName());
				Guests::LetGo(late);
			}
		}
		g.wait = 2.5f;
		for (int i = 0; i < 6; ++i) {
			if (g.chair[i].in) {
				REX::INFO("at the table: {}, {}", Name(i), g.chair[i].player ? "the player" : Poker::MannerOf(g.chair[i].manner).name);
			}
		}
		if (g.setup.cash) {
			REX::INFO("a cash game: a stack is {}{}, blinds {} and {}, steps of {}; empty chairs are offered, she may buy back in ({} have left it before)", startChips, Real() ? " real caps" : " chips", g.game.Now().small, g.game.Now().big,
				g.game.Step(), g.gone.size());
		}
		if (!a_goOn) {
			const int one = Another(-1);
			Speak(one, Voices::Moment::kGreet, 0.9f, g.player, 0.8f);
			Speak(Another(one), Voices::Moment::kGreet, 0.5f, one, 4.0f);
		}
		return true;
	}

	Kept Keep()
	{
		Kept k;
		if (g.on && !g.over) {
			const auto table = g.table.get().get();
			k.state = g.game.Saved();
			k.backs = g.game.SavedBacks();
			k.table = table ? table->GetFormID() : 0;
			k.player = g.player;
			k.cash = g.setup.cash;
			k.first = g.first;
			k.gone = g.gone;
			for (int i = 0; i < 6; ++i) {
				const auto actor = Who(i);
				k.who[i] = actor ? actor->GetFormID() : 0;
			}
		}
		return k;
	}

	void Forget()
	{
		const float speed = g.speed;
		g = {};
		Signs::Clear();
		Glow::Off();
		g.speed = speed;
		People::Forget();
		Cuts::Forget();
		Engine::DrawBody(true);
		Voices::Forget();
	}

	// People who are no longer at the table: dead, called away, stood up by something. A moment's grace, the game itself moves them now and then
	bool LookRound(RE::TESObjectREFR* a_table, float a_seconds)
	{
		int left = 0;
		for (int i = 0; i < 6; ++i) {
			auto& c = g.chair[i];
			if (!c.in) {
				continue;
			}
			const auto actor = Who(i);
			if (actor && actor->IsInCombat() && !actor->IsDead(true)) {
				Stop("a fight");
				return false;
			}
			++left;
			if (c.player) {
				continue;  // Play sees to her
			}
			const bool here = actor && static_cast<int>(actor->lifeState) == 0 && (Guests::Stands(actor) ? Guests::PlaceOf(actor, a_table) == i : Engine::FurnitureOf(actor) == a_table);
			c.gone = here ? 0.0f : c.gone + a_seconds;
			if (c.gone > 2.5f || (actor && actor->IsDead(true))) {
				REX::INFO("{} has left the table", Name(i));
				g.line = Texts::Say(Id::TheyLeave, { { "name", Called(i) } });
				g.game.Leave(i);
				People::Drop(i);
				Guests::LetGo(actor);
				Gone(actor);
				c.in = c.sits = false;
				c.buys = 0.0f;
				c.who = {};
				--left;
				if (g.think != Think::kNo && g.think != Think::kPlayer && g.game.Turn() == i) {
					g.top.Peek(i, 0.0f);
					g.think = Think::kNo;
					g.wait = 0.0f;
				}
			}
		}
		return left > 0;
	}

	int PlayerChips(bool a_withBets)
	{
		if (!g.on) {
			return g_left;
		}
		if (g.player < 0) {
			return 0;
		}
		const int now = g.game.At(g.player).chips;
		return g.decided || g.brought ? now : a_withBets ? g.chair[g.player].before : std::min(now, ShownChips(g.player));  // the rules are ahead: what they already know must not be told by it
	}

	void Stop(const char* a_why)
	{
		if (!g.on) {
			return;
		}
		g_left = PlayerChips(true);
		REX::INFO("the game ends: {}", a_why);
		Signs::Clear();
		Glow::Off();
		Cuts::Hold(Cuts::Held::kNo);
		Engine::DrawBody(true);
		if (g.player >= 0) {
			g.top.Light(g.player, 0.0f);
			g.top.LightBoard(0.0f);
		}
		if (g.top.Has(g.table.get().get())) {
			g.top.AtRest();
		}
		People::Reset();
		Cuts::End();
		Voices::Forget();
		const float speed = g.speed;
		g = {};
		g.speed = speed;
	}

	int PlaceOf(RE::Actor* a_actor)
	{
		for (int i = 0; g.on && a_actor && i < 6; ++i) {
			if (g.chair[i].in && Who(i) == a_actor) {
				return i;
			}
		}
		return -1;
	}

	void ShowCards(int a_place)
	{
		if (const int place = a_place < 0 ? g.player : a_place; place >= 0 && place < Poker::kSeats && g.chair[place].in) {
			Event event{};
			event.type = Event::kShow;
			event.seat = place;
			Happens(event);
		}
	}

	void TryWinner(int a_place, int a_sharers)
	{
		if (g.on && a_place >= 0 && a_place < Poker::kSeats && g.chair[a_place].in) {
			ShowCards(a_place);
			constexpr std::array<Poker::Card, 5> aces{ 12, 25, 38, 15, 11 };
			Event event{};
			event.type = Event::kWin;
			event.seat = static_cast<std::int8_t>(a_place);
			event.amount = 340;
			event.value = Poker::Evaluate(aces.data(), 5);
			event.to = static_cast<decltype(event.to)>(a_sharers);
			Cuts::End();
			Signs::Saw(event);
			ShowWinner(g.table.get().get(), event);
		}
	}

	void LooksAt(Cuts::Held a_what)
	{
		g.own.held = a_what;
	}

	void LightCards(float a_amount)
	{
		if (g.player >= 0) {
			g.top.Light(g.player, a_amount);
		}
	}

	bool Choose(Move a_move, int a_to)
	{
		const int turn = g.on ? g.game.Turn() : -1;
		if (!PlayersTurn() || !g.game.Act(a_move, a_to)) {
			return false;
		}
		g.laying = false;
		if (!Try::hands && turn >= 0 && g.peek < LiftEnds()) {  // she has made up her mind with the cards still in her hand
			g.top.Peek(turn, 0.0f);
		} else if (Try::hands && turn >= 0 && g.peek >= LiftBegins() + 0.2f && g.peek < LiftEnds() - 0.3f && People::Does(turn, People::Pose::kPeek)) {
			g.laying = People::Instead(turn, People::Pose::kLay);  // the same with the hand: she lays them down, and the head comes up slowly instead of the game's half second (round 5)
		}
		if (g.own.stage != Stage::kNo) {
			g.own.held = Cuts::Held::kNo;  // they go down now, and what she decided comes after it
		}
		g.think = Think::kNo;
		g.wait = 0.0f;
		g.acts = turn;
		g.late = 0.0f;
		return true;
	}

	void PlayerBuysBack()
	{
		if (g.on && g.setup.cash && g.player >= 0 && g.result > 0) {
			g.rejoin = true;
		}
	}

	bool Cash() { return g.on && g.setup.cash; }
	bool Real() { return g.setup.cash && g.game.RulesNow().startChips != Setup{}.startChips; }
	int  PlayerRoom()
	{
		if (!g.on || !Real() || g.player < 0 || g.result != 0) {
			return 0;
		}
		const int has = g.game.At(g.player).folded ? g.game.At(g.player).chips : PlayerChips(true);  // once she has folded, what she has bet is gone
		return std::max(0, g.game.RulesNow().startChips - has) / g.game.Step() * g.game.Step();
	}
	void PlayerAdds(bool a_on) { g.adds = a_on && g.on; }
	bool PlayerAdding() { return g.on && g.adds; }
	int  FirstEntrants() { return g.on ? g.first : 0; }

	namespace
	{
		// a cash game: those asked to an empty chair who don't get there in time are let go and asked no more
		void Arrivals(RE::TESObjectREFR* a_table, float a_seconds)
		{
			g.asked += a_seconds;
			std::erase_if(g.coming, [&](State::Coming& a_coming) {
				const auto actor = Engine::AsActor(a_coming.who);
				if (!actor || actor->IsDead(true) || !Guests::IsCalled(actor)) {  // something else took him away
					Gone(actor);
					return true;
				}
				if (Guests::PlaceOf(actor, a_table) >= 0 || (a_coming.for_ += a_seconds) < kComing) {
					return false;  // sits and waits for the next hand, or is on his way
				}
				REX::INFO("{} hasn't come to the empty chair in time and is let go", actor->GetDisplayFullName());
				Guests::LetGo(actor);
				Gone(actor);
				return true;
			});
		}

		// a cash game: an empty chair is offered to whoever is free near the table, as at the start; not to anybody who has left this game, and not once the settlers are low
		// on caps for her (Play::RoomForMore)
		void Ask(RE::TESObjectREFR* a_table)
		{
			g.asked = 0.0f;
			int empty = -static_cast<int>(g.coming.size());
			for (int i = 0; i < Poker::kSeats; ++i) {
				empty += !g.chair[i].in && !g.chair[i].sits && !Who(i);
			}
			if (empty <= 0 || g.player < 0 || !Play::RoomForMore()) {
				return;
			}
			std::vector<RE::Actor*> who;
			for (const auto actor : Guests::Free(a_table, 64)) {  // those at the table are among them
				if (static_cast<int>(who.size()) < empty && !Guests::IsCalled(actor) && PlaceOf(actor) < 0 && Guests::PlaceOf(actor, a_table) < 0 &&
					std::ranges::find(g.gone, actor->GetFormID()) == g.gone.end()) {
					who.push_back(actor);
				}
			}
			if (who.empty()) {
				return;
			}
			Guests::Join(a_table, who);
			for (const auto actor : who) {
				g.coming.push_back({ Engine::HandleOf(actor) });
				REX::INFO("{} ({:08X}) is asked to an empty chair", actor->GetDisplayFullName(), actor->GetFormID());
			}
		}

		// what she has just put on the table is hers if she leaves, or the game breaks off, before it is seen there (PlayerChips)
		void Brought()
		{
			g.brought = true;
			g.chair[g.player].before = g.game.At(g.player).chips;
		}

		// a cash game, when nothing else is to be shown: between two hands whoever has sat down in an empty chair joins, and so does she when she buys back in; empty chairs are
		// offered. With too few to play it waits for those on their way, or for her choice, and when nobody comes the one who is left has won. false: the next hand waits
		bool Fill(RE::TESObjectREFR* a_table)
		{
			if (!g.game.BetweenHands()) {
				return true;
			}
			if (g.rejoin && g.player >= 0 && g.game.Join(g.player, 0, false)) {
				g.rejoin = false;
				g.result = 0;
				g.chair[g.player].in = true;
				g.chair[g.player].sits = false;
				Brought();
				REX::INFO("the player buys back in");
			}
			if (g.adds && g.player >= 0 && g.result == 0 && g.game.AllTold()) {  // only once the hand is over for her eyes too: until then what she is paid counts from its beginning (PlayerChips)
				const int more = std::min(g.game.Room(g.player), Engine::Caps() / g.game.Step() * g.game.Step());
				if (g.game.Add(g.player, more)) {
					Brought();
					Play::Added(more);
				}
				g.adds = false;
			}
			for (auto at = g.coming.begin(); at != g.coming.end();) {
				const auto actor = Engine::AsActor(at->who);
				const int  place = actor ? Guests::PlaceOf(actor, a_table) : -1;
				if (place >= 0 && !g.chair[place].in && !g.chair[place].sits && !Who(place) && g.game.Join(place, g.setup.backs, true)) {
					Seat(place, actor, a_table);
					REX::INFO("{} sits down at the empty place {} and plays from the next hand", Name(place), place);
					at = g.coming.erase(at);
				} else {
					++at;
				}
			}
			if (g.asked >= kAskEvery || (g.game.Short() && g.coming.empty())) {
				Ask(a_table);
			}
			if (!g.game.Short()) {
				g.short_ = false;
				return true;
			}
			if (!g.coming.empty() || (g.player >= 0 && g.result > 0)) {
				if (!std::exchange(g.short_, true)) {
					REX::INFO("too few to play: waits for {}", g.coming.empty() ? "the player to buy back in or get up" : std::format("{} on the way", g.coming.size()));
					g.line = Texts::Say(Id::WaitingForSomeone);
				}
				return false;
			}
			REX::INFO("too few to play and nobody comes: the game is over");
			g.game.End();
			return true;
		}
	}

	void PlayerLeaves()
	{
		if (g.on && g.player >= 0) {
			g.game.Leave(g.player);
			if (g.think == Think::kPlayer) {
				g.think = Think::kNo;
			}
			g.chair[g.player].player = false;
			g.player = -1;
		}
	}

	void Update(float a_seconds)
	{
		if (!g.on) {
			return;
		}
		const auto table = g.table.get().get();
		if (!table || table->IsDeleted() || table->IsDisabled()) {
			Stop("the table is gone");
			return;
		}
		if ((table->GetPosition() - g.at).Length() > 2.0f || std::abs(table->data.angle.z - g.turn) > 0.02f) {
			Stop("the table was moved");  // in the workshop: cards and caps are part of the table and go with it, the people don't
			return;
		}
		if (!g.top.Has(table) && !g.top.Take(table)) {
			Stop("the table isn't there to be seen any more");
			return;
		}
		if (!LookRound(table, a_seconds)) {
			if (g.on) {
				Stop("nobody is left");
			}
			return;
		}
		if (g.setup.cash) {
			Arrivals(table, a_seconds);
		}
		if (Try::looksAt) {
			if (auto& o = g.own; !o.ready && !(o.ready = People::Arrive(g.player, Try::risesInView ? 0.0f : kLiftTakes)) && o.time > kReads) {
				REX::INFO("her hand isn't there yet, {:.3f} s after the button", o.time);
				o.ready = true;  // it comes after the view then, as in builds 26 to 29
				o.jumps = false;
				o.time = 0.0f;
			}
			g.own.close = Cuts::Holds() == Cuts::Held::kCards;
			const bool cards = g.own.held == Cuts::Held::kCards && !g.own.enough && g.own.stage == Stage::kUp && g.own.ready;
			if (const bool board = Cuts::Holds() == Cuts::Held::kBoard; board || g.own.boardLit) {  // as it was a frame ago: the game takes in with the next frame where the camera is (cards1, 22:38: the light went out before the view did)
				g.top.LightBoard(board && Try::boardLight ? kLookLight : 0.0f);
				g.own.boardLit = board;
			}
			Engine::DrawBody(!cards || !Try::bodyWaits || g.own.jumps || g.own.with || g.own.hand > Try::handThere);
			Cuts::Hold(cards ? Cuts::Held::kCards : g.own.held == Cuts::Held::kBoard && g.game.BoardCount() > 0 ? Cuts::Held::kBoard : Cuts::Held::kNo);
		}
		Cuts::Update(a_seconds);
		if (g.wonFor > 0.0f && ((g.wonFor -= a_seconds) <= 0.0f || (g.won.seen && !Cuts::On()))) {  // she may end the look with any key
			g.wonFor = 0.0f;
			g.won = {};
			Signs::Hide(false);
		}
		Cuts::Stay(table, g.player);
		Signs::Update({ Who(0), Who(1), Who(2), Who(3), Who(4), Who(5) });
		const int glows = !Try::glow || g.player < 0 ? -1 : g.think != Think::kNo ? g.game.Turn() : g.acts;  // until what he has decided is seen
		Glow::On(glows >= 0 ? Who(glows) : nullptr);
		if (Try::body && g.player >= 0 && !People::Here(g.player) && Cuts::Stays()) {
			People::Sit(g.player, Who(g.player), g.chair[g.player].manner);
		}
		People::Update(a_seconds);  // animations know nothing of the game's pace
		for (int i = 0; i < Poker::kSeats; ++i) {
			if (const float takes = g.top.WaitsForHand(i) ? People::Begins(i, People::Pose::kPush) : 0.0f; takes > 0.0f) {
				g.top.Pushes(i, takes);
			}
			if (auto& c = g.chair[i]; c.buys > 0.0f) {  // buys back in: the caps lie there when the hand lifts off again
				c.buys += a_seconds;
				const float takes = People::Begins(i, People::Pose::kBring);
				if (takes > 0.0f || !People::Poses(i) || c.buys > 2.0f) {
					c.buys = 0.0f;
					g.top.BuysIn(i, c.with, takes > 0.0f ? takes - kBringTakes + kBringLies : 0.6f);
					g.wait = std::max(g.wait, 2.2f * g.speed);
				}
			}
			if (auto& c = g.chair[i]; c.goes > 0.0f && (c.goes -= a_seconds) <= 0.0f) {  // out for good: after his gesture he gets up and goes, the chair stays empty (Try::leaves)
				c.goes = 0.0f;
				if (const auto actor = Who(i); actor && !c.player) {
					REX::INFO("{} is out, gets up and leaves the table", Name(i));
					g.line = Texts::Say(Id::TheyLeave, { { "name", Called(i) } });
					People::Leave(i);
					Guests::LetGo(actor);
					Gone(actor);
				}
				c.who = {};
			}
		}
		const float real = a_seconds;
		a_seconds *= g.speed;
		g.top.Update(a_seconds);
		for (const auto& l : g.top.Landed()) {
			if (g.player < 0) {
				continue;  // among themselves
			}
			using Pile = TableTop::Pile;
			if (l.what != TableTop::What::kCaps) {
				Sounds::At(l.what == TableTop::What::kCard ? Sounds::Kind::kCard : l.what == TableTop::What::kShuffle ? Sounds::Kind::kShuffle : Sounds::Kind::kTap, Places::ToWorld(g.at, g.turn, l.at));
				continue;
			}
			const bool last = l.pile == Pile::kBet && g.top.Amount(Pile::kBank, l.place) == 0;
			const auto kind = l.pile == Pile::kPot ? Sounds::Kind::kPot : l.pile == Pile::kBank ? Sounds::Kind::kWon : last ? Sounds::Kind::kAll : l.amount > 3 * g.game.Now().big ? Sounds::Kind::kMore : Sounds::Kind::kLittle;
			Sounds::At(kind, Places::ToWorld(g.at, g.turn, l.at));
		}
		OwnLook(real);
		if (g.wait > 0.0f) {
			g.wait -= a_seconds;
			return;
		}
		const int turn = g.game.Turn();
		switch (g.think) {
		case Think::kPlayer:
			g.hers += a_seconds;
			if (g.peek < LiftEnds()) {
				Lift(turn, Try::hands ? real : a_seconds);
				if (g.peek >= LiftEnds()) {
					People::Settle(turn, People::Pose::kArmsUp);
				}
			}
			if (g.called < 3 && g.hers > 16.0f + 25.0f * static_cast<float>(g.called)) {  // somebody gets impatient
				++g.called;
				Speak(Another(-1), Voices::Moment::kWait, 0.8f, g.player);
			}
			return;
		case Think::kPeek: {
			Lift(turn, Try::hands ? real : a_seconds);
			if (g.peek >= LiftEnds()) {
				People::Settle(turn, Chance(0.6f) ? People::Pose::kArmsUp : People::Pose::kHeadInHand);
				g.think = Think::kWeigh;
				g.wait = g.decision.think;
			}
			return;
		}
		case Think::kWeigh:
			g.think = Think::kNo;
			g.acts = turn;
			g.late = 0.0f;
			if (!g.game.Act(g.decision.move, g.decision.to)) {
				REX::WARN("{} wanted something that isn't allowed; he folds", Name(turn));
				if (!g.game.Act(Move::kCheck)) {
					g.game.Act(Move::kFold);
				}
			}
			break;
		default:
			break;
		}
		if (g.acts >= 0 && g.acts == g.player && g.own.stage != Stage::kNo) {
			return;  // she lays her cards down first
		}
		if (Try::hands && g.acts >= 0 && (g.late += real) < 1.6f) {  // the hand comes back from what it was at, and cards still held up go down
			const float up = g.top.Peeked(g.acts);
			if (!g.laying || g.late >= kLayHolds) {
				g.top.Peek(g.acts, std::max(0.0f, up - real / 0.3f));
			}
			if (!People::Ready(g.acts) || up > 0.01f) {
				return;
			}
		}
		g.acts = -1;
		g.laying = false;
		if (g.pushes >= 0 && g.top.Pushing(g.pushes)) {
			return;
		}
		g.pushes = -1;
		if (std::ranges::any_of(g.chair, [](const Chair& c) { return c.buys > 0.0f; })) {
			return;
		}
		if (g.over) {
			Stop("it is won");
			return;
		}
		if (!g.next && g.setup.cash && !Fill(table)) {
			return;
		}
		if (!g.next) {
			g.next = g.game.Next();
		}
		if (g.own.stage != Stage::kNo && WaitsForCards(*g.next)) {
			return;
		}
		const auto event = *g.next;
		g.next.reset();
		if (event.type == Event::kTurn) {
			BeginTurn(event.seat);
		} else {
			g.wait = Happens(event);
			if (event.type == Event::kBoard && event.index != 1 && event.index != 2) {
				Cuts::Board(table, g.player, event.index == 0 ? 3.4f : 2.4f);
			}
			if (Try::ownCut && event.seat >= 0 && event.seat == g.player && People::Here(g.player) && (event.type == Event::kCheck || event.type == Event::kCall || event.type == Event::kBet || event.type == Event::kRaise)) {
				Cuts::Own(table, Who(g.player), g.player, 2.1f);
				g.wait = std::max(g.wait, 2.1f * g.speed);
			}
			if (const float cut = Look(event); cut > 0.0f && Cuts::To(table, Who(event.seat), event.seat, cut / g.speed)) {
				REX::INFO("the camera looks at {}", Who(event.seat) ? Who(event.seat)->GetDisplayFullName() : "nobody");
				g.wait = std::max(g.wait, cut);  // nobody else does anything while we look at him
			}
			if (event.type == Event::kWin) {
				ShowWinner(table, event);
			}
		}
	}
}
