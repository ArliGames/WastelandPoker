#include "Strip.h"
#include "Settings.h"
#include "Texts.h"
#include "Try.h"
#include "Scaleform/G/GFx_Viewport.h"

#include <algorithm>
#include <atomic>
#include <mutex>
#include <span>

namespace Strip
{
	namespace
	{
		using Scaleform::GFx::Movie;
		using Scaleform::GFx::Value;
		using Point = std::array<double, 2>;
		using Outline = std::vector<Point>;

		constexpr const char*   kMenuName = "WastelandPokerMenu";  // also the file's name
		constexpr std::uint32_t kWhite = 0xFFFFFF;                // the game turns white into the HUD's colour
		constexpr double        kAscent = 0.95, kGutter = 2.0;    // of the game's font, and Flash's text margin

		// the stage is 1280 x 720
		struct Layout  // the frame, where the texts begin, their base lines, and the tabs over the frame
		{
			double left, right, top, bottom, textX, lineBase, factBase, factStep, hintBase, tabTop, tabBase;
		};
		constexpr Layout kFull{ 350.0, 930.0, 570.0, 697.0, 482.0, 605.0, 637.0, 148.0, 682.0, 546.0, 562.0 };  // with her two cards
		constexpr Layout kSlim{ 390.0, 890.0, 591.0, 697.0, 406.0, 618.0, 648.0, 161.0, 682.0, 567.0, 583.0 };  // without (Arli, 2026-12-21: "slims up the strip a little")
		constexpr double kThin = 1.35, kTick = 6.6;
		constexpr double kCardX = 366.0, kCardY = 582.0, kCardWide = 44.0, kCardHigh = 62.0, kCardStep = 50.0;
		constexpr double kLineSize = 21.0, kFactSize = 18.0;
		constexpr double kHintSize = 18.0, kHintGlyph = 20.0, kHintGap = 6.0, kHintSpace = 26.0;
		constexpr double kTabSize = 15.0, kTabGlyph = 17.0, kTabPad = 9.0;  // the tab with what she can hold, over the right end of the strip
		constexpr double kDim = 0.4;
		// the list of possible hands (tools\game\hands_idea.py, B): at the right, over nobody's head and beside the board
		constexpr double kListX = 981.0, kListY = 84.0, kListWide = 284.0, kListRow = 39.5, kListHead = 27.0, kListHigh = 26.0 + 10.0 * kListRow + 8.0, kListCard = 24.0, kListCardHigh = 34.0, kListDim = 0.42, kListRest = 0.45;
		struct ListLine
		{
			std::array<int, 5>    cards;  // rank + 13 * suit, clubs diamonds hearts spades
			int                   count;  // so many of them make the hand, the others are only there
		};
		constexpr int      C(int a_rank, int a_suit) { return a_rank - 2 + 13 * a_suit; }
		constexpr ListLine kList[Poker::kLines]{  // as Poker::LineOf counts, the weakest first
			{ { C(14, 0), C(12, 1), C(9, 3), C(6, 2), C(3, 0) }, 1 },
			{ { C(14, 3), C(14, 1), C(9, 0), C(6, 2), C(2, 3) }, 2 },
			{ { C(11, 2), C(11, 3), C(6, 1), C(6, 0), C(14, 3) }, 4 },
			{ { C(8, 0), C(8, 2), C(8, 3), C(13, 1), C(3, 3) }, 3 },
			{ { C(10, 0), C(9, 1), C(8, 3), C(7, 2), C(6, 0) }, 5 },
			{ { C(14, 1), C(11, 1), C(8, 1), C(5, 1), C(2, 1) }, 5 },
			{ { C(13, 3), C(13, 1), C(13, 2), C(4, 0), C(4, 2) }, 5 },
			{ { C(12, 3), C(12, 2), C(12, 0), C(12, 1), C(7, 0) }, 4 },
			{ { C(9, 3), C(8, 3), C(7, 3), C(6, 3), C(5, 3) }, 5 },
			{ { C(14, 2), C(13, 2), C(12, 2), C(11, 2), C(10, 2) }, 5 }
		};
		constexpr const char* kRanks[]{ "2", "3", "4", "5", "6", "7", "8", "9", "10", "J", "Q", "K", "A" };
		constexpr double kWonTop = 24.0, kWonWho = 36.0, kWonWith = 24.0, kWonPad = 30.0, kWonComes = 0.25;  // the message about the winner, in the middle at the top; seconds until it is there
		constexpr double kSignWhat = 14.0, kSignAmount = 23.0, kSignPad = 8.0, kSignDim = 0.5;

		std::mutex        g_lock;  // the game draws its menus on another thread
		View              g_view;
		std::atomic<int>  g_version{ 0 };
		std::atomic<bool> g_wanted{ false }, g_open{ false }, g_registered{ false }, g_failed{ false };
		std::atomic<bool> g_lost{ false };  // the game has closed it, not we
		std::atomic<bool> g_slim{ false };  // the one that is open was made without her cards
		bool              Slim() { return Try::slim && !Settings::HandOnScreen(); }
		std::array<Sign, 6>                  g_signs;
		std::array<std::array<float, 3>, 6> g_signsAt{};
		std::array<Body, 6>                 g_bodies{};
		std::atomic<int>                     g_signsVersion{ 0 };

		bool Add(Value& a_parent, const Value& a_child)
		{
			const std::array<Value, 1> child{ a_child };
			return a_parent.Invoke("addChild", child);
		}

		double Number(const Value& a_of, const char* a_name)
		{
			Value v;
			if (!a_of.GetMember(a_name, &v)) {
				return 0.0;
			}
			return v.IsNumber() ? v.GetNumber() : v.IsInt() ? v.GetInt() : v.IsUInt() ? v.GetUInt() : 0.0;
		}

