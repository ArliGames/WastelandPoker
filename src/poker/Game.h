#pragma once

// Texas Hold'em, no limit, as a sit-and-go for two to six: everyone starts with the same chips, the blinds go up after a number of hands, whoever
// has no chips left is out, the last one wins. Nothing of Fallout 4 in here: tools\simtest\poker.cpp tests it offline.
//
// How it is used: Next() gives what happens, one thing at a time, so that it can be shown on the table in its own time. When somebody has to
// decide, Next() gives kTurn, again and again, until Act() is called. After the end it gives kGameOver for ever.

#include "Cards.h"

#include <array>
#include <deque>
#include <vector>

namespace Poker
{
	constexpr int kSeats = 6;
	constexpr int kSmallestChip = 5;  // every amount is a multiple of it; a cash game with real caps has its own step (Rules::step)

	struct Blinds
	{
		int small{ 0 };
		int big{ 0 };
	};
	Blinds BlindsAt(int a_level);  // level 0 is the first

	struct Rules
	{
		int  startChips{ 1500 };  // a cash game: the buy-in, in caps. 1500: one that builds 23 to 26 began, with chips that only stand for caps; it goes on like that
		int  handsPerLevel{ 6 };  // until the blinds go up; 0: they stay as they are
		bool backAtOnce{ false };  // who goes broke and may buy back in does it before the next hand, instead of looking on for 3 to 6 (Arli, 2026-12-21: leave the table instead of sitting out). Not in the saves
		bool cash{ false };        // a cash game: it doesn't end when only one is left who can play. Join() fills an empty seat between hands, End() ends it (Arli, 2026-12-21: "Yes, build it"). Not in the Snapshot
		Blinds blinds{};           // that stay; big 0: those of the levels. For a cash game both of these follow from startChips (Restore), so a save needs nothing new
		int    step{ kSmallestChip };  // every amount is a multiple of it
	};
	// a cash game with real caps: what lies before you is what it says, blinds by the buy-in (Arli, 2026-12-22: "Build as proposed", docs\CASHGAME.md)
	Rules CashRules(int a_buyIn);

	enum class Street : std::uint8_t
	{
		kPreflop,
		kFlop,
		kTurn,
		kRiver
	};

	enum class Move : std::uint8_t
	{
		kFold,
		kCheck,
		kCall,
		kRaise  // also the first bet of a street; the amount is what his bet comes to altogether
	};

	struct Options  // what the one whose turn it is may do
	{
		bool canCheck{ false };
		int  call{ 0 };   // chips it costs to stay in (never more than he has)
		int  minTo{ 0 };  // smallest and largest "raise to"; both 0 when he can't raise
		int  maxTo{ 0 };
	};

	struct Event
	{
		enum Type : std::uint8_t
		{
			kHandStart,  // amount: the hand's number from 1; seat: the button
			kBlindsUp,   // amount: the new big blind (comes before kHandStart)
			kPostSmall,  // seat, amount
			kPostBig,    // seat, amount
			kHoleCard,   // seat, index 0 or 1, card
			kTurn,       // seat: has to decide; amount: what it costs to call
			kFold,       // seat
			kCheck,      // seat
			kCall,       // seat, amount put in; allIn
			kBet,        // seat, amount put in, to: his bet altogether; allIn
			kRaise,      // the same
			kGiveBack,   // seat, amount: the part of a bet nobody called
			kCollect,    // amount: the pot once the street's bets are in the middle
			kBoard,      // index 0 to 4, card
			kShow,       // seat: both cards are turned up; value (0 when the board isn't complete: all in, nobody can bet any more)
			kMuck,       // seat: beaten, cards stay face down
			kWin,        // seat, amount, index: which pot (0 is the main pot), value (0 when all others folded); a pot that is shared: to: whose it is, a bit for each seat, in the first of their events, -1 in the others
			kOut,        // seat, amount: his place (2 is second); 0: he only sits out and buys back in later
			kBack,       // seat, amount: buys back in with so many chips (comes before kHandStart)
			kHandEnd,
			kGameOver,  // seat: the winner
			kJoin,      // seat, amount: sits down at an empty seat with so many chips, or buys in again after being out (a cash game; comes before kHandStart)
			kShort,     // a cash game between two hands: too few to play. Next() gives it again and again, until Join() or End()
			kAdd        // seat, amount: puts so many more before him, to: has so many now (a cash game, comes before kHandStart)
		};
		Type          type{ kHandEnd };
		std::int8_t   seat{ -1 };
		std::int8_t   index{ 0 };
		bool          allIn{ false };
		Card          card{ kNoCard };
		Card          decoy{ kNoCard };  // kHoleCard: a card from the deck's end, which can't come out in this hand: the face the table shows while nobody may see it (Try::decoys)
		int           amount{ 0 };
		int           to{ 0 };
		std::uint32_t value{ 0 };
	};
	const char* EventName(Event::Type a_type);

