#include "Keys.h"

#include "Platform.h"

#include <RE/C/ControlMap.h>

#include <algorithm>
#include <array>
#include <atomic>
#include <string_view>

namespace Keys
{
	namespace
	{
		struct Hers
		{
			const char*   event;  // the game's name for it
			std::uint32_t usual;
		};
		constexpr std::array<Hers, 5>          kHers{ { { "Activate", 'E' }, { "Forward", 'W' }, { "Back", 'S' }, { "StrafeLeft", 'A' }, { "StrafeRight", 'D' } } };
		constexpr std::array<std::uint32_t, 7> kOurs{ 'R', 'F', 'T', 0x09, ' ', 'H', 'C' };  // in the order of What: raise, fold, leave, get up (Tab), the board, the list of hands, more caps
		static_assert(kHers.size() + kOurs.size() == kAll);

		// read by whoever handles the buttons, written by the game's thread
		std::array<std::atomic<std::uint32_t>, kAll> g_keys{ 'E', 'W', 'S', 'A', 'D', 'R', 'F', 'T', 0x09, ' ', 'H', 'C' };

		std::uint32_t Set(const RE::ControlMap* a_map, const Hers& a_hers)  // 0: none we could use
		{
			if (!a_map) {
				return a_hers.usual;
			}
			const auto key = a_map->GetMappedKey(a_hers.event, RE::INPUT_DEVICE::kKeyboard);
			if (key > 0 && key < 0xFF) {
				return key;
			}
			const auto button = a_map->GetMappedKey(a_hers.event, RE::INPUT_DEVICE::kMouse);
			return button >= 2 && button <= 7 ? kMouse | button : 0;  // the left one is nothing at the table and the right one her cards; the wheel isn't held
		}

		std::string Written(std::uint32_t a_key)
		{
			if (a_key & kMouse) {
				return std::format("Mouse {}", (a_key & 0xFF) + 1);
			}
			if ((a_key >= 'A' && a_key <= 'Z') || (a_key >= '0' && a_key <= '9')) {
				return std::string(1, static_cast<char>(a_key));
			}
			if (a_key >= 0x60 && a_key <= 0x69) {
				return std::format("Num {}", a_key - 0x60);
			}
			if (a_key >= 0x70 && a_key <= 0x87) {
				return std::format("F{}", a_key - 0x6F);
			}
			switch (a_key) {
			case 0x08: return "Backspace";
			case 0x09: return "Tab";
			case 0x0D: return "Enter";
			case 0x10:
			case 0xA0: return "Shift";
			case 0xA1: return "Right Shift";
			case 0x11:
			case 0xA2: return "Ctrl";
			case 0xA3: return "Right Ctrl";
			case 0x12:
			case 0xA4: return "Alt";
			case 0xA5: return "Right Alt";
			case 0x14: return "Caps Lock";
			case 0x20: return "Space";
			case 0x21: return "Page Up";
			case 0x22: return "Page Down";
			case 0x23: return "End";
			case 0x24: return "Home";
			case 0x25: return "Left";
			case 0x26: return "Up";
			case 0x27: return "Right";
			case 0x28: return "Down";
			case 0x2D: return "Insert";
			case 0x2E: return "Delete";
			case 0x6A: return "Num *";
			case 0x6B: return "Num +";
			case 0x6D: return "Num -";
			case 0x6E: return "Num .";
			case 0x6F: return "Num /";
			default: break;
			}
			const char sign = Platform::SignOf(a_key);  // . , ; and the like lie elsewhere on every keyboard
			return sign ? std::string(1, sign) : std::format("Key {}", a_key);
		}
	}

	void Read()
	{
		const auto                       map = RE::ControlMap::GetSingleton();
		std::array<std::uint32_t, kAll> now{};
		const auto                       taken = [&](std::uint32_t a_key) { return std::ranges::find(now, a_key) != now.end(); };
		// the key itself if nobody has it, else the usual one of whoever has it, and so on: that ends at one that has become free
		const auto free = [&](std::uint32_t a_key) {
			for (std::size_t i = 0; i < kHers.size() && taken(a_key); ++i) {
				const auto by = std::ranges::find(now, a_key) - now.begin();
				if (by >= static_cast<std::ptrdiff_t>(kHers.size())) {
					break;
				}
				a_key = kHers[by].usual;
			}
			for (const char spare : std::string_view{ "GVBNXZUIOJKLP123456789" }) {  // two of hers on one key, or the like
				if (!taken(a_key)) {
					break;
				}
				a_key = static_cast<std::uint32_t>(spare);
			}
			return a_key;
		};
		for (std::size_t i = 0; i < kHers.size(); ++i) {
			now[i] = Set(map, kHers[i]);
		}
		for (std::size_t i = 0; i < kHers.size(); ++i) {
			if (now[i] == 0) {
				now[i] = free(kHers[i].usual);
			}
		}
		for (std::size_t i = 0; i < kOurs.size(); ++i) {
			now[kHers.size() + i] = free(kOurs[i]);
		}
		bool        other = false;
		std::string all;
		for (int i = 0; i < kAll; ++i) {
			other = g_keys[i].exchange(now[i]) != now[i] || other;
			all += (i ? ", " : "") + Written(now[i]);
		}
		if (static bool once = false; other || !once) {
			once = true;
			REX::INFO("keys (use, up, down, left, right, raise, fold, leave, get up, board, hands, add): {}", all);
		}
	}

	std::uint32_t Of(What a_what) { return g_keys[a_what]; }

	std::string Name(What a_what) { return Written(g_keys[a_what]); }

	std::string Pair(What a_one, What a_other) { return Name(a_one) + "/" + Name(a_other); }
}
