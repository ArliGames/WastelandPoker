#pragma once

#include <array>
#include <cstdint>
#include <vector>

// The player at the table: sits down, chooses the buy-in, waits for the others, plays, is paid, gets up. The game itself runs in Session; what she sees is in Strip.
namespace Play
{
	enum class Phase
	{
		kAway,    // not at one of our tables
		kChoose,  // sits, chooses the buy-in
		kGather,  // the others are coming
		kPlay,
		kResult   // it is over for her
	};

	void  Update(float a_seconds);  // once a frame
	void  Talking(bool a_on);       // a conversation is open: the buttons and the screen belong to it
	Phase Now();
	int   Stake();                  // the caps she has in the game that is being played, 0 none

	// What she wins is added up, each time as its share of what a full win would have made at that table. Three full wins within a day and the settlers are low on caps: only the lowest buy-in is left,
	// as often as she likes, and what she wins at that counts nothing. A cash game with real caps counts what she takes home less what she put in, in buy-ins, also below 0: up three within a day is the same end
	// (Arli, 2026-12-21: "after a certain point, the settlers run low on caps so you can only play with the lowest buy-in")
	inline constexpr float kFullWinsADay = 3.0f;
	struct Share
	{
		float when{ 0.0f };   // in days since the game began
		float share{ 0.0f };  // 1: a full win, or a buy-in ahead at a cash game (since build 27)
	};

	struct Kept
	{
		std::int32_t stake{ 0 };
		std::int32_t buyIn{ 1 };  // her usual choice, the place in the list
		std::array<float, 3> wins{};  // until build 12: when she won a table. Only read any more; its place in the save stays, the shares have a record of their own
	};
	Kept  Keep();
	void  Forget();                                                 // a load begins
	std::vector<Share> Shares();
	void  Loaded(const Kept& a_kept, const std::vector<Share>& a_shares, const void* a_session);  // a load is done; a_session: Session::Kept of the game that was being played, or null
	void  Won(float a_share, float a_daysAgo);                      // test runs: as if she had won that much, so long ago
	void  Added(int a_caps);  // a cash game: she has put so many more on the table. They leave her pocket here
	bool  RoomForMore();  // a cash game asks before anybody new is asked to the table: not once what she has won within a day and has before her at this table fills the day (the settlers are low on caps)

	bool  Press(const char* a_what);  // test runs: accept, raise, fold, leave, up, down, left, right, add
}