		// draws a shape anew from closed outlines; what two outlines both cover is left out (that makes the hollow ones)
		bool Fill(Value& a_shape, const std::vector<Outline>& a_outlines, std::uint32_t a_colour = kWhite, double a_alpha = 1.0)
		{
			Value graphics;
			if (!a_shape.IsObject() || !a_shape.GetMember("graphics", &graphics) || !graphics.IsObject()) {
				return false;
			}
			graphics.Invoke("clear");
			const std::array<Value, 2> fill{ Value(a_colour), Value(a_alpha) };
			bool                       ok = graphics.Invoke("beginFill", fill);
			for (const auto& o : a_outlines) {
				for (std::size_t i = 0; i <= o.size(); ++i) {
					const auto&                at = o[i % o.size()];
					const std::array<Value, 2> to{ Value(at[0]), Value(at[1]) };
					ok = graphics.Invoke(i == 0 ? "moveTo" : "lineTo", to) && ok;
				}
			}
			graphics.Invoke("endFill");
			return ok;
		}

		bool AddShape(Movie& a_movie, Value& a_parent, Value& a_shape, const std::vector<Outline>& a_outlines)
		{
			a_movie.CreateObject(&a_shape, "flash.display.Shape");
			return Fill(a_shape, a_outlines) && Add(a_parent, a_shape);
		}

		bool AddText(Movie& a_movie, Value& a_parent, Value& a_text, const char* a_font, double a_size, double a_x, double a_base, double a_width)
		{
			Value format;
			a_movie.CreateObject(&a_text, "flash.text.TextField");
			a_movie.CreateObject(&format, "flash.text.TextFormat");
			if (!a_text.IsObject() || !format.IsObject()) {
				return false;
			}
			format.SetMember("font", Value(a_font));
			format.SetMember("size", Value(a_size));
			format.SetMember("color", Value(kWhite));
			a_text.SetMember("embedFonts", Value(true));
			a_text.SetMember("selectable", Value(false));
			a_text.SetMember("mouseEnabled", Value(false));
			a_text.SetMember("width", Value(a_width));
			a_text.SetMember("height", Value(a_size * 1.7));
			a_text.SetMember("x", Value(a_x - kGutter));
			a_text.SetMember("y", Value(a_base - kGutter - kAscent * a_size));
			a_text.SetMember("defaultTextFormat", format);  // before the text: it decides how the text looks
			a_text.SetMember("text", Value(""));
			return Add(a_parent, a_text);
		}

		// Other languages need longer words than English (Texts.h): what is wider than its place is drawn smaller, on the same base line. English fits everywhere and is drawn as ever
		void Scale(Value& a_text, double a_part, double a_base)
		{
			const double was = Number(a_text, "scaleX");
			if (was > 0.0 && std::abs(was - a_part) > 0.0005) {
				a_text.SetMember("y", Value(a_base - (a_base - Number(a_text, "y")) * a_part / was));
				a_text.SetMember("scaleX", Value(a_part));
				a_text.SetMember("scaleY", Value(a_part));
				if (tellsSmall && a_part < 1.0) {
					Value text;
					a_text.GetMember("text", &text);
					REX::INFO("strip: {:.2f} of its size: \"{}\"", a_part, text.IsString() ? text.GetString() : "");
				}
			}
		}

		double Part(double a_wide, double a_room) { return a_wide > a_room ? std::max(a_room / a_wide, 0.4) : 1.0; }

		double Fit(Value& a_text, double a_room, double a_base)  // how wide it is then
		{
			const double wide = Number(a_text, "textWidth"), part = Part(wide, a_room);
			Scale(a_text, part, a_base);
			return wide * part;
		}

		Outline Box(double a_x, double a_y, double a_wide, double a_high)
		{
			return { { a_x, a_y }, { a_x + a_wide, a_y }, { a_x + a_wide, a_y + a_high }, { a_x, a_y + a_high } };
		}

		// the game's way to frame something: a line with short ticks at its ends; they point down (1) or up (-1)
		Outline Line(double a_left, double a_right, double a_y, int a_way)
		{
			const double thick = a_y + a_way * kThin, tick = a_y + a_way * kTick;
			return { { a_left, a_y }, { a_right, a_y }, { a_right, tick }, { a_right - kThin, tick }, { a_right - kThin, thick }, { a_left + kThin, thick }, { a_left + kThin, tick }, { a_left, tick } };
		}

		Outline Circle(double a_x, double a_y, double a_r)
		{
			Outline o;
			for (int i = 0; i < 20; ++i) {
				o.push_back({ a_x + a_r * std::cos(i * 0.314159265), a_y + a_r * std::sin(i * 0.314159265) });
			}
			return o;
		}

		// A suit about its middle, a_s = half its height. There is only the HUD's one colour: the red suits are hollow, the black ones full.
		Outline HeartOutline(double a_x, double a_y, double a_s)
		{
			Outline o;
			for (int i = 0; i < 40; ++i) {
				const double t = i * 0.15707963, s = std::sin(t);
				o.push_back({ a_x + a_s * s * s * s, a_y - a_s * (13.0 * std::cos(t) - 5.0 * std::cos(2 * t) - 2.0 * std::cos(3 * t) - std::cos(4 * t)) / 15.0 });
			}
			return o;
		}

		std::vector<Outline> Suit(int a_suit, double a_x, double a_y, double a_s)
		{
			const Outline foot{ { a_x - 0.12 * a_s, a_y + 0.2 * a_s }, { a_x + 0.12 * a_s, a_y + 0.2 * a_s }, { a_x + 0.42 * a_s, a_y + a_s }, { a_x - 0.42 * a_s, a_y + a_s } };
			switch (a_suit) {
			case 0: {  // clubs: three circles that don't overlap, a piece between them, the foot
				return { Circle(a_x, a_y - 0.52 * a_s, 0.43 * a_s), Circle(a_x - 0.5 * a_s, a_y + 0.2 * a_s, 0.43 * a_s), Circle(a_x + 0.5 * a_s, a_y + 0.2 * a_s, 0.43 * a_s),
					{ { a_x - 0.07 * a_s, a_y - 0.08 * a_s }, { a_x + 0.07 * a_s, a_y - 0.08 * a_s }, { a_x + 0.35 * a_s, a_y + a_s }, { a_x - 0.35 * a_s, a_y + a_s } } };
			}
			case 1: {  // diamonds
				const auto d = [&](double s) { return Outline{ { a_x, a_y - s }, { a_x + 0.74 * s, a_y }, { a_x, a_y + s }, { a_x - 0.74 * s, a_y } }; };
				return { d(a_s), d(a_s * 0.7) };
			}
			case 2:  // hearts
				return { HeartOutline(a_x, a_y, a_s * 0.95), HeartOutline(a_x, a_y, a_s * 0.68) };
			default: {  // spades: a heart upside down on a foot
				Outline body = HeartOutline(a_x, a_y, a_s * 0.85);
				for (auto& p : body) {
					p[1] = 2 * a_y - p[1] - 0.12 * a_s;
				}
				return { body, { { a_x - 0.06 * a_s, a_y + 0.62 * a_s }, { a_x + 0.06 * a_s, a_y + 0.62 * a_s }, { a_x + 0.4 * a_s, a_y + a_s }, { a_x - 0.4 * a_s, a_y + a_s } } };
			}
			}
		}

