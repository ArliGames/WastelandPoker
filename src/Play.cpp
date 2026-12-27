#include "Play.h"

#include "Cuts.h"
#include "Engine.h"
#include "Evenings.h"
#include "Forms.h"
#include "Guests.h"
#include "Hush.h"
#include "Keys.h"
#include "Places.h"
#include "Platform.h"
#include "Session.h"
#include "Settings.h"
#include "Strip.h"
#include "Try.h"

#include <mutex>
#include <numeric>

namespace Play
{
	namespace
	{
		enum class Key
		{
			kNone = -1,
			kAccept,
			kRaise,
			kFold,
			kLeave,
			kUp,
			kDown,
			kLeft,
			kRight,
			kCards,  // held: her own cards, the board (Try::looksAt)
			kBoard,
			kBack,  // gets up, calls it off; does nothing while she plays, but the game doesn't get it either
			kHands,  // held: the list of possible hands (Try::list)
			kAdd,    // a cash game: more caps before her with the next hand
			kUpOn,   // up or down, held and going on by itself
			kDownOn,
			kNothing  // kept from the game, and nothing of ours: the left mouse button (attack), Q (VATS)
		};
		constexpr const char* kNames[]{ "accept", "raise", "fold", "leave", "up", "down", "left", "right", "cards", "board", "back", "hands", "add" };
		constexpr int         kBuyIns[]{ 50, 100, 250, 500, 1000 };
		constexpr int         kStartChips = Session::Setup{}.startChips;
		constexpr float       kPatience = 60.0f;  // how long the others may take to come
		constexpr float       kFade = 1.0f, kBlack = 1.0f, kSeatedIn = 6.0f;  // Try::fadeIn: seconds of fading, of black at least, and how long all may take to sit
		constexpr float       kView = 0.42f;      // how far down she looks when she sits down, radians

		struct State
		{
			Phase               phase{ Phase::kAway };
			RE::ObjectRefHandle table;
			int                 buyIn{ 1 };   // which of kBuyIns
			int                 others{ 0 };  // who could be asked, while choosing
			float               waited{ 0.0f };
			int                 stake{ 0 };
			bool                leaving{ false };  // she is being asked whether she means it
			int                 raiseTo{ 0 };
			bool                myTurn{ false };
			int                 place{ 0 }, won{ 0 };
			std::string         said;
			bool        low{ false };    // the settlers' caps, when she sat down to choose: only the lowest buy-in is left
			int         entrants{ 0 };   // who began this game
			bool        cash{ false };   // it is a cash game (Session::Setup::cash)
			int         again{ 0 };      // a cash game: what buying back in costs, the buy-in she sat down with. stake: all she has put in
			bool        real{ false };   // with real caps: what lies before her is what it says (Session::Real)
			bool        buying{ false };  // she buys back in with the next hand
			bool        faded{ false };  // the screen is black while the others are put on their chairs (Try::fadeIn)
			bool        placed{ false };
		};
		State g;

		std::mutex       g_lock;
		std::vector<Key> g_pressed;
		Key              g_held{ Key::kNone };
		float            g_heldFor{ 0.0f };
		Key              g_looks{ Key::kNone };  // kCards or kBoard, as long as it is held
		bool             g_lists{ false };       // the list of possible hands is open: its button is held
		Key              g_under{ Key::kNone };  // the other one, held before it and still
		RE::NiPoint2     g_mouse, g_stick;  // how far the mouse went since the last frame, and how the right stick is held
		double           g_stickAt{ -1.0 };  // when the game last said so

		// a game that was being played when the game was saved, until everybody is back on their chairs
		struct Waiting
		{
			bool          on{ false };
			Session::Kept game;
			int           stake{ 0 };
			float         for_{ 0.0f };
			bool          shown{ false };
		};
		Waiting g_waiting;

		bool g_sat{ true };  // she sat there already: the choice comes only when she sits down, not again right after she has got up from a game

		std::vector<Share> g_shares;  // what she has won in the last 24 hours. The settlers' buy-ins come from nowhere, so without an end to it the table would print caps (docs\DESIGN.md)

		float Today()  // days since the game began
		{
			const auto calendar = RE::Calendar::GetSingleton();
			return calendar && calendar->gameDaysPassed ? calendar->gameDaysPassed->value : 0.0f;
		}

		float WonLately()
		{
			const float now = Today();
			std::erase_if(g_shares, [&](const Share& s) { return now - s.when >= 1.0f || now < s.when; });
			return std::accumulate(g_shares.begin(), g_shares.end(), 0.0f, [](float a_sum, const Share& s) { return a_sum + s.share; });
		}

		bool Low() { return WonLately() > kFullWinsADay - 0.001f; }

		void Win(float a_share, float a_when)
		{
			WonLately();  // the old ones go
			if (g_shares.size() >= 100) {  // small ones without end: the two oldest become one
				g_shares[1].share += g_shares[0].share;
				g_shares.erase(g_shares.begin());
			}
			g_shares.push_back({ a_when, a_share });
			REX::INFO("won {:.3f} of a full win; within a day {:.3f} of {:.0f}", a_share, WonLately(), kFullWinsADay);
		}

		// ---------------------------------------------------------------- what she presses

		Key Does(Keys::What a_what)  // a key of the keyboard, at this moment
		{
			const bool play = g.phase == Phase::kPlay;
			switch (a_what) {
			case Keys::kUse: return Key::kAccept;
			case Keys::kUp: return Key::kUp;
			case Keys::kDown: return Key::kDown;
			case Keys::kLeft: return Key::kLeft;
			case Keys::kRight: return Key::kRight;
			case Keys::kRaise: return Key::kRaise;
			case Keys::kFold: return play ? Key::kFold : Key::kNone;  // F (Arli, 2026-12-21: "Move to F for now"; Tab until build 9)
			case Keys::kGetUp: return Key::kBack;
			case Keys::kLeave: return Key::kLeave;
			case Keys::kBoard: return play && Try::looksAt ? Key::kBoard : Key::kNothing;  // as in Red Dead Redemption 2 on PC (Arli, 2026-12-21: "Yes, change the keys to match RDR2"); until build 12 Space was her cards and Q the board
			case Keys::kHands: return play && Try::list ? Key::kHands : Key::kNone;
			case Keys::kAdd: return play && g.real ? Key::kAdd : Key::kNone;
			default: return Key::kNone;
			}
		}

