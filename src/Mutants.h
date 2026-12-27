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
		kStare,    // he looks somebody down and comes back from it: head, neck and a little of the chest, the hands stay where they are. The first chair on his left, the second, to the fifth, and two more each for the first and the fifth (Mutants.cpp, Which)
	};
	bool Is(RE::Actor* a_actor);
	void Sit(int a_place, RE::Actor* a_actor);  // from now on he is looked after here
	void Waits(int a_place, RE::Actor* a_actor, float a_seconds);  // he sits at the table, but no game has him yet: the way of sitting only
	void Leave(int a_place);                    // no longer; the pose ends
	void Forget();                              // a load, or he is gone: nobody is told anything
	void Drop(int a_place);
	void Do(int a_place, What a_what);
	bool  Stares(int a_place, int a_chair, const RE::NiPoint3& a_face);  // 1 to 5: how many chairs further to his left, and where the face of who sits there is; false: he is at something else
	float StaresFor(int a_place);            // seconds until he is back from it; 0: he isn't at it
	void Update(float a_seconds);
}
