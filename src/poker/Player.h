#pragma once

// How a settler plays. Each has a manner of their own, the same every evening. They know their own cards and what everybody can see, nothing else.

#include "Game.h"

namespace Poker
{
	struct Manner
	{
		const char* name;
		float       loose;     // share of the starting hands worth playing to them, with everybody still to act (0.1 to 0.6)
		float       push;      // how often they bet or raise where calling would do (0 to 1)
		float       bluff;     // how often they bet with nothing (0 to 1)
		float       stubborn;  // how much worse than the price a hand may be and still be called with (-0.05 to 0.2)
		float       sense;     // how well they read what the others' bets mean (0 to 1)
		float       pace;      // seconds they usually think
	};

	enum MannerKind : int
	{
		kCareful,   // plays few hands, believes bets
		kSolid,     // plays the cards, few surprises
		kSharp,     // the good player at the table
		kCurious,   // wants to see every card, calls too much
		kBully,     // bets and raises all the time
		kReckless,  // anything goes
		kExpert,    // one in ten: weighs what every move is worth, remembers how the others play and bluffs whoever folds (Expert.cpp; Arli, 2026-12-21: "occasionally have an expert")
		kManners
	};
	const Manner& MannerOf(int a_kind);
	int           MannerFor(std::uint32_t a_id);  // always the same one for the same settler

	// share of the 1326 starting hands that are better than this one, 0 (aces) to just under 1
	float HandRank(Card a_one, Card a_two);

	// chance to win against a_others players (ties count as their share); a_tight gives for each how good their cards are likely to be:
	// the share of starting hands they would have come in with (1: anything)
	float WinChance(const Card* a_hole, const Card* a_board, int a_boardCount, const float* a_tight, int a_others, int a_trials, Random& a_random);

	struct Decision
	{
		Move  move{ Move::kFold };
		int   to{ 0 };
		float think{ 1.5f };  // seconds to take over it
		float chance{ 0.0f };  // what they think their chance is
		bool  bluff{ false };
	};
	// a_calm: how much they hold back with a lot to lose, 0 not at all (until build 18: the first one was out after four hands in the middle), kCalm as in the game (Arli, 2026-12-21: "half way")
	inline constexpr float kCalm = 0.6f;
	// a_shovers: who has gone all in in many hands is called with more (Arli, 2026-12-21: "make them call wider against someone who keeps shoving")
	Decision Decide(const Game& a_game, const Manner& a_manner, Random& a_random, float a_calm = kCalm, bool a_shovers = true);
	Decision Expert(const Game& a_game, const Manner& a_manner, Random& a_random);  // Decide goes on to it by itself
}
