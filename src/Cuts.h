#pragma once

// A look at somebody at the table through the free camera, for a few seconds: when he raises, goes all in, wins, loses or is out. The plugin decides when; never in the player's own turn.
namespace Cuts
{
	inline std::atomic_bool enabled{ true };

	bool To(RE::TESObjectREFR* a_table, RE::Actor* a_who, int a_place, float a_seconds);  // false: no cuts, or the view isn't hers just now
	struct Before  // where that camera is: beyond the table's middle as he sees it, to one side, over the floor
	{
		float right{ 26.0f }, back{ 54.0f }, up{ 134.0f };
	};
	inline Before winner;
	bool Winner(RE::TESObjectREFR* a_table, RE::Actor* a_who, int a_place, int a_front, float a_seconds);  // from before him: he, his cards and those in the middle; from the side of the place a_front, for which these lie the right way up
	bool On();
	void End();     // back to her own view at once
	void Forget();  // a load
	void Update(float a_seconds);
	void Board(RE::TESObjectREFR* a_table, int a_place, float a_seconds);  // straight down on the cards in the middle, the right way up for this place (Try.h)
	void Own(RE::TESObjectREFR* a_table, RE::Actor* a_me, int a_place, float a_seconds);  // her own face, hands and chips from over the table (Try.h)
	enum class Held
	{
		kNo,
		kCards,  // her two cards from close by, while she lifts them
		kBoard   // the cards in the middle from above
	};
	void Hold(Held a_what);  // in place of the camera that stays, for as long as she holds the button (Try::looksAt); no cuts meanwhile
	Held Holds();
	bool Stays();   // that camera is there
	void Turn(float a_round, float a_up);  // she turns it round the middle of the table, in radians (Try::turns)
	void Goes(float a_round, float a_up);  // the same as a speed, radians a second, until the next Update: the stick
	void Stay(RE::TESObjectREFR* a_table, int a_place);  // the camera that stays while she plays (Try.h), between the cuts
	std::pair<float, std::uint32_t> Lowest();  // the least room the camera had since the last question, 1 = all it wants, and what was in the way (tests)
}