		class Screen final : public RE::GameMenuBase
		{
		public:
			Screen() :
				slim(Slim()), at(slim ? kSlim : kFull), tabLeft(at.right), hasRight(at.left)
			{
				g_slim = slim;
				// unlike a real menu: it takes no buttons and the game's own stay, so that the view can be turned
				menuFlags.set(RE::UI_MENU_FLAGS::kCustomRendering, RE::UI_MENU_FLAGS::kAllowSaving);
				depthPriority = RE::UI_DEPTH_PRIORITY::kHUD;
				// The compass and the bars would lie under the strip. Both of these leave them out; what the game shows in InspectMode (messages, experience, hints) it shows in TerminalMode too, and what
				// quests have to say besides (read from the game's own lists, test step hudmodes). Not DialogueCameraMode: it has the subtitles too, and those lie where the strip is
				menuHUDMode = RE::HUDModeType(Try::notices ? "TerminalMode" : "InspectMode");
				ready = Load() && Draw();
				if (!ready) {
					g_failed = true;
					REX::ERROR("strip: couldn't be made (is Data\\Interface\\{}.swf there?)", kMenuName);
				}
			}

			~Screen() override
			{
				shaderFXObjects.clear();
				filterHolder.reset();
				back.reset();
				for (auto& s : signs) {
					s = {};
				}
				for (auto& c : cards) {
					c = {};
				}
				for (auto& h : hints) {
					h = {};
				}
				for (auto& f : facts) {
					f = Value();
				}
				for (auto& r : rows) {
					r = {};
				}
				sheet = sheetBack = sheetSays = has = hasTab = tab = Value();
				wonBox = wonEdge = wonWho = wonWith = won = whole = Value();
				line = frame = menuObj = Value();
			}

			RE::UI_MESSAGE_RESULTS ProcessMessage(RE::UIMessage& a_message) override
			{
				if (*a_message.type == RE::UI_MESSAGE_TYPE::kShow && !ready) {
					return RE::UI_MESSAGE_RESULTS::kIgnore;
				}
				return GameMenuBase::ProcessMessage(a_message);
			}

			void OnAddedToMenuStack() override
			{
				GameMenuBase::OnAddedToMenuStack();
				g_open = true;
				REX::INFO("strip: open");
			}

			void OnRemovedFromMenuStack() override
			{
				GameMenuBase::OnRemovedFromMenuStack();
				g_open = false;
				g_lost = g_wanted.load();
				REX::INFO("strip: closed{}", g_lost ? " by the game" : "");
			}

			void AdvanceMovie(float a_delta, std::uint64_t a_time) override
			{
				if (version != g_version || pad != Gamepad()) {
					Refresh();
				}
				if (signsVersion != g_signsVersion) {
					RefreshSigns();
				}
				if (wonThere < 1.0 && !view.won.who.empty()) {
					wonThere = std::min(1.0, wonThere + a_delta / kWonComes);
					won.SetMember("alpha", Value(wonThere));
				}
				MoveSigns(a_delta);
				GameMenuBase::AdvanceMovie(a_delta, a_time);
			}

		private:
			struct CardFace
			{
				Value edge, suit, rank;
			};
			struct Hint
			{
				Value glyph, label;
			};
			struct Row  // of the list of hands
			{
				Value                holder, lit, main, rest, name;
				std::array<Value, 5> rank;
			};
			struct SignShape
			{
				Value  holder, box, edge, lit, what, amount;
				double wide{ 0.0 }, high{ 0.0 };
				double aside{ 0.0 }, up{ 0.0 }, asideTo{ 0.0 }, upTo{ 0.0 }, wasX{ 0.0 }, wasY{ 0.0 };  // away from another one's sign (Apart)
				bool   placed{ false };
			};

			bool Load()
			{
				// CommonLibF4's LoadMovie leaves out the last parameter this version of the game has (keep to 16:9)
				using Load_t = bool (*)(RE::BSScaleformManager*, RE::IMenu&, Scaleform::Ptr<Movie>&, const char*, const char*, Movie::ScaleModeType, float, bool);
				static REL::Relocation<Load_t> load{ RE::ID::BSScaleformManager::LoadMovie };
				const auto                     manager = RE::BSScaleformManager::GetSingleton();
				if (!manager || !load(manager, *this, uiMovie, kMenuName, nullptr, Movie::ScaleModeType::kShowAll, 0.0f, true) || !uiMovie) {
					return false;
				}
				for (const auto path : { "root1.Menu_mc", "root.Menu_mc" }) {
					if (uiMovie->GetVariable(&menuObj, path) && menuObj.IsDisplayObject()) {
						return true;
					}
				}
				Value root;
				const std::array<Value, 1> name{ Value("Menu_mc") };
				return uiMovie->GetVariable(&root, "root") && root.IsDisplayObject() && root.Invoke("getChildByName", &menuObj, name) && menuObj.IsDisplayObject();
			}

