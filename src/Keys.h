#pragma once

#include <cstdint>
#include <string>

// Which key does what at the table. Using things and walking are the player's own keys, as the game has them; ours beside them (raise, fold, leave...) are fixed letters. Whoever has put one of his own
// on such a letter had no key left for ours (HumanKvas on Nexus, 2026-12-26: "interact" on F was Call, and nothing folded). Then ours takes the key that has become free by it: E, if F uses things.
namespace Keys
{
	enum What : int
	{
		kUse,  // hers, from the game: call, check, play
		kUp,
		kDown,
		kLeft,
		kRight,
		kRaise,  // ours
		kFold,
		kLeave,
		kGetUp,
		kBoard,
		kHands,
		kAdd,
		kAll
	};
	inline constexpr std::uint32_t kMouse = 0x10000;  // and the number of the button

	void          Read();        // what the player has set in the game; when she sits down, and after a menu (she may have changed it there)
	std::uint32_t Of(What a_what);  // Windows' number of the key, or kMouse
	std::string   Name(What a_what);  // as the panel writes it
	std::string   Pair(What a_one, What a_other);  // "W/S"
}
