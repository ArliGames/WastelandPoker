#pragma once

// The people at the table as bodies: how each sits, what they do with their hands, whom they look at. Nobody sits still and no two alike (docs\DESIGN.md, Poses).
namespace People
{
	enum class Pose : int
	{
#define POSE(a_name, a_loop, a_man, a_woman) k##a_name,
#include "Poses.inc"
#undef POSE
		kCount,
#define REST(a_name) k##a_name,
#define DOES(a_rest, a_name, a_seconds)
#define GOES(a_from, a_to, a_seconds)
		kOwn = 100,  // our own ways of sitting (Try::rest)
#include "Rests.inc"
#undef REST
#undef DOES
#undef GOES
		kDrum = 120, kShift, kNeck, kJaw, kTalk, kPalm, kGlad, kAround, kAside,  // and small movements out of them
		kLay,  // the cards laid down early, out of the hold of kPeek (only with People::Instead)
		kTurn0, kTurn9 = kTurn0 + 9,
		kNod,  // the quiet win: leaning back a little, a small nod (Arli, 2026-12-20)  // the ways back out of a look round broken off (tools\anim\rest.py, TURN_ASIDE and TURN_UP)
		kBring,  // buys back in: the hand puts caps where they always lie
		kLook, kLower,  // her own cards lifted for as long as she looks (Try::looksAt), and laid down out of that (only with People::Instead)
		kNone = -1
	};

	void Reset();                                                // nobody
	void Sit(int a_place, RE::Actor* a_actor, int a_manner);     // from now on they are looked after here
	void Forget();                                               // a load: nobody, and nothing is told to anybody
	void Drop(int a_place);                                      // somebody is gone by himself
	void Leave(int a_place);                                     // no longer; the pose ends
	bool Here(int a_place);                                      // sits at the table
	bool Poses(int a_place);                                     // with a body that can do these poses (a super mutant can only sit there and look)
	void Settle(int a_place, Pose a_pose, bool a_now = false);   // a way of sitting, kept until the next one; now: even in the middle of a gesture
	void Do(int a_place, Pose a_once, Pose a_then = Pose::kNone);  // a gesture; afterwards the old way of sitting, or a new one
	enum class How
	{
		kGlance,  // the eyes and a little of the head, for a few seconds
		kTurn     // turns to them
	};
	void Look(int a_place, RE::TESObjectREFR* a_at, How a_how = How::kTurn, float a_after = 0.0f);  // null: where the pose looks. after: so many seconds later
	void HisTurn(int a_place);  // Strong has to decide: a look he is at comes to its end
	float StaresFor(int a_place);  // seconds until Strong is done looking somebody down; 0: he isn't at it
	void NoStare(int a_place, float a_seconds);  // a look he is at comes to its end, and he stares at nobody for so long
	bool Does(int a_place, Pose a_once);                         // that gesture is seen now
	float Begins(int a_place, Pose a_once);                      // the one asked for last is this one and is seen now: how long it is, in seconds; otherwise 0
	bool Ready(int a_place);                                     // a gesture would be seen at once; if not, what they are at comes to its end now (kLay: ready, it ends by itself or with the next one)
	bool Instead(int a_place, Pose a_once);                      // that movement in place of the gesture seen now, without going back to the way of sitting in between (kLay); false: none for them
	bool Jump(int a_place, Pose a_once);                         // the player's own body only: that movement at once, out of whatever they are at, two pictures before nobody sees the way, as when the view changes; false: not now
	bool Arrive(int a_place, float a_on = 0.0f);                                   // and from the next picture on, until it says yes: the way there is behind it
	void Hurry(int a_place);                                     // what ends by itself (kLower) needn't be played to its end: the next gesture may come out of it
	void Unask(int a_place, Pose a_once);                        // this movement isn't wanted any more, if it hasn't begun
	bool Acts(int a_place);                                      // the hand is at a bet or a check, or about to be
	bool Busy(int a_place);                                      // in the middle of a gesture
	void Update(float a_seconds);                                // small movements of their own, and the way back out of gestures
	void Tap(int a_place, int a_how);                            // the tap for a check: 1 fingers on the cards, 2 knuckles on the wood; robots have one way
}