			bool Draw()
			{
				auto&          movie = *uiMovie;
				constexpr auto bold = "$MAIN_Font_Bold";
				Value          panel, shade;
				bool           ok = true;
				for (auto& s : signs) {  // first: under the strip
					movie.CreateObject(&s.holder, "flash.display.Sprite");
					ok = s.holder.IsObject() && Add(menuObj, s.holder) && ok;
					ok = AddShape(movie, s.holder, s.box, {}) && AddShape(movie, s.holder, s.edge, {}) && AddShape(movie, s.holder, s.lit, {}) && ok;
					ok = AddText(movie, s.holder, s.what, bold, kSignWhat, 0.0, kSignPad + kAscent * kSignWhat - 2.0, 400.0) && ok;
					ok = AddText(movie, s.holder, s.amount, bold, kSignAmount, 0.0, kSignPad + kAscent * kSignWhat + 3.0 + kAscent * kSignAmount, 400.0) && ok;
					s.holder.SetMember("visible", Value(false));
				}
				movie.CreateObject(&whole, "flash.display.Sprite");  // the strip, which can go away as one
				movie.CreateObject(&panel, "flash.display.Sprite");
				if (!whole.IsObject() || !Add(menuObj, whole) || !panel.IsObject() || !Add(whole, panel)) {
					return false;
				}
				ok = AddShape(movie, panel, frame, { Line(at.left, at.right, at.top, 1), Line(at.left, at.right, at.bottom, -1) }) && ok;
				for (int i = 0; i < 2 && !slim; ++i) {
					const double x = kCardX + i * kCardStep;
					ok = AddShape(movie, whole, cards[i].edge, { Box(x, kCardY, kCardWide, kCardHigh), Box(x + kThin, kCardY + kThin, kCardWide - 2 * kThin, kCardHigh - 2 * kThin) }) && ok;
					ok = AddShape(movie, whole, cards[i].suit, {}) && ok;
					ok = AddText(movie, whole, cards[i].rank, bold, 27.0, x + 6.0, kCardY + 26.0, 40.0) && ok;
				}
				ok = AddText(movie, whole, line, bold, kLineSize, at.textX, at.lineBase, 1270.0 - at.textX) && ok;
				for (int i = 0; i < 3; ++i) {
					ok = AddText(movie, whole, facts[i], bold, kFactSize, at.textX + i * at.factStep, at.factBase, 420.0) && ok;
				}
				pad = Gamepad();
				ok = AddShape(movie, whole, tab, {}) && AddShape(movie, whole, hasTab, {}) && ok;
				ok = AddText(movie, whole, has, bold, kTabSize, at.left + kTabPad, at.tabBase, 560.0) && ok;
				for (auto& h : looks) {
					ok = AddText(movie, whole, h.glyph, pad ? "$Controller_Buttons" : bold, pad ? kTabGlyph : kTabSize, at.left, at.tabBase, 260.0) && ok;
					ok = AddText(movie, whole, h.label, bold, kTabSize, at.left, at.tabBase, 260.0) && ok;
				}
				for (auto& h : hints) {
					ok = AddText(movie, whole, h.glyph, pad ? "$Controller_Buttons" : bold, pad ? kHintGlyph : kHintSize, at.left, at.hintBase, 260.0) && ok;
					ok = AddText(movie, whole, h.label, bold, kHintSize, at.left, at.hintBase, 400.0) && ok;
				}
				movie.CreateObject(&won, "flash.display.Sprite");
				ok = won.IsObject() && Add(menuObj, won) && AddShape(movie, won, wonBox, {}) && AddShape(movie, won, wonEdge, {}) && ok;
				ok = AddText(movie, won, wonWho, bold, kWonWho, 0.0, kWonTop + 35.0, 1260.0) && AddText(movie, won, wonWith, bold, kWonWith, 0.0, kWonTop + 66.0, 1260.0) && ok;
				won.SetMember("visible", Value(false));
				ok = (!Try::list || DrawList(movie, bold)) && ok;
				Refresh();
				filterHolder = std::make_unique<RE::BSGFxShaderFXTarget>(menuObj);
				filterHolder->CreateAndSetFiltersToHUD(RE::HUDColorTypes::kGameplayHUDColor, 1.0f);
				shaderFXObjects.push_back(filterHolder.get());
				back = std::make_unique<RE::BSGFxShaderFXTarget>(panel);
				back->EnableShadedBackground(RE::HUDColorTypes::kMenuNoColorBackground, 1.0f);
				shaderFXObjects.push_back(back.get());
				REX::INFO("strip: made, {} shown, drawn {}", pad ? "gamepad buttons" : "keys", ok ? "ok" : "with problems");
				return ok;
			}

			// ten rows of five small cards each: a bar for the one she has, the cards that make the hand, those that are only there, their ranks
			bool DrawList(Movie& a_movie, const char* a_font)
			{
				a_movie.CreateObject(&sheet, "flash.display.Sprite");
				if (!sheet.IsObject() || !Add(menuObj, sheet)) {
					return false;
				}
				bool ok = AddShape(a_movie, sheet, sheetBack, {}) && Fill(sheetBack, { Box(kListX, kListY, kListWide, kListHigh) }, 0x000000, 0.6);
				Value lines;
				ok = AddShape(a_movie, sheet, lines, { Line(kListX, kListX + kListWide, kListY, 1), Line(kListX, kListX + kListWide, kListY + kListHigh, -1) }) && ok;
				ok = AddText(a_movie, sheet, sheetSays, a_font, 13.0, kListX + 12.0, kListY + 20.0, 270.0) && ok;
				const auto title = Texts::Say(Texts::Id::ListTitle);
				sheetSays.SetMember("text", Value(title.c_str()));
				Fit(sheetSays, kListWide - 24.0, kListY + 20.0);
				sheetSays.SetMember("alpha", Value(0.75));
				double small = 1.0;  // the names all have one size
				for (int k = 0; k < Poker::kLines; ++k) {
					auto&        r = rows[k];
					const auto&  l = kList[k];
					const double top = RowTop(k);
					a_movie.CreateObject(&r.holder, "flash.display.Sprite");
					ok = r.holder.IsObject() && Add(sheet, r.holder) && AddShape(a_movie, r.holder, r.lit, { Box(kListX + 4.0, top, kListWide - 8.0, kListRow - 1.0) }) && ok;
					ok = AddShape(a_movie, r.holder, r.main, {}) && AddShape(a_movie, r.holder, r.rest, {}) && ok;
					ok = AddText(a_movie, r.holder, r.name, a_font, 18.0, kListX + 12.0, top + kListRow * 0.5 + 6.0, 270.0) && ok;
					const auto name = Texts::HandKind(k);
					r.name.SetMember("text", Value(name.c_str()));
					small = std::min(small, Part(Number(r.name, "textWidth"), CardLeft(0) - 4.0 - (kListX + 12.0)));
					for (int i = 0; i < 5; ++i) {
						ok = AddText(a_movie, r.holder, r.rank[i], a_font, kListCardHigh * 0.44, 0.0, top + (kListRow - 1.0 - kListCardHigh) * 0.5 + kListCardHigh * 0.47, kListCard + 8.0) && ok;
						r.rank[i].SetMember("text", Value(kRanks[l.cards[i] % 13]));
						r.rank[i].SetMember("x", Value(CardLeft(i) + (kListCard - Number(r.rank[i], "textWidth")) * 0.5 - kGutter));
					}
				}
				for (int k = 0; k < Poker::kLines; ++k) {
					Scale(rows[k].name, small, RowTop(k) + kListRow * 0.5 + 6.0);
				}
				sheet.SetMember("visible", Value(false));
				return ok;
			}