		Key KeyOf(const RE::ButtonEvent& a_event)
		{
			const auto code = static_cast<std::uint32_t>(a_event.idCode);
			if (*a_event.device == RE::INPUT_DEVICE::kGamepad) {
				switch (code) {
				case 0x1000: return Key::kAccept;  // A
				case 0x4000: return Key::kRaise;   // X
				case 0x2000: return g.phase == Phase::kPlay && !g.leaving ? Key::kFold : Key::kBack;    // B
				case 0x8000: return Key::kLeave;   // Y
				case 0x0100: return g.phase == Phase::kPlay && Try::list ? Key::kHands : Key::kNone;  // the left shoulder button
				case 0x0200: return g.phase == Phase::kPlay && g.real ? Key::kAdd : Key::kNone;  // the right one
				case 0x0001: return Key::kUp;
				case 0x0002: return Key::kDown;
				case 0x0004: return Key::kLeft;
				case 0x0008: return Key::kRight;
				case 0x0009: return g.phase == Phase::kPlay && Try::looksAt ? Key::kCards : Key::kNone;  // the left trigger, the right one
				case 0x000A: return g.phase == Phase::kPlay && Try::looksAt ? Key::kBoard : Key::kNone;
				default: return Key::kNone;
				}
			}
			if (*a_event.device == RE::INPUT_DEVICE::kMouse && Keys::Of(Keys::kUse) == (Keys::kMouse | code)) {
				return Key::kAccept;
			}
			if (*a_event.device == RE::INPUT_DEVICE::kMouse) {  // the buttons themselves, wherever aiming lies: the tab says "Right Mouse"
				return code == 1 ? (g.phase == Phase::kPlay && Try::looksAt ? Key::kCards : Key::kNothing) : code == 0 ? Key::kNothing : Key::kNone;
			}
			if (*a_event.device != RE::INPUT_DEVICE::kKeyboard) {
				return Key::kNone;
			}
			for (int i = 0; i < Keys::kAll; ++i) {
				if (code == Keys::Of(static_cast<Keys::What>(i))) {
					return Does(static_cast<Keys::What>(i));
				}
			}
			const std::string_view name{ a_event.QRawUserEvent().c_str() };  // a second key the player has for using things and for walking
			if (name == "Activate"sv || code == 0x0D) {
				return Key::kAccept;
			}
			if (name == "Forward"sv || code == 0x26) {
				return Key::kUp;
			}
			if (name == "Back"sv || code == 0x28) {
				return Key::kDown;
			}
			if (name == "StrafeLeft"sv || code == 0x25) {
				return Key::kLeft;
			}
			if (name == "StrafeRight"sv || code == 0x27) {
				return Key::kRight;
			}
			return code == 'Q' ? Key::kNothing : Key::kNone;
		}

		// The first to be asked in the game's list for buttons: while she is at the table, those of the strip are kept from everything else. The view, Esc and the rest go on as always.
		class Buttons final : public RE::BSInputEventUser
		{
		public:
			bool ShouldHandleEvent(const RE::InputEvent* a_event) override
			{
				if (!a_event) {
					return false;
				}
				const auto type = *a_event->eventType;
				if (type == RE::INPUT_EVENT_TYPE::kButton) {  // what was pressed at the table stays ours until it is let go: getting up with the right mouse button down she would aim
					const auto button = static_cast<const RE::ButtonEvent*>(a_event);
					const auto same = std::ranges::find(_down, Which(*button));
					if (same != _down.end() && button->QJustPressed()) {
						_down.erase(same);  // let go while a menu was open: we never heard of it
					} else if (same != _down.end()) {
						return true;
					}
				}
				if (g.phase == Phase::kAway) {
					return false;
				}
				if (Try::turns && Cuts::Stays() && (type == RE::INPUT_EVENT_TYPE::kMouseMove || (type == RE::INPUT_EVENT_TYPE::kThumbstick && static_cast<const RE::ThumbstickEvent*>(a_event)->idCode == RE::ThumbstickEvent::kRight))) {
					const auto screen = RE::UI::GetSingleton();
					return screen && !screen->menuMode && !(Try::talks && Engine::Talking());  // whoever talks to her has to be looked at, or no answers come: the view is hers then (talk4, 2026-12-21)
				}
				if (type != RE::INPUT_EVENT_TYPE::kButton) {
					return false;
				}
				const auto ui = RE::UI::GetSingleton();
				return ui && !ui->menuMode && !Engine::Talking() && KeyOf(*static_cast<const RE::ButtonEvent*>(a_event)) != Key::kNone;
			}

			void OnMouseMoveEvent(const RE::MouseMoveEvent* a_event) override
			{
				const std::scoped_lock lock(g_lock);
				g_mouse.x += static_cast<float>(a_event->mouseInputX);
				g_mouse.y += static_cast<float>(a_event->mouseInputY);
				const_cast<RE::MouseMoveEvent*>(a_event)->handled = RE::InputEvent::HANDLED_RESULT::kStop;
			}

			void OnThumbstickEvent(const RE::ThumbstickEvent* a_event) override
			{
				const std::scoped_lock lock(g_lock);
				g_stick = { a_event->xValue, a_event->yValue };
				g_stickAt = Platform::NowSeconds();
				const_cast<RE::ThumbstickEvent*>(a_event)->handled = RE::InputEvent::HANDLED_RESULT::kStop;
			}

			void OnButtonEvent(const RE::ButtonEvent* a_event) override
			{
				const auto             key = KeyOf(*a_event);
				const std::scoped_lock lock(g_lock);
				if (a_event->QJustPressed()) {
					_down.push_back(Which(*a_event));
				} else if (!a_event->QPressed()) {
					std::erase(_down, Which(*a_event));
				}
				if (key == Key::kNone || key == Key::kNothing) {
				} else if (key == Key::kHands) {
					g_lists = a_event->QPressed();
				} else if (key == Key::kCards || key == Key::kBoard) {
					if (a_event->QJustPressed()) {
						g_under = g_looks == key ? Key::kNone : g_looks;
						g_looks = key;
					} else if (!a_event->QPressed()) {
						if (g_looks == key) {
							g_looks = std::exchange(g_under, Key::kNone);
						} else if (g_under == key) {
							g_under = Key::kNone;
						}
					}
				} else if (a_event->QJustPressed()) {
					g_pressed.push_back(key);
					g_held = key;
					g_heldFor = 0.0f;
				} else if (!a_event->QPressed() && g_held == key) {
					g_held = Key::kNone;
				}
				const_cast<RE::ButtonEvent*>(a_event)->handled = RE::InputEvent::HANDLED_RESULT::kStop;
			}

		private:
			static std::uint64_t Which(const RE::ButtonEvent& a_event) { return static_cast<std::uint64_t>(*a_event.device) << 32 | static_cast<std::uint32_t>(a_event.idCode); }

			std::vector<std::uint64_t> _down;
		};

		std::atomic<float> g_uses{ -1.0f };  // seconds since she used a table, below 0: she didn't

