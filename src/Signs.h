#pragma once

#include "poker/Game.h"

#include <array>

// Signs over the heads (Arli, 2026-12-20, from Prominence Poker): a lit one over who has to decide, a dark one with what each did last and how much.
// Cleared when a round of bets is over; those who folded keep theirs, dim, until the hand is over. Drawn by the strip's menu (Strip.cpp); Try::signs.
namespace Signs
{
	void Saw(const Poker::Event& a_event);  // something happens at the table, as it is shown
	void SitsOut(int a_place);              // a new hand he isn't in: he buys back in later
	void Turn(int a_place, int a_player);   // he has to decide now; the player's own place gets no lit sign (the strip asks her)
	void Hide(bool a_hide);                 // none for now: the message about a win is there and says it all (Try::winners)
	void Clear();                                         // a game begins or ends
	void Update(const std::array<RE::Actor*, 6>& a_who);  // where their heads are on the screen now; in the game's own thread, every frame
}
