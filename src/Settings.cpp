#include "Settings.h"

#include "Cuts.h"
#include "Forms.h"
#include "Glow.h"
#include "Voices.h"

namespace Settings
{
	namespace
	{
		enum Form : std::uint32_t
		{
			kBlindsValue = 0x810,  // GLOB: 0 normal, 1 fast, 2 slow, 3 fixed
			kCutsValue = 0x811,    // GLOB, 1 = on, as the next ones
			kVoicesValue = 0x812,
			kEveningsValue = 0x813,
			kMoneyValue = 0x815,   // 0 caps, 1 chips
			kHandValue = 0x81E,
			kCashValue = 0x826,
			kGlowValue = 0x82E,    // 0 off, 1 on, 2 stronger
			kDeckValue = 0x83F,    // the deck's number
			kDeckCount = 0x8C6,    // how many there are: the menu's, never set here
			kMenu = 0x818,         // TERM
			kDeckMenu = 0x8C7,     // TERM: the menu inside the menu, a line for each deck
			kTerminal = 0x81C,     // TERM: the same menu on a terminal built in the workshop
		};
		// the menu's lines: of those that belong together only the one is shown that says how it is now; picking it goes on to the next
		enum Line : std::uint16_t
		{
			kNormal = 1,
			kFast,
			kSlow,
			kCutsOn,
			kCutsOff,
			kVoicesOn,
			kVoicesOff,
			kEveningsOn,
			kEveningsOff,
			kCaps = 13,  // 10 and 11 were the prizes until build 9, 12 is the text
			kChips,
			kFixed,
			kHandOn,
			kHandOff,
			kCashOn,
			kCashOff,
			kGlowOn,
			kGlowStrong,
			kGlowOff
		};
		// in the co-save, 0 = as it comes; only ever add at the end
		enum Bit : std::uint32_t
		{
			kBitFast = 1 << 0,
			kBitSlow = 1 << 1,
			kBitNoCuts = 1 << 2,
			kBitNoVoices = 1 << 3,
			kBitNoEvenings = 1 << 4,
			kBitOnce = 1 << 5,  // the winner takes all, until build 9; not used again
			kBitChips = 1 << 6,
			kBitHand = 1 << 8,  // her hand on the screen (build 19); off as it comes
			kBitCash = 1 << 9,  // a cash game, chosen, in builds 23 to 27; not used again
			kBitGlowStrong = 1 << 11,
			kBitNoGlow = 1 << 12,
			kBitNoCash = 1 << 10,  // no cash game, chosen. As it comes it is one since build 28 (Arli, 2026-12-22: "Let's make caps and the cash game the default in the settings"), in older saves too
			kBitDeck = 1 << 16,  // five bits from here on: the deck's number
			kBitNormal = 1 << 7  // blinds that go up every 6 hands, chosen. Until build 12 that was how it came, with no bit: such saves have fixed ones now (Arli, 2026-12-21: "Yes, keep the blinds fixed by default")
		};
		constexpr std::uint32_t    kDecks = 31 * kBitDeck;
		constexpr std::uint16_t    kInUse = 100;  // in the menu of the decks: line 1 and on choose the deck 0 and on, 101 and on is the one in use
		constexpr std::uint32_t    kBlinds = kBitFast | kBitSlow | kBitNormal;
		std::atomic<std::uint32_t> g_state{ 0 };  // the menu runs on the interface's thread
		std::atomic<std::uint32_t> g_menu{ 0 };
		std::atomic<std::uint32_t> g_decks{ 0 };
		std::atomic<std::uint32_t> g_terminal{ 0 };  // the workshop's settings terminal (Arli, 2026-12-20: "Both"), the same lines

		void Show()
		{
			const auto now = g_state.load();
			const auto set = [](std::uint32_t a_form, float a_value) {
				if (const auto value = Forms::Find<RE::TESGlobal>(a_form)) {
					value->value = a_value;
				}
			};
			set(kBlindsValue, now & kBitFast ? 1.0f : now & kBitSlow ? 2.0f : now & kBitNormal ? 0.0f : 3.0f);
			set(kCutsValue, now & kBitNoCuts ? 0.0f : 1.0f);
			set(kVoicesValue, now & kBitNoVoices ? 0.0f : 1.0f);
			set(kEveningsValue, now & kBitNoEvenings ? 0.0f : 1.0f);
			set(kMoneyValue, now & kBitChips ? 1.0f : 0.0f);
			set(kHandValue, now & kBitHand ? 1.0f : 0.0f);
			set(kCashValue, now & kBitNoCash ? 0.0f : 1.0f);
			set(kGlowValue, now & kBitNoGlow ? 0.0f : now & kBitGlowStrong ? 2.0f : 1.0f);
			set(kDeckValue, static_cast<float>(Deck()));
			Cuts::enabled = !(now & kBitNoCuts);
			Glow::strength = now & kBitNoGlow ? 0 : now & kBitGlowStrong ? 2 : 1;
			Voices::enabled = !(now & kBitNoVoices);
		}