		class Uses final : public RE::BSTEventSink<RE::TESActivateEvent>
		{
		public:
			RE::BSEventNotifyControl ProcessEvent(const RE::TESActivateEvent& a_event, RE::BSTEventSource<RE::TESActivateEvent>*) override
			{
				if (a_event.actionRef.get() == RE::PlayerCharacter::GetSingleton() && a_event.objectActivated && Forms::IsTable(a_event.objectActivated->GetObjectReference())) {
					g_uses = 0.0f;
				}
				return RE::BSEventNotifyControl::kContinue;
			}
		};

		// Every seat, the game's own chairs too, is entered from a spot behind it, about 55 from the seat. With a wall there the game does nothing and says nothing (tight1 to tight3, 2026-12-21):
		// in a small shack SIT seemed not to work
		void NoWayIn(RE::PlayerCharacter* a_me, float a_seconds)
		{
			static bool joined = false;
			if (!joined) {
				static Uses uses;
				if (const auto source = RE::TESActivateEvent::GetEventSource()) {
					source->RegisterSink(&uses);
					joined = true;
				}
			}
			if (g_uses < 0.0f) {
				return;
			}
			if (Engine::Sitting(a_me) != RE::SIT_SLEEP_STATE::kNormal || a_me->IsInCombat() || RE::PowerArmor::ActorInPowerArmor(*a_me)) {
				g_uses = -1.0f;
				return;
			}
			g_uses = g_uses + a_seconds;
			if (g_uses > 1.2f) {
				g_uses = -1.0f;
				REX::INFO("no way to the chair");
				RE::SendHUDMessage::ShowHUDMessage("There isn't enough room behind this chair to sit down.", nullptr, false, false);
			}
		}

		void JoinButtons()
		{
			static bool joined = false;
			const auto  controls = RE::MenuControls::GetSingleton();
			if (joined || !controls) {
				return;
			}
			static const auto buttons = new Buttons;
			controls->RegisterHandler(buttons);
			auto& list = controls->handlers;  // to the front: what it keeps must not have been used before
			for (auto i = list.size(); i-- > 1;) {
				if (list[i] == buttons) {
					std::swap(list[i], list[i - 1]);
				}
			}
			joined = true;
			REX::INFO("buttons: {} in the game's list, ours {}", list.size(), !list.empty() && list[0] == buttons ? "first" : "NOT first");
		}

		// walking, jumping, sneaking and fighting off while she sits at a game: any of them would make her get up (the motorcycle mod's way, proven there)
		void Walking(bool a_on)
		{
			static bool off = false;
			const auto  pc = RE::PlayerControls::GetSingleton();
			if (!pc || off == !a_on) {
				return;
			}
			int found = 0;
			for (void* const handler : { static_cast<void*>(pc->movementHandler), static_cast<void*>(pc->sprintHandler), static_cast<void*>(pc->autoMoveHandler), static_cast<void*>(pc->jumpHandler),
					 static_cast<void*>(pc->sneakHandler), static_cast<void*>(pc->attackHandler), static_cast<void*>(pc->meleeThrowHandler), static_cast<void*>(pc->readyWeaponHandler),
					 static_cast<void*>(pc->activateHandler) }) {
				if (handler && *reinterpret_cast<void**>(static_cast<std::byte*>(handler) + 0x10) == &pc->data) {  // a player's handler points back at the controls: only touched if it does
					reinterpret_cast<RE::BSInputEventUser*>(handler)->inputEventHandlingEnabled = a_on;
					++found;
				}
			}
			pc->data.moveInputVec = { 0.0f, 0.0f };
			pc->data.autoMove = false;
			off = !a_on;
			REX::INFO("walking and fighting {} ({} of 9)", a_on ? "on" : "off", found);
		}

		void Sound(const char* a_name) { RE::UIUtils::PlayMenuSound(a_name); }
		void More(const char* a_name)  // those that came with the sounds of the caps (Try::sounds)
		{
			if (Try::sounds > 0) {
				Sound(a_name);
			}
		}
		void Amount(bool a_up)  // a buy-in or a bet higher or lower, as the slider when trading. Not the sound of her turn coming, that must be known by itself
		{
			static double last = 0.0;
			if (Try::sounds <= 0) {
				return;
			}
			if (const double now = Platform::NowSeconds(); now - last > 0.07) {  // a key held down runs faster than that
				last = now;
				Sound(a_up ? "UIBarterHorizontalRight" : "UIBarterHorizontalLeft");
			}
		}

		std::string Dots(int a_number)  // 1,480
		{
			std::string s = std::to_string(a_number);
			for (int i = static_cast<int>(s.size()) - 3; i > 0; i -= 3) {
				s.insert(static_cast<std::size_t>(i), ",");
			}
			return s;
		}

		const char* Ordinal(int a_place)
		{
			constexpr const char* names[]{ "", "first", "second", "third", "fourth", "fifth", "sixth" };
			return names[std::clamp(a_place, 0, 6)];
		}

		// ---------------------------------------------------------------- steps

		void Go(Phase a_phase)
		{
			if (g.faded && a_phase != Phase::kGather) {  // whichever way the gathering ends: the picture comes back
				Engine::Fade(false, kFade);
				g.faded = false;
			}
			g.phase = a_phase;
			g.waited = 0.0f;
			g.leaving = false;
			g.myTurn = false;
			g.said.clear();
			const std::scoped_lock lock(g_lock);
			g_pressed.clear();
			g_held = Key::kNone;
			g_lists = false;
		}

		void Away()
		{
			Go(Phase::kAway);
			Cuts::Forget();  // the camera that stays is for as long as she sits here; nothing ended it and it stayed over the table (gone3, 2026-12-20)
			Strip::Show(false);
			Walking(true);
		}

		// she gives up her place. What her chips were worth has been paid before (CashIn)
		void Quit(const char* a_why)
		{
			REX::INFO("the player stops playing: {}", a_why);
			if (Session::On()) {
				Session::Stop(a_why);
			}
			Guests::SendAway();
			g.stake = 0;
		}

		void Choosing()
		{
			Go(Phase::kChoose);
			g.others = static_cast<int>(Guests::Free(g.table.get().get(), Poker::kSeats - 1).size());
			const int caps = Engine::Caps();
			while (g.buyIn > 0 && kBuyIns[g.buyIn] > caps) {
				--g.buyIn;
			}
			g.low = Low();
			REX::INFO("to choose: she has won {:.3f} of {:.0f} full wins within a day, it is day {:.3f}{}", WonLately(), kFullWinsADay, Today(), g.low ? ": only the lowest buy-in" : "");
			Strip::Show(true);
			Walking(false);
			RE::SitWaitMenu::OnExitFurniture();  // the game's "Wait" for anyone who sits: it stands where our buttons are, and nobody waits an hour in the middle of a game
		}