	struct Seat
	{
		bool in{ false };  // takes part in the tournament and isn't out
		int  chips{ 0 };   // before him, without what he has bet
		int  bet{ 0 };     // bet on this street
		int  total{ 0 };   // put in during this hand
		int  atStart{ 0 };  // chips when the hand began
		int  place{ 0 };    // once he is out, or has won
		Card hole[2]{ kNoCard, kNoCard };
		bool dealt{ false };  // has cards in this hand (stays true after folding)
		bool folded{ false };
		bool shown{ false };        // cards face up
		bool acted{ false };        // since the last full raise
		Move last{ Move::kCheck };  // what he did last on this street (with acted)
		std::array<std::uint8_t, 4> raised{}, called{};  // how often on each street of this hand, bets too
	};

	// how somebody has played so far: what anybody at the table could have noticed. Not in a save: after loading, it is noticed anew
	struct Habits
	{
		int hands{ 0 }, came{ 0 }, raised{ 0 };  // dealt; went in before the flop without having to; raised there
		int bets{ 0 }, checks{ 0 };              // after the flop, where checking was free
		int faced{ 0 }, folds{ 0 };              // after the flop, against a bet
		int shoves{ 0 };                         // bet or raised all in, on any street (at most once a hand)

		// the share of the hands dealt in which they went all in, with eight hands' worth of what is usual (3 of 100) to start from
		float Shoving() const { return (static_cast<float>(shoves) + 0.03f * 8.0f) / (static_cast<float>(hands) + 8.0f); }
	};

	struct Pot
	{
		int                      amount{ 0 };
		std::array<bool, kSeats> may{};  // who can win it
	};

	// what a save has to know: the state between two hands. A hand that was being played is dealt again from its start, with the same cards
	struct Snapshot
	{
		std::array<std::int32_t, kSeats> chips{};
		std::array<std::int8_t, kSeats>  place{};
		std::array<bool, kSeats>         in{};
		std::int32_t                     hand{ 0 };
		std::int32_t                     button{ -1 };
		std::uint64_t                    random{ 1 };
		std::int32_t                     startChips{ 1500 };
		std::int32_t                     handsPerLevel{ 6 };
		bool                             spare{ false };  // until build 9: the winner takes all. Its place in the save stays
	};

	// who may buy back in after losing everything, and who sits out until then (Arli, 2026-12-21: "That sounds good"). Not in the Snapshot, whose place in the saves is as long as it was in build 4
	struct Backs
	{
		std::array<std::int8_t, kSeats>  left{};  // how often he still may
		std::array<std::int32_t, kSeats> hand{};  // he sits out and comes back before this hand; 0: he doesn't sit out
	};

	class Game
	{
	public:
		void Start(const std::array<bool, kSeats>& a_who, const Rules& a_rules, std::uint64_t a_seed, const Backs& a_backs = {});
		void Restore(const Snapshot& a_from, const Backs& a_backs = {});

		Event   Next();
		Options Choices() const;                 // for the one whose turn it is
		bool    Act(Move a_move, int a_to = 0);  // false: not allowed, nothing done

		// somebody has to leave for good (dead, called away; also one who sits out): his cards are folded when it would be his turn, and he is out after this hand, whatever he
		// has. His chips are shared out among the others, so that the tournament stays whole
		void Leave(int a_seat);

		// a cash game (Rules::cash), only between two hands: somebody sits down at a seat nobody plays at, with the chips of a buy-in, and may buy back in so often (a_backs).
		// a_stranger: somebody new, what was noticed of whoever sat there before is forgotten; otherwise the same one buys in again. false: not now, or the seat isn't free
		bool Join(int a_seat, int a_backs, bool a_stranger);
		// a cash game, only between two hands: he puts more caps before him, never to more than a buy-in. false: not now, or too many, or not a multiple of the step
		bool Add(int a_seat, int a_amount);
		int  Room(int a_seat) const;  // how many that could be at most; 0: he has a buy-in or more, or doesn't play
		// a cash game with too few to play and nobody coming: the one who is left wins it. false: not now
		bool End();
		bool AllTold() const { return _queue.empty(); }  // Next() has given everything that has happened
		bool BetweenHands() const { return _phase == Phase::kBetweenHands && !_over; }  // Join() may come now
		bool Short() const;  // a cash game between two hands with too few to play, and nothing else to tell: Next() gives kShort, End() may come