		// what the game sends when a line of any terminal or holotape is picked, before it draws the list again
		struct LineRun
		{
			void*              callback;  // 00
			RE::TESObjectREFR* terminal;  // 08, none in the Pip-Boy
			std::uint32_t      menu;      // 10, the terminal's number
			std::uint16_t      line;      // 14
		};
		static_assert(sizeof(LineRun) == 0x18);

		class LineSink final : public RE::BSTEventSink<LineRun>
		{
		public:
			RE::BSEventNotifyControl ProcessEvent(const LineRun& a_event, RE::BSTEventSource<LineRun>*) override
			{
				auto now = g_state.load();
				if (g_decks && a_event.menu == g_decks) {
					if (a_event.line >= 1 && a_event.line <= 32) {
						g_state = (now & ~kDecks) | (a_event.line - 1) * kBitDeck;
						Show();
						REX::INFO("settings: deck {} picked, settings {:X}", a_event.line - 1, g_state.load());
					}
					return RE::BSEventNotifyControl::kContinue;
				}
				if (!g_menu || (a_event.menu != g_menu && a_event.menu != g_terminal)) {
					return RE::BSEventNotifyControl::kContinue;
				}
				switch (a_event.line) {
				case kFixed: now = (now & ~kBlinds) | kBitSlow; break;
				case kSlow: now = (now & ~kBlinds) | kBitNormal; break;
				case kNormal: now = (now & ~kBlinds) | kBitFast; break;
				case kFast: now &= ~kBlinds; break;
				case kCutsOn: now |= kBitNoCuts; break;
				case kCutsOff: now &= ~kBitNoCuts; break;
				case kVoicesOn: now |= kBitNoVoices; break;
				case kVoicesOff: now &= ~kBitNoVoices; break;
				case kEveningsOn: now |= kBitNoEvenings; break;
				case kEveningsOff: now &= ~kBitNoEvenings; break;
				case kCaps: now |= kBitChips; break;
				case kChips: now &= ~kBitChips; break;
				case kHandOn: now &= ~kBitHand; break;
				case kHandOff: now |= kBitHand; break;
				case kCashOn: now |= kBitNoCash; break;
				case kCashOff: now &= ~kBitNoCash; break;
				// STRONG, NORMAL, OFF and round again (Arli, 2026-12-25)
				case kGlowStrong: now &= ~(kBitGlowStrong | kBitNoGlow); break;
				case kGlowOn: now |= kBitNoGlow; break;
				case kGlowOff: now = (now & ~kBitNoGlow) | kBitGlowStrong; break;
				default: return RE::BSEventNotifyControl::kContinue;
				}
				g_state = now;
				Show();
				REX::INFO("settings: line {} picked, settings {:X}", a_event.line, now);
				return RE::BSEventNotifyControl::kContinue;
			}
		};
	}

	int  HandsPerLevel() { return g_state & kBitFast ? 3 : g_state & kBitSlow ? 10 : g_state & kBitNormal ? 6 : 0; }
	bool Cuts() { return !(g_state & kBitNoCuts); }
	bool Voices() { return !(g_state & kBitNoVoices); }
	bool Evenings() { return !(g_state & kBitNoEvenings); }
	bool HandOnScreen() { return (g_state & kBitHand) != 0; }
	bool Caps() { return !(g_state & kBitChips); }
	bool Cash() { return !(g_state & kBitNoCash); }

	int  Deck()
	{
		const int  deck = static_cast<int>((g_state & kDecks) / kBitDeck);
		const auto count = Forms::Find<RE::TESGlobal>(kDeckCount);
		return count && deck < static_cast<int>(count->value) ? deck : 0;  // a save from a later build with more of them: the first one, and the choice is kept
	}

	void Register()
	{
		static LineSink sink;
		const auto      menu = Forms::Find<RE::BGSTerminal>(kMenu);
		if (!menu || g_menu) {
			return;
		}
		g_menu = menu->GetFormID();
		if (const auto terminal = Forms::Find<RE::BGSTerminal>(kTerminal)) {
			g_terminal = terminal->GetFormID();
		}
		if (const auto decks = Forms::Find<RE::BGSTerminal>(kDeckMenu)) {
			g_decks = decks->GetFormID();
		}
		static REL::Relocation<RE::BSTEventSource<LineRun>* (*)()> source{ REL::ID(2201884) };
		source()->RegisterSink(&sink);
		Show();
	}

	std::uint32_t Saved() { return g_state; }

	void Restore(std::uint32_t a_saved)
	{
		g_state = a_saved & (kBlinds | kBitNoCuts | kBitNoVoices | kBitNoEvenings | kBitChips | kBitHand | kBitNoCash | kBitGlowStrong | kBitNoGlow | kDecks);
		Show();
	}
}