		int Price() { return kBuyIns[g.low ? 0 : g.buyIn]; }  // her own choice is there again when they have caps again

		int Worth(int a_chips) { return g.real ? std::max(0, a_chips) : Poker::Game::Worth(a_chips, kStartChips, g.stake); }

		// her chips against caps: however the game ends for her, she is paid here and only here
		int CashIn(int a_chips, const char* a_why)
		{
			const int caps = Worth(a_chips);
			REX::INFO("{} {} for {} put in are worth {} caps: {}", a_chips, g.real ? "caps on the table" : "chips", g.stake, caps, a_why);
			Engine::GiveCaps(caps);
			if (g.real) {
				if (g.again > kBuyIns[0] && caps != g.stake) {
					Win(static_cast<float>(caps - g.stake) / static_cast<float>(g.again), Today());
				}
			} else if (g.stake > kBuyIns[0] && caps > g.stake && g.entrants > 1) {
				Win(static_cast<float>(caps - g.stake) / static_cast<float>((g.entrants - 1) * g.stake), Today());
			}
			g.stake = 0;
			return caps;
		}

		void Paid(int a_place)
		{
			const auto& rules = Session::Rules();
			const int   entrants = rules.Entrants(), me = Session::PlayerPlace();
			g.place = a_place;
			REX::INFO("the player finishes {} of {}", Ordinal(a_place), entrants);
			g.won = CashIn(a_place == 1 && me >= 0 ? rules.At(me).chips : 0, "it is over for her");  // what really lies there: some may have bought in twice
		}

		void Choose(Key a_key)
		{
			const int caps = Engine::Caps();
			const bool less = a_key == Key::kLeft || a_key == Key::kDown || a_key == Key::kDownOn;
			if (less || a_key == Key::kRight || a_key == Key::kUp || a_key == Key::kUpOn) {
				const int to = std::clamp(g.buyIn + (less ? -1 : 1), 0, static_cast<int>(std::size(kBuyIns)) - 1);
				if (g.low) {
					g.said.clear();
					More("UIMenuInactive");
				} else if (to != g.buyIn && kBuyIns[to] <= caps) {
					const bool up = to > g.buyIn;
					g.buyIn = to;
					g.said.clear();
					Try::sounds > 0 ? Amount(up) : Sound("UIMenuPrevNext");
				} else if (to != g.buyIn) {
					More("UIMenuInactive");
				}
			} else if (a_key == Key::kAccept) {
				const auto table = g.table.get();
				const auto who = Guests::Free(table.get(), Poker::kSeats - 1);
				g.others = static_cast<int>(who.size());
				if (who.empty() || Price() > caps) {
					Sound(Try::sounds > 0 ? "UIMenuInactive" : "UIMenuCancel");
					g.said = who.empty() ? "" : "You don't have enough caps.";
					return;
				}
				Sound("UIMenuOK");
				Evenings::Over();  // those who were playing among themselves stay and play with her
				Guests::Call(table.get(), who);
				if (Try::fadeIn) {
					Engine::Fade(true, kFade);
					g.faded = true;
					g.placed = false;
				}
				Go(Phase::kGather);
			} else if (a_key == Key::kBack || a_key == Key::kFold || a_key == Key::kLeave) {
				Sound("UIMenuCancel");
				Away();
				Engine::GetUp(RE::PlayerCharacter::GetSingleton());
			}
		}

		void Gather(Key a_key, float a_seconds)
		{
			if (a_key == Key::kBack || a_key == Key::kFold || a_key == Key::kLeave) {
				Sound("UIMenuCancel");
				Guests::SendAway();
				Choosing();
				return;
			}
			g.waited += a_seconds;
			const auto table = g.table.get();
			if (g.faded && !g.placed && g.waited >= kFade) {  // black now: one after the other they are put on their chairs
				g.placed = Guests::SeatNext(table.get(), a_seconds);
			}
			const int seated = Guests::Seated(table.get()), coming = Guests::Called();
			if (g.faded && (!g.placed || g.waited < kFade + kBlack) && g.waited < kFade + kSeatedIn) {
				return;  // black for a moment at least, and until all have been brought to their chairs: it hides that, not how a robot then sits down (Arli, 2026-12-22)
			}
			if (seated < coming && g.waited < (g.faded ? kFade + kSeatedIn : kPatience)) {
				return;
			}
			const int price = Price();
			if (seated == 0 || Engine::Caps() < price) {
				Guests::SendAway();
				Choosing();
				g.said = seated == 0 ? "Nobody came." : "You don't have enough caps.";
				return;
			}
			Session::Setup setup;
			setup.buyIn = price;
			setup.backs = Try::buyBack ? 1 : 0;
			setup.cash = Settings::Cash();
			setup.handsPerLevel = setup.cash ? 0 : Settings::HandsPerLevel();  // a cash game's blinds never go up
			if (setup.cash && !Try::oldCash) {
				setup.startChips = price;  // real caps (Arli, 2026-12-22: "Build as proposed")
			}
			if (!Session::Start(table.get(), setup) || Session::PlayerPlace() < 0) {
				Quit("the game couldn't begin");
				Choosing();
				return;
			}
			Engine::TakeCaps(price);
			g.stake = g.again = price;
			g.cash = setup.cash;
			g.real = Session::Real();
			g.buying = false;
			g.entrants = Session::FirstEntrants();
			Go(Phase::kPlay);
		}

		void MyTurn(Key a_key)
		{
			const auto may = Session::Rules().Choices();
			const int  step = Session::Rules().Step(), big = Session::Rules().Now().big;
			if (!g.myTurn) {
				g.myTurn = true;
				g.raiseTo = may.minTo;
				Sound("UIMenuPrevNext");
			}
			const auto whole = [&](int a_to) { return std::clamp(a_to / step * step, may.minTo, may.maxTo); };
			switch (a_key) {
			case Key::kAccept:
				g.myTurn = !Session::Choose(may.canCheck ? Poker::Move::kCheck : Poker::Move::kCall);
				More(g.myTurn ? "UIMenuInactive" : "UIMenuOK");
				break;
			case Key::kRaise:
				if (may.maxTo > 0) {
					g.myTurn = !Session::Choose(Poker::Move::kRaise, g.raiseTo);
				}
				More(g.myTurn ? "UIMenuInactive" : "UIMenuOK");
				break;
			case Key::kFold:
				if (!may.canCheck) {
					g.myTurn = !Session::Choose(Poker::Move::kFold);
				}
				More(g.myTurn ? "UIMenuInactive" : "UIMenuCancel");
				break;
			case Key::kUp:
			case Key::kDown:
			case Key::kUpOn:
			case Key::kDownOn:
				if (may.maxTo > 0) {
					const int before = g.raiseTo;
					const int to = whole(g.raiseTo + (a_key == Key::kUp || a_key == Key::kUpOn ? big : -big));
					if (a_key == Key::kUpOn && to >= may.maxTo) {
						break;  // held down it stops before all in: that takes a press of its own
					}
					g.raiseTo = to;
					if (g.raiseTo != before) {
						Amount(g.raiseTo > before);
					}
				}
				break;
			default:
				break;
			}
		}

