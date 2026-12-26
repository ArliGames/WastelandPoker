#pragma once

// The game's own functions that CommonLibF4 has no name for, each behind a plain one (Address Library IDs for 1.11.240; how they were found is in PROGRESS.md).
namespace Engine
{
	bool           ForceRefTo(RE::TESQuest* a_quest, std::uint32_t a_slot, RE::TESObjectREFR* a_ref);  // what Papyrus' ReferenceAlias.ForceRefTo does
	void           ClearSlot(RE::TESQuest* a_quest, std::uint32_t a_slot);
	RE::Actor*     InSlot(RE::TESQuest* a_quest, std::uint32_t a_slot);
	void           EvaluatePackage(RE::Actor* a_actor, bool a_now = false, bool a_reset = false);
	bool           HasOrder(RE::Actor* a_actor, std::uint32_t a_package);  // is this order of ours what he is at now
	bool           SnapInto(RE::Actor* a_actor, RE::TESObjectREFR* a_furniture);  // Papyrus' Actor.SnapIntoInteraction: in place at once, no walking
	bool           SnapInto(RE::Actor* a_actor, RE::TESObjectREFR* a_furniture, int a_marker);  // the same with this chair of it, and not the first that is free
	RE::Actor*     UsedBy(RE::TESObjectREFR* a_furniture, int a_marker);          // who sits in this chair, as the game sees it
	bool           Use(RE::TESObjectREFR* a_furniture, int a_marker, RE::Actor* a_actor, bool a_on);  // the chair counts as sat in, whoever it is reserved for; false: somebody else sits there
	RE::Actor*     ReservedFor(RE::TESObjectREFR* a_furniture, int a_marker);     // who has this chair or is on his way to it, as the game sees it
	bool           Reserve(RE::TESObjectREFR* a_furniture, int a_marker, RE::Actor* a_actor, bool a_on);  // the game gives this chair to nobody else; false: it is somebody's already
	void           DrawBody(bool a_on);                                           // the player's own body, seen from outside
	bool           HeadTurns(RE::Actor* a_actor, float a_degrees, float a_gain, float a_up = 0.0f, bool a_neckUp = false);           // how far this one's head goes after somebody, and how quickly (part of the way per picture); 0: as the game has it. neckUp: only neck and head, the chest stays. false: nothing changed
	std::string    HeadSays(RE::Actor* a_actor);                                           // these limits now, for the log of a test
	void           HeadFollows(RE::Actor* a_actor, bool a_follows);                          // does the head go with the eyes
	void           LookAt(RE::Actor* a_actor, RE::TESObjectREFR* a_target);       // Papyrus' Actor.SetLookAt
	void           StopLooking(RE::Actor* a_actor);
	bool           Event(RE::Actor* a_actor, const char* a_event);  // an event for the person\'s animations, such as "idleStop"
	bool           PlayIdle(RE::Actor* a_actor, RE::TESIdleForm* a_idle);
	bool           Loads(RE::Actor* a_actor);                  // the animation it was asked for last hasn't begun, its file is still being read
	void           Forward(RE::Actor* a_actor, float a_seconds);  // the body's animations go on by so much, all at once
	RE::SIT_SLEEP_STATE Sitting(RE::Actor* a_actor);
	RE::TESObjectREFR*  FurnitureOf(RE::Actor* a_actor);  // what they sit in or are on the way into
	int                 MarkerOf(RE::Actor* a_actor);     // the place of it they have, -1 none

	RE::TESObjectREFR* Place(RE::TESBoundObject* a_what, const RE::NiPoint3& a_at, float a_heading, bool a_persist = false);  // beside the player, in their cell
	RE::ObjectRefHandle HandleOf(RE::TESObjectREFR* a_ref);
	RE::Actor*     AsActor(const RE::ObjectRefHandle& a_handle);

	void PutAt(RE::Actor* a_actor, const RE::NiPoint3& a_at, float a_heading);
	void GetUp(RE::Actor* a_actor);  // out of the furniture
	int  Caps();                     // the player's
	void GiveCaps(int a_count);
	void TakeCaps(int a_count);

	// the camera free of the player, looking from one point to another; CameraBack gives it back
	void CameraTo(const RE::NiPoint3& a_from, const RE::NiPoint3& a_at, float a_fov = 0.0f);
	float CameraWidth();            // how wide the game's own camera sees, degrees from side to side
	void  LookBehind(bool a_on);    // from a chair she can look round this far only, 90 degrees; on: all the way
	bool  Talking();                // somebody talks to her: until the game has put its own camera for that away too
	void CameraBack();
	void Looking(bool a_on);  // the game's own look control
	bool CameraComes();             // the game is still changing to her body's view; the camera asked for comes with the next CameraTo
	bool SeenFromOutside(bool a_on);  // her own body instead of the view through her eyes, before a camera of ours takes over; off: as it was
	void Fade(bool a_out, float a_seconds);  // the game's own fade of the whole screen to black (Papyrus' Game.FadeOutGame); out stays black until it is faded in again
	void EndFade(RE::Actor* a_actor);  // she is there at once, whatever fading the game had begun
	void Firm(RE::Actor* a_actor, bool a_on);  // nothing pushes him and he doesn't fall: a robot on a solid chair
}
