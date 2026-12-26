#pragma once

// Strong, and any super mutant at the table (Arli, 2026-12-22). They have a skeleton of their own, so none of the people's ways of sitting fit them; the game has one for a chair, with the hands through our table.
// Here is their own set (tools\anim\strong.py): one way of sitting and what they do out of it
namespace Mutants
{
	enum class What : int
	{
		kNothing = -1,
		kTap,      // a check: the fist on the table, twice
		kPush,     // a bet
		kWin,      // both fists up, and down on the table
		kSulk,     // lost a big one
		kScratch,  // of his own accord, now and then
	};
	bool Is(RE::Actor* a_actor);
	void Sit(int a_place, RE::Actor* a_actor);  // from now on he is looked after here
	void Leave(int a_place);                    // no longer; the pose ends
	void Forget();                              // a load, or he is gone: nobody is told anything
	void Drop(int a_place);
	void Do(int a_place, What a_what);
	void Update(float a_seconds);
}