		// the game can't go on and it isn't her doing: what she has bet in a hand nobody has won yet is hers again (Arli, 2026-12-21: "an attack should pay what my stack is worth")
		std::string BrokeUp(int a_chips, const char* a_why)
		{
			const int caps = CashIn(a_chips, a_why);
			return caps > 0 ? std::format("The poker game broke up. You get {} caps{}.", Dots(caps), g.real ? " back" : " for your chips") : "The poker game broke up.";
		}

		// Loaded in the middle of a game: the table and the people need a moment to be there again
		void GoOn(float a_seconds)
		{
			auto& w = g_waiting;
			w.for_ += a_seconds;
			const auto table = RE::TESForm::GetFormByID<RE::TESObjectREFR>(w.game.table);
			const auto me = RE::PlayerCharacter::GetSingleton();
			int        missing = 0, coming = 0, all = 0;  // coming: still has his place in our quest and will walk to it by himself
			for (int i = 0; i < Poker::kSeats; ++i) {
				if (!w.game.Plays(i)) {
					continue;
				}
				++all;
				const auto who = i == w.game.player ? me : RE::TESForm::GetFormByID<RE::Actor>(w.game.who[i]);
				if (table && Guests::AtTable(who, table)) {
					continue;
				}
				if (who && who != me && Guests::Stands(who) && !who->IsDead(true) && who->Get3D() && table && table->Get3D()) {  // the game knows which place is his, he himself doesn't
					Guests::PutRobot(who, table, i);
					continue;
				}
				++missing;
				coming += who && who != me && !who->IsDead(true) && !who->IsDisabled() && !who->IsDeleted() ? 1 : 0;
			}
			const bool sits = table && table->Get3D() && Guests::AtTable(me, table);
			if (sits ? coming > 0 && w.for_ < kPatience : w.for_ < 4.0f) {
				if (sits && w.for_ > 1.5f) {  // not for a glance when all of them are there at once
					if (!w.shown) {
						w.shown = true;
						RE::SitWaitMenu::OnExitFurniture();
						Strip::Show(true);
						for (int i = 0; i < Poker::kSeats; ++i) {
							const auto who = i == w.game.player ? me : RE::TESForm::GetFormByID<RE::Actor>(w.game.who[i]);
							if (w.game.Plays(i) && !Guests::AtTable(who, table)) {
								const auto in = Engine::FurnitureOf(who);
								REX::INFO("not back at the table: place {}, {:08X}, 3D {}, dead {}, furniture {:08X}, sitting {}, {:.0f} away", i, who ? who->GetFormID() : 0, who && who->Get3D() ? "yes" : "no",
									who && who->IsDead(true), in ? in->GetFormID() : 0, who ? static_cast<int>(Engine::Sitting(who)) : -1, who ? (who->data.location - table->data.location).Length() : 0.0f);
							}
						}
					}
					Strip::View v;
					v.line = "Waiting for the others";
					v.facts[0] = std::format("{} OF {} SEATED", all - missing, all);
					Strip::Set(v);
				}
				return;
			}
			w.on = false;
			if (w.shown) {
				Strip::Show(false);
			}
			g.cash = w.game.cash;
			g.real = g.cash && w.game.state.startChips != kStartChips;  // a cash game of builds 23 to 26 goes on with chips that stand for caps
			g.stake = w.stake;
			g.again = g.real ? w.game.state.startChips : w.stake;
			g.buying = false;
			Poker::Game before;
			before.Restore(w.game.state, w.game.backs);
			g.entrants = w.game.first > 0 ? w.game.first : before.Entrants();
			Session::Setup setup;
			setup.buyIn = w.stake;
			setup.cash = w.game.cash;
			setup.handsPerLevel = Settings::HandsPerLevel();
			if (sits && Session::Start(table, setup, &w.game)) {
				REX::INFO("the game goes on from hand {} (waited {:.1f} s, {} missing)", w.game.state.hand, w.for_, missing);
				g.table = Engine::HandleOf(table);
				Go(Phase::kPlay);
				Strip::Show(true);
				Walking(false);
				RE::SitWaitMenu::OnExitFurniture();
				me->data.angle.x = kView;
				return;
			}
			const auto said = BrokeUp(w.game.player >= 0 && w.game.player < Poker::kSeats ? w.game.state.chips[w.game.player] : 0, sits ? "the others aren't there after the load" : "she doesn't sit at the table after the load");
			g_sat = false;  // if she does, she can choose again
			Guests::SendAway();
			RE::SendHUDMessage::ShowHUDMessage(said.c_str(), nullptr, false, false);
		}

		bool OnAChair(RE::Actor* a_me, RE::TESObjectREFR* a_table)
		{
			for (int i = 0; a_table && i < Poker::kSeats; ++i) {
				if ((a_me->GetPosition() - Places::ToWorld(a_table->GetPosition(), a_table->data.angle.z, Places::Of(i).at)).Length() < 25.0f) {
					return true;
				}
			}
			return false;
		}

		bool CanAdd() { return Session::PlayerAdding() || (Session::PlayerRoom() > 0 && Engine::Caps() >= Session::Rules().Step()); }

		void Playing(Key a_key)
		{
			if (!Session::On()) {  // it ended by itself: the table is gone, too few are left
				const auto said = BrokeUp(Session::PlayerChips(true), "the game broke off");
				const auto me = RE::PlayerCharacter::GetSingleton();
				Guests::SendAway();
				if (!OnAChair(me, g.table.get().get())) {  // the table was moved from under her: she would go on sitting in the air (move1, 2026-12-21)
					Away();
					Engine::GetUp(me);
					RE::SendHUDMessage::ShowHUDMessage(said.c_str(), nullptr, false, false);
					return;
				}
				Choosing();
				g.said = said;
				return;
			}
			if (const int place = Session::PlayerResult(); place > 0) {
				Paid(place);
				Go(Phase::kResult);
				return;
			}
			if (g.leaving) {
				if (a_key == Key::kLeave) {
					const int caps = CashIn(Session::PlayerChips(false), "she leaves");
					Quit("she left the table");
					Away();
					Engine::GetUp(RE::PlayerCharacter::GetSingleton());
					if (caps > 0) {
						RE::SendHUDMessage::ShowHUDMessage(std::format("You leave the poker table with {} caps.", Dots(caps)).c_str(), nullptr, false, false);
					}
				} else if (a_key == Key::kAccept || a_key == Key::kBack) {
					g.leaving = false;
				}
				return;
			}
			if (a_key == Key::kLeave) {
				g.leaving = true;
				Sound("UIMenuOK");
				return;
			}
			if (Session::PlayersTurn()) {
				MyTurn(a_key);
			} else {
				g.myTurn = false;
				if (a_key == Key::kAdd) {
					const bool may = CanAdd();
					Session::PlayerAdds(may && !Session::PlayerAdding());
					Sound(may ? "UIMenuOK" : Try::sounds > 0 ? "UIMenuInactive" : "UIMenuCancel");
				}
			}
		}