			static double RowTop(int a_line) { return kListY + kListHead + (Poker::kLines - 1 - a_line) * kListRow; }
			static double CardLeft(int a_index) { return kListX + kListWide - 10.0 - (5 - a_index) * (kListCard + 2.5); }

			void RefreshList()
			{
				const auto& l = view.list;
				sheet.SetMember("visible", Value(l.on));
				if (!l.on || (l.has == listHas && l.can == listCan)) {
					return;
				}
				listHas = l.has;
				listCan = l.can;
				for (int k = 0; k < Poker::kLines; ++k) {
					auto&               r = rows[k];
					const bool          lit = k == l.has, open = l.has < 0 || lit || (k > l.has && (l.can >> k & 1));  // still to be had, and better than what she has
					const std::uint32_t ink = lit ? 0x000000 : kWhite;
					r.lit.SetMember("visible", Value(lit));
					r.holder.SetMember("alpha", Value(open ? 1.0 : kListDim));
					r.name.SetMember("textColor", Value(ink));
					std::array<std::vector<Outline>, 2> parts;
					for (int i = 0; i < 5; ++i) {
						const int    card = kList[k].cards[i];
						const double x = CardLeft(i), y = RowTop(k) + (kListRow - 1.0 - kListCardHigh) * 0.5;
						const bool   counts = i < kList[k].count;
						auto&        into = parts[counts ? 0 : 1];
						into.push_back(Box(x, y, kListCard, kListCardHigh));
						into.push_back(Box(x + 1.0, y + 1.0, kListCard - 2.0, kListCardHigh - 2.0));
						std::ranges::move(Suit(card / 13, x + kListCard * 0.5, y + kListCardHigh * 0.74, kListCardHigh * 0.185), std::back_inserter(into));
						r.rank[i].SetMember("textColor", Value(ink));
						r.rank[i].SetMember("alpha", Value(counts ? 1.0 : kListRest));
					}
					Fill(r.main, parts[0], ink);
					Fill(r.rest, parts[1], ink, kListRest);
				}
			}

			// "Settler wins" and under it with what; as wide as its words, framed as the strip is
			void RefreshWon()
			{
				const bool there = !view.won.who.empty();
				won.SetMember("visible", Value(there));
				whole.SetMember("visible", Value(!there || !view.won.alone));
				if (!there) {
					wonThere = wonLeft = wonRight = wonLow = 0.0;
					won.SetMember("alpha", Value(0.0));
					return;
				}
				const bool with = !view.won.with.empty();
				wonWho.SetMember("text", Value(view.won.who.c_str()));
				wonWith.SetMember("text", Value(view.won.with.c_str()));
				wonWith.SetMember("visible", Value(with));
				const double who = Fit(wonWho, 1160.0, kWonTop + 35.0), hand = with ? Fit(wonWith, 1160.0, kWonTop + 66.0) : 0.0;
				const double wide = std::max(who, hand) + 2.0 * kWonPad, high = with ? 80.0 : 48.0, left = 640.0 - wide * 0.5;
				wonWho.SetMember("x", Value(640.0 - who * 0.5 - kGutter));
				wonWith.SetMember("x", Value(640.0 - hand * 0.5 - kGutter));
				wonLeft = left;
				wonRight = left + wide;
				wonLow = kWonTop + high;
				Fill(wonBox, { Box(left, kWonTop, wide, high) }, 0x000000, 0.5);
				Fill(wonEdge, { Line(left, left + wide, kWonTop, 1), Line(left, left + wide, kWonTop + high, -1) });
			}

