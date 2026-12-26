#pragma once

#include "Cuts.h"
#include "poker/Game.h"

// A game being played at a table: who sits where, the rules (src\poker), what is seen of it (TableTop), how people behave (People).
namespace Session
{
	struct Setup
	{
		int  startChips{ 1500 };  // a cash game: the buy-in, or 1500 for the old kind (Poker::Rules)
		int  handsPerLevel{ 6 };
		int  buyIn{ 0 };  // caps; 0 when settlers play among themselves
		int  backs{ 0 };  // how often everybody but the player may buy back in
		bool cash{ false };  // a cash game (Settings::Cash): empty chairs are offered to whoever is free, it goes on until she leaves, she may buy back in (Poker::Rules::cash)
	};

	struct Kept  // what a save has to know of a game
	{
		Poker::Snapshot              state;
		std::array<std::uint32_t, 6> who{};  // who sits where; 0 nobody
		std::uint32_t                table{ 0 };
		std::int32_t                 player{ -1 };
		Poker::Backs                 backs;
		bool                         cash{ false };
		std::int32_t                 first{ 0 };  // who sat down when it began: the daily limit counts against them (Play), also when others came later
		std::vector<std::uint32_t>   gone;        // a cash game: who has left it, or was asked and didn't come; not asked again
		bool                         Plays(int a_place) const { return state.in[a_place] || backs.hand[a_place] > 0; }  // has caps, or sits out and will come back
	};

	bool Start(RE::TESObjectREFR* a_table, const Setup& a_setup, const Kept* a_goOn = nullptr);  // with everybody who sits at it now; false with fewer than two
	Kept Keep();
	void Forget();  // a load: everything of the game before is gone, nothing of it may be touched
	void Stop(const char* a_why);                                  // at once, wherever it is
	bool On();
	bool Over();  // the last one has won; the table is being left

	int                PlayerPlace();      // -1: she doesn't play
	int  PlaceOf(RE::Actor* a_actor);  // the place of somebody who plays in the game that is on, -1: doesn't
	bool               PlayersTurn();      // the game waits for her
	bool               Choose(Poker::Move a_move, int a_to = 0);  // what she does; false: not allowed
	void               TryWinner(int a_place, int a_sharers = 0);  // tests only: his cards and the view of a winner, with three aces; a_sharers: a bit for each place that shares the pot
	void               ShowCards(int a_place);  // tests only: the two cards there (-1: the player's) are turned over as at the end of a hand, the rules know nothing of it
	void               LooksAt(Cuts::Held a_what);  // the button she holds (Try::looksAt): her own cards or the board; every frame
	void               LightCards(float a_amount);  // her two cards give a light of their own (experiment)
	std::array<Poker::Card, 2> PlayerCards();  // as far as they have been dealt to her
	bool               PlayerFolded();
	std::vector<Poker::Card> Board();  // the cards in the middle, as far as they lie there
	int                PlayerChips(bool a_withBets);  // hers, as far as seen: without what she has bet in this hand, or with it as long as nobody has won it. Once the game is off: with them, as it was then
	int                PlayerResult();       // once it is over for her: the place she finished in; 0 before
	struct Won
	{
		std::string who, with;      // "Settler wins", "Three of a Kind with Aces"; with is empty when nobody had to show
		bool        seen{ false };  // the camera is before him
		int         amount{ 0 };
		bool        each{ false };  // a shared pot: every one of them gets that much
	};
	Won                Winner();  // the message there is now (Try::winners); who empty: none
	const std::string& Line();               // what was seen last, in words
	int                ShownPot();           // everything in the middle and before the players, as it lies there now
	int                ShownChips(int a_place);
	void               ShowBet(int a_place, int a_amount);  // tests only: that much goes from his chips to his bet, the rules know nothing of it
	void               ShowPile(int a_pile, int a_place, int a_amount);  // tests only: that much lies there at once (0 his own, 1 his bet, 2 the pot), the rules know nothing of it
	bool               Pushed(int a_place, RE::NiPoint3& a_at, int& a_size);  // tests only: a bet there waits for a hand or goes with it; where its middle is, in the table's own space (size 0: lies still)
	void               PlayerLeaves();     // she gives up: her chips go to the others, her place is lost
	void               PlayerBuysBack();   // a cash game, once she is out (PlayerResult): she is in again with the next hand, and PlayerResult is 0 from then on. Play takes her caps then
	bool               Cash();             // the game that is on is a cash game
	bool               Real();             // and played with real caps: what lies there is what it says (since build 27; one from a save before goes on with chips)
	int                PlayerRoom();       // with real caps: how many she could put before her until she has a buy-in again, as far as she has seen; 0: nothing to add
	void               PlayerAdds(bool a_on);  // she wants to, or not after all. Done before the next hand, as many as are missing then (Play::Added)
	bool               PlayerAdding();
	int                FirstEntrants();    // who sat down when it began
	const Poker::Game& Rules();            // ahead of what is seen on the table by a few moments
	RE::TESObjectREFR* Table();
	RE::Actor*         At(int a_place);
	float              CardsHeldAt();          // her own cards while she looks at them: so far ahead of where a body right on its place would hold them
	int                Peeking();              // the place of the one who is lifting his cards just now, or -1
	float              Speed(float a_factor = 0.0f);  // test runs: how fast it goes (0 only asks)

	void Update(float a_seconds);
}