		bool Again() { return g.cash && Session::On() && g.place != 1; }  // out of a cash game that goes on: she may buy back in

		void Result(Key a_key, float a_seconds)
		{
			g.waited += a_seconds;
			if (Again() && g.buying && Session::PlayerResult() == 0) {  // in again with this hand: now her caps go
				Engine::TakeCaps(g.again);
				g.stake = g.again;
				g.buying = false;
				REX::INFO("the player has bought back in for {} caps", g.again);
				Go(Phase::kPlay);
				return;
			}
			if (a_key == Key::kAccept && Again()) {
				if (!g.buying && Engine::Caps() >= g.again) {
					g.buying = true;
					Session::PlayerBuysBack();
					Sound("UIMenuOK");
				} else {
					Sound(Try::sounds > 0 ? "UIMenuInactive" : "UIMenuCancel");
				}
			} else if (a_key == Key::kAccept) {
				if (Session::On()) {
					Session::Stop("another game");
				}
				Choosing();
			} else if (a_key == Key::kBack || a_key == Key::kFold || a_key == Key::kLeave) {
				g.buying = false;
				Quit("she gets up");
				Away();
				Engine::GetUp(RE::PlayerCharacter::GetSingleton());
			} else if (!Session::On() && Guests::Called() > 0 && g.waited > 20.0f) {
				Guests::SendAway();  // nobody waits for ever
			}
		}

		bool Slim() { return Try::slim && !Settings::HandOnScreen(); }

		// what her two cards make with those in the middle; the first three of these come one after the other and count when all of them lie there
		std::uint32_t Best(const std::array<Poker::Card, 2>& a_hole, const std::vector<Poker::Card>& a_board)
		{
			std::vector<Poker::Card> all{ a_hole[0], a_hole[1] };
			if (a_board.size() >= 3) {
				all.insert(all.end(), a_board.begin(), a_board.end());
			}
			return Poker::Evaluate(all.data(), static_cast<int>(all.size()));
		}

		Strip::View Seen()
		{
			bool lists = false;
			{
				const std::scoped_lock lock(g_lock);
				lists = g_lists;
			}
			using B = Strip::Button;
			Strip::View v;
			switch (g.phase) {
			case Phase::kChoose: {
				const int price = Price(), players = std::min(g.others + 1, Poker::kSeats);
				v.line = !g.said.empty() ? g.said : g.others == 0 ? "Nobody is around to play." : g.low ? std::format("The settlers are low on caps. Only {} for today.", price) : std::format("Buy in for {} caps?", Dots(price));
				if (g.others > 0 && Settings::Cash()) {  // which of the two games it is, chosen in the terminal
					const auto blinds = Poker::CashRules(price).blinds;
					v.facts = { "CASH GAME", std::format("BLINDS {} AND {}", blinds.small, blinds.big), std::format("YOUR CAPS {}", Dots(Engine::Caps())) };
				} else if (g.others > 0) {
					v.facts = { std::format("{} {}", Try::buyBack ? "ON THE TABLE" : "WINNER GETS", Dots(players * price)), "", std::format("YOUR CAPS {}", Dots(Engine::Caps())) };
				}
				if (g.others > 0) {
					v.buttons = { B{ "A", Keys::Name(Keys::kUse), "Play" }, g.low ? B{} : B{ "TU", Keys::Pair(Keys::kLeft, Keys::kRight), "Buy-in" }, B{ "B", Keys::Name(Keys::kGetUp), "Get up" }, B{} };
				} else {
					v.buttons = { B{ "B", Keys::Name(Keys::kGetUp), "Get up" }, B{}, B{}, B{} };
				}
				break;
			}
			case Phase::kGather:
				v.line = "Waiting for the others";
				v.facts[0] = std::format("{} OF {} SEATED", Guests::Seated(g.table.get().get()), Guests::Called());
				v.buttons[0] = { "B", Keys::Name(Keys::kGetUp), "Call it off" };
				break;
			case Phase::kPlay: {
				v.cards = Session::PlayerCards();
				v.folded = Session::PlayerFolded();
				const bool dealt = v.cards[1] != Poker::kNoCard;
				if (Try::overlap) {
					std::swap(v.cards[0], v.cards[1]);  // as they lie before her: the second one is the left one
				}
				const int  me = Session::PlayerPlace();
				const bool have = dealt && !v.folded;
				const auto board = Session::Board();
				v.has = have && !Slim() ? Poker::HandName(Best(v.cards, board)) : std::string{};
				if (Try::list && lists) {
					v.list = { .on = true, .has = have ? Poker::LineOf(Best(v.cards, board)) : -1, .can = have ? Poker::Reach(v.cards.data(), board) : Poker::kAllLines };
				}
				v.facts = { std::format("POT {}", Dots(Session::ShownPot())), "", me >= 0 ? std::format("YOUR {} {}", g.real ? "STACK" : "CHIPS", Dots(Session::ShownChips(me))) : "" };
				if (g.leaving) {
					const int caps = Worth(Session::PlayerChips(false)), bet = Session::PlayerChips(true) - Session::PlayerChips(false);
					v.line = caps > 0 ? std::format("Leave the table with {} caps?", Dots(caps)) : "Leave the table? You get nothing back.";
					v.facts[1] = bet > 0 ? std::format("BET {} STAYS", Dots(bet)) : "";
					v.buttons = { B{ "A", Keys::Name(Keys::kUse), "Stay" }, B{ "D", Keys::Name(Keys::kLeave), "Leave" }, B{}, B{} };
					break;
				}
				v.line = Session::Line();
				if (auto won = Session::Winner(); !won.who.empty()) {
					v.won = { won.amount > 0 ? std::format("{} {}{}", won.who, Dots(won.amount), won.each ? " each" : "") : std::move(won.who), std::move(won.with), won.seen };
				}
				if (Try::looksAt) {
					v.looks[1] = have ? B{ "I", "Right Mouse", "Cards" } : B{};
					v.looks[2] = Session::Rules().BoardCount() > 0 ? B{ "N", Keys::Name(Keys::kBoard), "Board" } : B{};
				}
				if (Try::list) {
					v.looks[0] = { "G", Keys::Name(Keys::kHands), "Hands" };
				}
				v.looks[3] = { "D", Keys::Name(Keys::kLeave), "Leave" };  // at any time (Arli, 2026-12-21), so always to be seen, during her own turn too
				if (Session::PlayersTurn()) {
					const auto may = Session::Rules().Choices();
					const bool bet = Session::Rules().HighestBet() == 0;
					v.facts[1] = may.canCheck ? "" : std::format("TO CALL {}", Dots(may.call));
					v.buttons[0] = { "A", Keys::Name(Keys::kUse), may.canCheck ? "Check" : may.call >= Session::Rules().At(me).chips ? "Call all in" : std::format("Call {}", Dots(may.call)) };
					if (may.maxTo > 0) {
						const int to = std::max(g.raiseTo, may.minTo);
						v.buttons[1] = { "C", Keys::Name(Keys::kRaise), to >= may.maxTo ? std::format("All in {}", Dots(to)) : std::format("{} {}", bet ? "Bet" : "Raise to", Dots(to)) };
						v.buttons[2] = { "WV", Keys::Pair(Keys::kUp, Keys::kDown), "Amount" };  // left and right went through larger steps until build 29 (Arli, 2026-12-22: "just up and down is fine")
					}
					if (!may.canCheck) {
						v.buttons[3] = { "B", Keys::Name(Keys::kFold), "Fold" };
					}
				} else if (CanAdd()) {
					v.buttons[0] = { "L", Keys::Name(Keys::kAdd), Session::PlayerAdding() ? "Don't add caps" : std::format("Add caps up to {}", Dots(g.again)) };
					v.facts[1] = Session::PlayerAdding() && Session::PlayerRoom() > 0 ? std::format("+{} NEXT HAND", Dots(std::min(Session::PlayerRoom(), Engine::Caps()))) : "";
				}
				break;
			}
			case Phase::kResult:
				v.facts[0] = std::format("YOUR CAPS {}", Dots(Engine::Caps()));
				if (Again()) {  // the others play on
					const bool can = Engine::Caps() >= g.again;
					v.line = g.buying ? "You buy back in with the next hand." : can ? std::format("You're out. Buy back in for {} caps?", Dots(g.again)) : "You're out, and you can't afford to buy back in.";
					v.buttons = g.buying || !can ? std::array{ B{ "B", Keys::Name(Keys::kGetUp), "Get up" }, B{}, B{}, B{} } : std::array{ B{ "A", Keys::Name(Keys::kUse), "Buy back in" }, B{ "B", Keys::Name(Keys::kGetUp), "Get up" }, B{}, B{} };
					break;
				}
				v.line = g.place == 1 ? std::format("You win the table: {} caps", Dots(g.won)) : g.cash ? "You're out of the game." :
					std::format("You are out, {} place", Ordinal(g.place));
				v.buttons = { B{ "A", Keys::Name(Keys::kUse), "Play again" }, B{ "B", Keys::Name(Keys::kGetUp), "Get up" }, B{}, B{} };
				break;
			default:
				break;
			}
			return v;
		}
	}