			void Refresh()
			{
				{
					const std::scoped_lock lock(g_lock);
					view = g_view;  // kept here: the movie only points at the texts
					version = g_version;
				}
				if (Try::list) {
					RefreshList();
				}
				RefreshWon();
				for (int i = 0; i < 2 && !slim; ++i) {
					auto&      c = cards[i];
					const auto card = view.cards[i];
					const bool there = card != Poker::kNoCard;
					for (auto v : { &c.edge, &c.suit, &c.rank }) {
						v->SetMember("visible", Value(there));
						v->SetMember("alpha", Value(view.folded ? kDim : 1.0));
					}
					if (there) {
						c.rank.SetMember("text", Value(kRanks[card % 13]));
						Fill(c.suit, Suit(card / 13, kCardX + i * kCardStep + kCardWide * 0.5, kCardY + 45.0, 11.0));
					}
				}
				line.SetMember("text", Value(view.line.c_str()));
				Fit(line, at.right - 12.0 - at.textX, at.lineBase);
				RefreshFacts();
				if (const bool now = Gamepad(); now != pad) {
					pad = now;
					for (auto& h : hints) {  // another font for the buttons
						Value format;
						uiMovie->CreateObject(&format, "flash.text.TextFormat");
						format.SetMember("font", Value(pad ? "$Controller_Buttons" : "$MAIN_Font_Bold"));
						format.SetMember("size", Value(pad ? kHintGlyph : kHintSize));
						format.SetMember("color", Value(kWhite));
						h.glyph.SetMember("defaultTextFormat", format);
					}
					for (auto& h : looks) {
						Value format;
						uiMovie->CreateObject(&format, "flash.text.TextFormat");
						format.SetMember("font", Value(pad ? "$Controller_Buttons" : "$MAIN_Font_Bold"));
						format.SetMember("size", Value(pad ? kTabGlyph : kTabSize));
						format.SetMember("color", Value(kWhite));
						h.glyph.SetMember("defaultTextFormat", format);
					}
				}
				double                width = 0.0;
				std::array<double, 4> glyph{}, label{};
				for (int i = 0; i < 4; ++i) {
					const auto& b = view.buttons[i];
					const bool  there = !b.does.empty();
					hints[i].glyph.SetMember("visible", Value(there));
					hints[i].label.SetMember("visible", Value(there));
					if (there) {
						hints[i].glyph.SetMember("text", Value(pad ? b.pad : b.key));
						hints[i].label.SetMember("text", Value(b.does.c_str()));
						hints[i].label.SetMember("alpha", Value(b.dim ? kDim : 1.0));
						glyph[i] = Number(hints[i].glyph, "textWidth");
						label[i] = Number(hints[i].label, "textWidth");
						width += glyph[i] + kHintGap + label[i] + kHintSpace;
					}
				}
				const double part = Part(width - kHintSpace, at.right - at.left - 20.0);  // all of them alike
				double       x = (at.left + at.right - (width - kHintSpace) * part) * 0.5;
				for (int i = 0; i < 4; ++i) {
					if (!view.buttons[i].does.empty()) {
						Scale(hints[i].glyph, part, at.hintBase);
						Scale(hints[i].label, part, at.hintBase);
						hints[i].glyph.SetMember("x", Value(x - kGutter * part));
						hints[i].label.SetMember("x", Value(x + (glyph[i] + kHintGap - kGutter) * part));
						x += (glyph[i] + kHintGap + label[i] + kHintSpace) * part;
					}
				}
				double all = -kHintSpace * 0.7;
				for (int i = 0; i < 4; ++i) {
					if (const auto& b = view.looks[i]; !b.does.empty()) {
						looks[i].glyph.SetMember("text", Value(pad ? b.pad : b.key));
						looks[i].label.SetMember("text", Value(b.does.c_str()));
						all += Number(looks[i].label, "textWidth") + kHintGap + Number(looks[i].glyph, "textWidth") + kHintSpace * 0.7;
					}
				}
				const bool says = !view.has.empty() && !slim;  // what she has, at the left end. Both tabs share the strip's width
				if (says) {
					has.SetMember("text", Value(view.has.c_str()));
					all = std::max(all, 0.0) + Number(has, "textWidth") + 2.0 * kTabPad + 2.0;
				}
				const double small = Part(all, at.right - at.left - 2.0 * kTabPad);
				double       left = at.right - kTabPad;  // from the right end
				for (int i = 3; i >= 0; --i) {
					const auto& b = view.looks[i];
					auto&       h = looks[i];
					const bool  there = !b.does.empty();
					h.glyph.SetMember("visible", Value(there));
					h.label.SetMember("visible", Value(there));
					if (there) {
						Scale(h.glyph, small, at.tabBase);
						Scale(h.label, small, at.tabBase);
						left -= Number(h.label, "textWidth") * small;
						h.label.SetMember("x", Value(left - kGutter * small));
						left -= (kHintGap + Number(h.glyph, "textWidth")) * small;
						h.glyph.SetMember("x", Value(left - kGutter * small));
						left -= kHintSpace * 0.7 * small;
					}
				}
				const bool any = left < at.right - kTabPad;
				tab.SetMember("visible", Value(any));
				tabLeft = at.right;
				if (any) {
					left += kHintSpace * 0.7 * small - kTabPad;
					tabLeft = left;
					Fill(tab, { Box(left, at.tabTop, at.right - left, at.top - 2.0 - at.tabTop) }, 0x000000, 0.5);
				}
				has.SetMember("visible", Value(says));
				hasTab.SetMember("visible", Value(says));
				hasRight = at.left;
				if (says) {
					Scale(has, small, at.tabBase);
					hasRight = at.left + 2.0 * kTabPad + Number(has, "textWidth") * small;
					Fill(hasTab, { Box(at.left, at.tabTop, hasRight - at.left, at.top - 2.0 - at.tabTop) }, 0x000000, 0.5);
				}
			}

			// three columns; words that don't fit into them stand side by side over the whole width instead, and smaller if they have to
			void RefreshFacts()
			{
				std::array<double, 3> wide{};
				double                all = 0.0;
				int                   many = 0;
				bool                  fits = true;
				for (int i = 2, next = -1; i >= 0; --i) {
					facts[i].SetMember("text", Value(view.facts[i].c_str()));
					if (view.facts[i].empty()) {
						continue;
					}
					wide[i] = Number(facts[i], "textWidth");
					const double end = next < 0 ? at.right - 4.0 : at.textX + next * at.factStep - 6.0;
					fits = fits && at.textX + i * at.factStep + wide[i] <= end;
					all += wide[i];
					next = i;
					++many;
				}
				const double room = at.right - 14.0 - at.textX, least = 16.0;
				const double part = fits ? 1.0 : Part(all, room - least * (many - 1)), gap = many > 1 ? (room - all * part) / (many - 1) : 0.0;
				double       x = at.textX;
				for (int i = 0; i < 3; ++i) {
					if (!view.facts[i].empty()) {
						Scale(facts[i], part, at.factBase);
						facts[i].SetMember("x", Value((fits ? at.textX + i * at.factStep : x) - kGutter * part));
						x += wide[i] * part + gap;
					}
				}
			}