		const Seat&      At(int a_seat) const { return _seats[a_seat]; }
		const Habits&    HabitsOf(int a_seat) const { return _habits[a_seat]; }  // Start forgets them, Restore doesn't
		int              Turn() const { return _turn; }  // whose turn it is, -1 nobody's
		int              Button() const { return _button; }
		int              Hand() const { return _hand; }
		int              Level() const { return _hand < 1 || _rules.handsPerLevel < 1 ? 0 : (_hand - 1) / _rules.handsPerLevel; }
		Blinds           Now() const { return _rules.blinds.big > 0 ? _rules.blinds : BlindsAt(Level()); }
		int              Step() const { return _rules.step; }
		Street           On() const { return _street; }
		const Card*      Board() const { return _board.data(); }
		int              BoardCount() const { return _boardCount; }
		int              HighestBet() const { return _highest; }
		int              PotTotal() const;  // everything put in during this hand
		int              Playing() const;   // still in the tournament
		int              Waiting() const;   // sit out and will buy back in
		bool             SitsOut(int a_seat) const { return _backs.hand[a_seat] > 0; }
		int              InHand() const;    // still hold cards
		int              Entrants() const { return _entrants; }
		bool             Over() const { return _over; }
		int              Winner() const { return _over ? _winner : -1; }
		const Rules&     RulesNow() const { return _rules; }
		const Snapshot&  Saved() const { return _saved; }
		const Backs&     SavedBacks() const { return _savedBacks; }
		std::vector<Pot> Pots() const;

		// What chips are worth in caps: a chip keeps the worth it was bought for, so the last one left, who has them all, gets all the buy-ins. Rounded down: sitting down and leaving again makes no caps
		// (Arli, 2026-12-21: end at any time with your caps, the winner takes everything; until build 9 the first got 65 % and the second 35)
		static int Worth(int a_chips, int a_startChips, int a_buyIn);

	private:
		enum class Phase : std::uint8_t
		{
			kBetweenHands,
			kBetting,
			kDone
		};

		void Push(const Event& a_event) { _queue.push_back(a_event); }
		void Remember();
		void BeginHand();
		int  NextBack() const;       // who sits out and is due first, not counting who leaves; -1: nobody
		void ComeBack(int a_seat);
		void Put(int a_seat, int a_amount);
		int  NextSeat(int a_from, bool a_canAct) const;
		bool CanAct(int a_seat) const { return _seats[a_seat].dealt && !_seats[a_seat].folded && _seats[a_seat].chips > 0; }
		int  CountCanAct() const;
		int  Owed(int a_seat) const;
		void AfterAction();
		void EndStreet();
		void DealBoard(int a_count);
		void Showdown();
		void LastOneLeft();
		void EndHand();
		void ShareOutLeavers();
		Card Draw() { return _deck[_at++]; }

		std::array<Seat, kSeats> _seats{};
		std::array<Habits, kSeats> _habits{};
		std::array<bool, kSeats> _leaving{};
		std::array<Card, kDeck>  _deck{};
		std::array<Card, 5>      _board{ kNoCard, kNoCard, kNoCard, kNoCard, kNoCard };
		std::deque<Event>        _queue;
		Rules                    _rules;
		Random                   _random;
		Snapshot                 _saved;
		Backs                    _backs, _savedBacks;
		Phase                    _phase{ Phase::kDone };
		Street                   _street{ Street::kPreflop };
		int                      _boardCount{ 0 };
		int                      _at{ 0 };  // next card of the deck
		int                      _hand{ 0 };
		int                      _button{ -1 };
		int                      _turn{ -1 };
		int                      _highest{ 0 };
		int                      _raiseBy{ 0 };  // the last full raise: the next one must be at least as big
		int                      _aggressor{ -1 };
		int                      _entrants{ 0 };
		int                      _winner{ -1 };
		bool                     _over{ false };
	};
}