	Phase Now() { return g.phase; }

	int Stake() { return g.stake; }

	Kept Keep() { return { g_waiting.on ? g_waiting.stake : g.stake, g.buyIn, {} }; }

	std::vector<Share> Shares() { return g_shares; }

	void Won(float a_share, float a_daysAgo) { Win(a_share, Today() - a_daysAgo); }

	void Added(int a_caps)
	{
		Engine::TakeCaps(a_caps);
		g.stake += a_caps;
		REX::INFO("the player puts {} more caps on the table, {} in all", a_caps, g.stake);
	}

	bool RoomForMore()
	{
		if (g.real ? g.again <= kBuyIns[0] : g.stake <= kBuyIns[0] || g.entrants < 2) {
			return true;  // what is won at the lowest buy-in counts nothing; and out of chips she has won nothing here
		}
		const int   now = Worth(Session::PlayerChips(true));
		const float share = g.real ? static_cast<float>(now - g.stake) / static_cast<float>(g.again) : now > g.stake ? static_cast<float>(now - g.stake) / static_cast<float>((g.entrants - 1) * g.stake) : 0.0f;
		const bool  room = WonLately() + share < kFullWinsADay - 0.001f;
		if (!room) {
			REX::INFO("nobody new is asked: with {:.3f} of a full win at this table she would have won {:.3f} of {:.0f} within a day", share, WonLately() + share, kFullWinsADay);
		}
		return room;
	}

	void Forget()
	{
		if (g.faded) {
			Engine::Fade(false, kFade);
		}
		g_waiting = {};
		g_shares.clear();
		g = {};
		Hush::Set(false);
		Strip::Show(false);
		Walking(true);
		const std::scoped_lock lock(g_lock);
		g_pressed.clear();
		g_held = Key::kNone;
	}

	void Loaded(const Kept& a_kept, const std::vector<Share>& a_shares, const void* a_session)
	{
		g.buyIn = std::clamp(a_kept.buyIn, 0, static_cast<int>(std::size(kBuyIns)) - 1);
		g_shares = a_shares;
		for (const float when : a_kept.wins) {  // a save of build 12 or before
			if (when > 0.0f) {
				g_shares.push_back({ when, 1.0f });
			}
		}
		if (a_kept.stake > 0 && a_session) {
			g_waiting.on = true;
			g_waiting.game = *static_cast<const Session::Kept*>(a_session);
			g_waiting.stake = a_kept.stake;
		} else {
			Guests::SendAway();  // called when the save was made, but there is no game to come back to
			g_sat = false;       // saved in her chair before a game: she can choose again. Without this she only sat there (load3, 2026-12-21)
		}
	}

	bool Press(const char* a_what)
	{
		std::string_view what{ a_what };
		const bool       stays = what.ends_with('+');  // cards+: held from now on, whether it was or not
		if (stays) {
			what.remove_suffix(1);
		}
		const auto at = std::ranges::find_if(kNames, [&](const char* n) { return n == what; });
		if (at == std::end(kNames)) {
			return false;
		}
		const std::scoped_lock lock(g_lock);
		const auto             key = static_cast<Key>(at - std::begin(kNames));
		if (key == Key::kCards || key == Key::kBoard) {  // held until the other one, or until it is pressed again
			g_looks = g_looks == key && !stays ? Key::kNone : key;
			return true;
		}
		if (key == Key::kHands) {
			g_lists = stays || !g_lists;
			return true;
		}
		g_pressed.push_back(key);
		return true;
	}