			// a dark plate with light letters; lit: a light plate with dark ones. Sized to its words
			void RefreshSigns()
			{
				{
					const std::scoped_lock lock(g_lock);
					signTexts = g_signs;
					signsVersion = g_signsVersion;
				}
				for (int i = 0; i < 6; ++i) {
					auto&       s = signs[i];
					const auto& t = signTexts[i];
					if (t.what.empty()) {
						s.holder.SetMember("visible", Value(false));
						continue;
					}
					const std::uint32_t ink = t.lit ? 0x000000 : kWhite;
					s.what.SetMember("text", Value(t.what.c_str()));
					s.amount.SetMember("text", Value(t.amount.c_str()));
					s.what.SetMember("textColor", Value(ink));
					s.amount.SetMember("textColor", Value(ink));
					const double what = Number(s.what, "textWidth"), amount = t.amount.empty() ? 0.0 : Number(s.amount, "textWidth");
					s.wide = std::max(what, amount) + 2.0 * kSignPad;
					s.high = t.amount.empty() ? kSignPad * 2.0 + kSignWhat : kSignPad * 2.0 + kSignWhat + 3.0 + kSignAmount;
					s.what.SetMember("x", Value((s.wide - what) * 0.5 - kGutter));
					s.amount.SetMember("x", Value((s.wide - amount) * 0.5 - kGutter));
					s.amount.SetMember("visible", Value(!t.amount.empty()));
					Fill(s.box, { Box(0.0, 0.0, s.wide, s.high) }, 0x000000, 0.5);
					Fill(s.edge, { Box(0.0, 0.0, s.wide, kThin), Box(0.0, s.high - kThin, s.wide, kThin) });  // as the strip's frame
					Fill(s.lit, { Box(0.0, 0.0, s.wide, s.high) });
					s.lit.SetMember("visible", Value(t.lit));
					s.holder.SetMember("alpha", Value(t.dim ? kSignDim : 1.0));
				}
			}

			// Somebody behind a big robot has his head nearly where the robot's is, and one sign lay on the other: neither could be read (cuts2, 2026-12-22). The one farther away goes up until it stands on the
			// nearer one's; where there is no room above, to the side. It gets there softly, and stays a little longer than it has to, or it would go up and down with every breath they take
			void Apart(SignShape& a_sign, double a_x, double a_y, std::span<const std::array<double, 4>> a_taken, float a_delta, double a_left, double a_right, double a_top)
			{
				constexpr double kGap = 3.0, kStays = 14.0, kSoon = 0.12, kLeap = 60.0;
				const auto       on = [&](double x, double y, double a_gap) {
					return std::ranges::find_if(a_taken, [&](const auto& t) { return x < t[0] + t[2] + a_gap && x + a_sign.wide + a_gap > t[0] && y < t[1] + t[3] + a_gap && y + a_sign.high + a_gap > t[1]; });
				};
				double x = a_x, y = a_y;
				double gap = a_sign.placed && (a_sign.asideTo != 0.0 || a_sign.upTo != 0.0) ? kStays : kGap - 0.01;
				for (std::size_t i = 0; i < a_taken.size(); ++i) {
					const auto t = on(x, y, gap);
					if (t == a_taken.end()) {
						break;
					}
					gap = kGap - 0.01;
					y = (*t)[1] - a_sign.high - kGap;
				}
				if (y < a_top + 4.0 || (y < wonLow + kGap && x < wonRight && x + a_sign.wide > wonLeft)) {  // no room above
					x = a_x;
					y = a_y;
					for (std::size_t i = 0; i < a_taken.size(); ++i) {
						const auto t = on(x, y, kGap - 0.01);
						if (t == a_taken.end()) {
							break;
						}
						const double right = (*t)[0] + (*t)[2] + kGap, left = (*t)[0] - a_sign.wide - kGap;
						x = (a_x + a_sign.wide * 0.5 >= (*t)[0] + (*t)[2] * 0.5 || left < a_left + 4.0) && right + a_sign.wide < a_right - 4.0 ? right : left;
					}
				}
				a_sign.asideTo = x - a_x;
				a_sign.upTo = y - a_y;
				const bool   leaps = !a_sign.placed || std::abs(a_x - a_sign.wasX) + std::abs(a_y - a_sign.wasY) > kLeap;  // it is new, or the camera is somewhere else
				const double part = leaps ? 1.0 : 1.0 - std::exp(-a_delta / kSoon);
				a_sign.aside += (a_sign.asideTo - a_sign.aside) * part;
				a_sign.up += (a_sign.upTo - a_sign.up) * part;
				a_sign.wasX = a_x;
				a_sign.wasY = a_y;
				a_sign.placed = true;
			}

