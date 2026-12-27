#pragma once

#include <vector>

// Who can be asked to the table, and the asking: they walk over and sit down by an order of our quest (tools\esp\make_esp.py), which goes before anything they do by themselves.
namespace Guests
{
	std::vector<RE::Actor*> Free(RE::TESObjectREFR* a_table, int a_most);  // people near the table who have nothing more important to do, companions first, then the nearest
	bool                    Travels(RE::Actor* a_actor);                   // goes with the player at the moment: a companion
	void                    TravellersGo();                                // whoever has become one since he was called may get up
	bool                    Guard(RE::Actor* a_actor);                     // has a guard post or the artillery: asked last
	void                    Call(RE::TESObjectREFR* a_table, const std::vector<RE::Actor*>& a_who);
	void                    Join(RE::TESObjectREFR* a_table, const std::vector<RE::Actor*>& a_who);  // more of them to a game that is on (a cash game): those called before stay
	bool                    IsCalled(RE::Actor* a_actor);                  // has one of our quest's places: on his way, or at the table
	bool                    SeatNext(RE::TESObjectREFR* a_table, float a_seconds);  // the next of those called is put on a chair at once (Try::fadeIn, while the screen is black); true: all are
	void                    Update(float a_seconds);                       // helps those into their chairs who can't get in by themselves
	void                    Wait(float a_seconds);                         // somebody talks to the player: the game waits, those on the chairs stay there
	void                    Forget();                                      // a load: whoever sat where before it
	void                    PutRobot(RE::Actor* a_actor, RE::TESObjectREFR* a_table, int a_place);  // a robot is given that place
	void                    LetGo(RE::Actor* a_actor);                     // one of them goes back to his own life
	void                    SendAway();                                    // they go back to their own lives
	bool                    Fight();                                       // one of them has to fight
	bool                    FightNear(RE::TESObjectREFR* a_table);         // anybody near the table does
	std::vector<RE::Actor*> Lost(RE::TESObjectREFR* a_table);              // those called who don't get here: they stand still, or come no nearer
	int                     Called();                                      // how many are on their way or at the table
	int                     Seated(RE::TESObjectREFR* a_table);            // how many of them sit
	bool                    AtTable(RE::Actor* a_actor, RE::TESObjectREFR* a_table);  // sits there, all the way down
	bool Stands(RE::Actor* a_actor);                                 // a robot: has no way to sit, stands behind a chair of its own
	int  PlaceOf(RE::Actor* a_actor, RE::TESObjectREFR* a_table);    // the place at this table where somebody sits or stands, -1: none
	RE::NiPoint3 Barrel(RE::Actor* a_buddy, float a_down);           // Drinking Buddy, who has no head: so far under the middle of his lid, along the barrel. The joint his kind has for a head is 28 ahead of him, over the table (lid1, 2026-12-22)
	float Over(RE::Actor* a_robot);                                  // how far it goes on over the joint of its head: Drinking Buddy's is in the middle of his barrel
	bool BuddySits();                                                // Drinking Buddy has a place at the table
	void RobotTaps(int a_place);
	void RobotPushes(int a_place);  // a bet: the right hand goes out to the caps and pushes them on (tools\anim\robots.py -push; Try::robotPush)
	void RobotNods(int a_place);  // the quiet win: leans back, nods twice (tools\anim\robots.py -nod)  // a robot on a chair taps the table once (Try.h)
}