	// Somebody talks to her: the answers are chosen with the same buttons, so the strip goes and our buttons let go until they are done.
	// Walking and getting up stay off: with them on, E takes her out of the chair (talk1)
	void Talking(bool a_on)
	{
		static bool on = false;
		if (on == a_on) {
			return;
		}
		on = a_on;
		REX::INFO("a conversation {}", a_on ? "begins" : "is over");
		if (a_on && Try::talks) {
			Cuts::Forget();  // the camera that stays comes back by itself when the game goes on
		} else {
			Cuts::End();
		}
		if (g.phase != Phase::kAway || g_waiting.shown) {
			Strip::Show(!a_on);
		}
		Engine::LookBehind(a_on && Try::talks && g.phase != Phase::kAway);
		const std::scoped_lock lock(g_lock);
		g_pressed.clear();
		g_held = Key::kNone;
		g_looks = g_under = Key::kNone;
		g_lists = false;
		g_mouse = {};
		g_stick = {};
	}

	void Update(float a_seconds)
	{
		JoinButtons();
		Hush::Set(Try::hush && g.phase != Phase::kAway);
		static bool read = false;
		if (const auto ui = RE::UI::GetSingleton(); g.phase == Phase::kAway || !ui || ui->menuMode) {
			read = false;
		} else if (!std::exchange(read, true)) {  // she has sat down, or comes out of a menu, where she may have changed them
			Keys::Read();
		}
		const auto me = RE::PlayerCharacter::GetSingleton();
		if (!me || !me->Get3D()) {
			return;
		}
		if (g_waiting.on) {
			GoOn(a_seconds);
			return;
		}
		const auto at = Engine::FurnitureOf(me);
		const bool ours = at && Forms::IsTable(at->GetObjectReference());
		const bool sits = ours && Guests::AtTable(me, at);
		if (g.phase == Phase::kAway) {
			if (Try::room) {
				NoWayIn(me, a_seconds);
			}
			if (sits && !g_sat) {
				g.table = Engine::HandleOf(at);
				if (Session::On()) {
					Session::Stop("the player sits down");
				}
				Choosing();
				me->data.angle.x = kView;  // the table is what one looks at; once, from then on the view is hers
			}
			g_sat = sits;
			if (g.phase == Phase::kAway) {
				return;
			}
		}
		const auto table = g.table.get();
		const bool hers = me->IsInCombat();
		if (g.phase != Phase::kAway && (hers || Guests::Fight())) {  // attacked: she needs her hands at once. The others too: with only them fighting she sat before a new "Buy in?", unable to walk or shoot (the second pair of eyes, 2026-12-21)
			if (Session::On()) {
				Session::Stop(hers ? "the player is in a fight" : "somebody at the table is in a fight");
			}
			const auto said = g.stake > 0 ? BrokeUp(Session::PlayerChips(true), "a fight") : std::string{};
			Guests::SendAway();
			Away();
			Engine::GetUp(me);
			if (!said.empty()) {
				RE::SendHUDMessage::ShowHUDMessage(said.c_str(), nullptr, false, false);
			}
			return;
		}
		if (!ours || at != table.get()) {  // no longer at the table. By herself she only gets up with Leave (walking is off), so something else took her away, or the table: her caps come back
			if (g.stake > 0) {
				RE::SendHUDMessage::ShowHUDMessage(BrokeUp(Session::PlayerChips(true), !table || table->IsDeleted() || table->IsDisabled() ? "the table is gone" : "something took her away from the table").c_str(), nullptr, false, false);
			}
			if (g.phase != Phase::kChoose) {
				Quit("she isn't at the table any more");
			}
			Away();
			return;
		}
		std::vector<Key> keys;
		{
			const std::scoped_lock lock(g_lock);
			keys.swap(g_pressed);
			if (Try::turns) {  // the picture goes with the hand, like the view when she walks
				constexpr float kMouse = 0.0012f, kStick = 1.9f;  // radians (not tried with a real mouse yet): for a step of the mouse, for a second with the stick held over
				if (Platform::NowSeconds() - g_stickAt > 0.25) {
					g_stick = {};  // the game tells it anew as long as it is held; it isn't thrown away with every frame, or one without news stood still (Arli, 2026-12-21: "jittery")
				}
				if (g_looks == Key::kNone) {  // with the button for the cards down the hand that moves the mouse means the cards: the picture stays where it was
					if (Try::even) {  // the stick says how fast, the mouse how far
						Cuts::Turn(-g_mouse.x * kMouse, g_mouse.y * kMouse);
						Cuts::Goes(-g_stick.x * kStick, -g_stick.y * kStick);
					} else {
						Cuts::Turn(-g_mouse.x * kMouse - g_stick.x * kStick * a_seconds, g_mouse.y * kMouse - g_stick.y * kStick * a_seconds);
					}
				}
			}
			g_mouse = {};
			if (g_held == Key::kUp || g_held == Key::kDown) {  // held down it goes on, faster after a while
				const float before = g_heldFor;
				g_heldFor += a_seconds;
				const auto ticks = [](float a_t) { return a_t < 0.4f ? 0 : a_t < 2.0f ? 1 + static_cast<int>((a_t - 0.4f) / 0.1f) : 17 + static_cast<int>((a_t - 2.0f) / 0.03f); };
				for (int i = ticks(before); i < ticks(g_heldFor); ++i) {
					keys.push_back(g_held == Key::kUp ? Key::kUpOn : Key::kDownOn);
				}
			}
		}
		if (Try::looksAt) {
			const auto             ui = RE::UI::GetSingleton();
			const std::scoped_lock lock(g_lock);
			if (g.phase != Phase::kPlay || g.leaving || !ui || ui->menuMode || ui->GetMenuOpen("DialogueMenu") || std::ranges::any_of(keys, [](Key k) { return k == Key::kAccept || k == Key::kRaise || k == Key::kFold || k == Key::kLeave; })) {
				g_looks = g_under = Key::kNone;  // what she decides ends a look; and what lets go of a button while a menu is there never reaches us
			}
			Session::LooksAt(g_looks == Key::kCards ? Cuts::Held::kCards : g_looks == Key::kBoard ? Cuts::Held::kBoard : Cuts::Held::kNo);
		}
		keys.push_back(Key::kNone);
		for (const auto key : keys) {
			const float passed = key == Key::kNone ? a_seconds : 0.0f;
			if (key != Key::kNone && Cuts::On()) {  // any of our keys ends a look at somebody else, and does nothing more
				Cuts::End();
				continue;
			}
			switch (g.phase) {
			case Phase::kChoose:
				Choose(key);
				break;
			case Phase::kGather:
				Gather(key, passed);
				break;
			case Phase::kPlay:
				Playing(key);
				break;
			case Phase::kResult:
				Result(key, passed);
				break;
			default:
				break;
			}
		}
		if (g.phase != Phase::kAway) {
			Strip::Set(Seen());
		}
	}
}