			void MoveSigns(float a_delta)
			{
				std::array<std::array<float, 3>, 6> heads;
				std::array<Body, 6>                 bodies;
				{
					const std::scoped_lock lock(g_lock);
					heads = g_signsAt;
					bodies = g_bodies;
				}
				// The stage lies whole in the part of the screen that the game gives its menus: the whole of it at 16:10, where there is more above and below than 720, and the middle 16:9 of a wider one (wide1, wide2, 2026-12-21).
				auto                     seen = uiMovie->GetVisibleFrameRect();
				Scaleform::GFx::Viewport part{};
				uiMovie->GetViewport(&part);
				if (seen.x2 - seen.x1 < 1279.0f || seen.y2 - seen.y1 < 719.0f || part.width <= 0 || part.height <= 0 || part.bufferWidth <= 0 || part.bufferHeight <= 0) {
					seen.x1 = seen.y1 = 0.0f;
					seen.x2 = 1280.0f;
					seen.y2 = 720.0f;
					part.left = part.top = 0;
					part.width = part.height = part.bufferWidth = part.bufferHeight = 1;
				}
				const double perWide = static_cast<double>(part.bufferWidth) / part.width, perHigh = static_cast<double>(part.bufferHeight) / part.height;
				const double fromLeft = static_cast<double>(part.left) / part.width, fromTop = static_cast<double>(part.top) / part.height;
				if (!saidSeen) {
					saidSeen = true;
					REX::INFO("strip: {:.0f} {:.0f} to {:.0f} {:.0f} of its stage are drawn at {} {}, {} x {}, of {} x {}", seen.x1, seen.y1, seen.x2, seen.y2, part.left, part.top, part.width, part.height, part.bufferWidth, part.bufferHeight);
				}
				std::array<int, 6> order{ 0, 1, 2, 3, 4, 5 };
				std::ranges::stable_sort(order, {}, [&](int i) { return heads[i][2]; });  // who sits nearest first: his sign stays at his head
				std::array<std::array<double, 4>, 12> taken{};  // the signs of those nearer, then the bodies before somebody
				std::array<int, 6>                    his{ -1, -1, -1, -1, -1, -1 };
				int                                   many = 0;
				const auto                            stageX = [&](float a_across) { return seen.x1 + (a_across * perWide - fromLeft) * (seen.x2 - seen.x1); };
				const auto                            stageY = [&](float a_down) { return seen.y1 + (a_down * perHigh - fromTop) * (seen.y2 - seen.y1); };
				for (const int i : order) {
					auto&      s = signs[i];
					const bool there = !signTexts[i].what.empty() && heads[i][2] > 0.0f;
					s.holder.SetMember("visible", Value(there));
					if (!there) {
						s.placed = false;
					} else {
						const double headX = stageX(heads[i][0]), headY = stageY(heads[i][1]);
						const double x = std::clamp(headX - s.wide * 0.5, seen.x1 + 4.0, seen.x2 - 4.0 - s.wide);  // a head near the picture's edge: its sign stays whole
						double       y = std::max(headY - s.high, seen.y1 + 4.0);
						if (x < at.right && x + s.wide > at.left) {  // seen from steeply above, somebody near sits behind the strip: his sign stands on it, not in it (room2, 2026-12-21)
							y = std::min(y, (x + s.wide > tabLeft || x < hasRight ? at.tabTop : at.top) - 3.0 - s.high);
						}
						if (x < wonRight && x + s.wide > wonLeft && y < wonLow + 3.0) {  // and one behind the message about a win hangs under it (Camera Cuts off, win5, 2026-12-22)
							y = wonLow + 3.0;
						}
						if (Try::signsApart) {
							// Somebody whom Drinking Buddy hides whole had his sign in the middle of the lid, under Buddy's own: it looked as if Buddy had folded (lid3, 2026-12-22). A sign whose middle is over a
							// nearer one's body goes over that one's sign, and leaves its place free while there is none
							std::size_t all = static_cast<std::size_t>(many);
							for (int j = 0; j < 6 && Try::signsHidden; ++j) {
								const auto& b = bodies[j];
								if (b.far <= 0.0f || b.far >= heads[i][2]) {
									continue;
								}
								const double left = stageX(b.left) + s.wide * 0.5, right = stageX(b.right) - s.wide * 0.5, lid = stageY(b.top);
								const double top = his[j] >= 0 ? std::min(lid, taken[his[j]][1]) : lid - s.high;
								if (right > left) {
									taken[all++] = { left, top, right - left, stageY(b.bottom) - top };
								}
							}
							Apart(s, x, y, { taken.data(), all }, a_delta, seen.x1, seen.x2, seen.y1);
							his[i] = many;
							taken[many++] = { x + s.asideTo, y + s.upTo, s.wide, s.high };
						}
						s.holder.SetMember("x", Value(x + s.aside));
						s.holder.SetMember("y", Value(y + s.up));
					}
				}
			}

			const bool                               slim;
			const Layout                             at;
			std::unique_ptr<RE::BSGFxShaderFXTarget> back;
			std::array<SignShape, 6>                 signs;
			std::array<Sign, 6>                      signTexts;
			int                                      signsVersion{ -1 };
			bool                                     saidSeen{ false };
			std::array<CardFace, 2>                  cards;
			std::array<Hint, 4>                      hints;
			std::array<Hint, 4>                      looks;
			std::array<Row, Poker::kLines>           rows;
			Value                                    sheet, sheetBack, sheetSays, has, hasTab;
			int                                      listHas{ -2 };
			std::uint16_t                            listCan{ 0 };
			Value                                    tab;
			Value                                    whole, won, wonBox, wonEdge, wonWho, wonWith;
			double                                   wonLeft{ 0.0 }, wonRight{ 0.0 }, wonLow{ 0.0 };  // where it lies; the signs keep out of it
			double                                   wonThere{ 0.0 };  // 0 to 1: how much of the message is to be seen yet
			double                                   tabLeft, hasRight;  // where the right tab begins and the left one ends; the strip's ends without them
			std::array<Value, 3>                     facts;
			Value                                    line, frame;
			View                                     view;
			int                                      version{ -1 };
			bool                                     pad{ false }, ready{ false };
		};

		RE::IMenu* Create(const RE::UIMessage&)
		{
			return new Screen;
		}
	}

	bool Gamepad()
	{
		const auto devices = RE::BSInputDeviceManager::GetSingleton();
		return asPad || (devices && devices->IsGamepadConnected());
	}

	void Register()
	{
		if (const auto ui = RE::UI::GetSingleton(); ui && !g_registered.exchange(true)) {
			ui->RegisterMenu(kMenuName, Create);
		}
	}

	void Set(const View& a_view)
	{
		static bool again = false;  // the setting was changed while it is open: it goes and comes back in its other form
		if (again && !g_open) {
			again = false;
			Show(true);
		} else if (!again && g_open && g_wanted && g_slim != Slim()) {
			again = true;
			Show(false);
		}
		// Every loading screen closes all menus, and the old game can show a short one more after a load, when the hand goes on already (og_exit3, 2026-12-26): then it comes back, once for each time
		if (g_lost && g_wanted && !g_open) {
			if (const auto ui = RE::UI::GetSingleton(); ui && !ui->GetMenuOpen("LoadingMenu")) {
				g_wanted = false;
				Show(true);
			}
		}
		const std::scoped_lock lock(g_lock);
		if (a_view != g_view) {
			g_view = a_view;
			++g_version;
		}
	}

	void SetSigns(const std::array<Sign, 6>& a_signs)
	{
		const std::scoped_lock lock(g_lock);
		if (a_signs != g_signs) {
			g_signs = a_signs;
			++g_signsVersion;
		}
	}

	void PlaceSigns(const std::array<std::array<float, 3>, 6>& a_at, const std::array<Body, 6>& a_bodies)
	{
		const std::scoped_lock lock(g_lock);
		g_signsAt = a_at;
		g_bodies = a_bodies;
	}

	void Show(bool a_show)
	{
		a_show = a_show && !Try::noStrip;
		if (g_registered && !g_failed && g_wanted != a_show) {
			if (const auto queue = RE::UIMessageQueue::GetSingleton()) {
				g_wanted = a_show;
				g_lost = false;
				queue->AddMessage(RE::BSFixedString(kMenuName), a_show ? RE::UI_MESSAGE_TYPE::kShow : RE::UI_MESSAGE_TYPE::kHide);
			}
		}
	}
}
