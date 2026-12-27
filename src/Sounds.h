#pragma once

// What is heard of the caps on the table, from the spot where they come to lie, at the moment they do (Arli, 2026-12-21: "experiment with cap sounds where appropriate"). The game's own sounds, quiet; every one of them
// is a set of recordings the game picks from. Only at a table the player plays at: the settlers' evening games are silent.
namespace Sounds
{
	enum class Kind
	{
		kLittle,  // a blind, a small call
		kMore,    // a bet
		kAll,     // somebody's last caps
		kPot,     // the bets go together in the middle
		kWon,     // the pot comes to the winner
		kCard,    // a card lands on the table: dealt, turned over, thrown away (only with Try::sounds 2)
		kShuffle, // all cards go back to the deck (only with 2)
		kTap      // a finger on the wood: a check (only with 2)
	};
	void At(Kind a_kind, const RE::NiPoint3& a_where);
	void Door(std::uint32_t a_which, const RE::NiPoint3& a_where, int a_quieter, float a_pitch, bool a_tell);  // one of our own: the saloon doors (Doors.cpp says when)
	void Hear(std::uint32_t a_which, const RE::NiPoint3& a_where, int a_quieter, float a_pitch);  // any sound of the game, for trying out
}
