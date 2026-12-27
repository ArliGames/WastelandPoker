#pragma once

#include "poker/Cards.h"

#include <array>
#include <string>

// The strip at the bottom of the screen: the player's cards, the pot, what it costs, what she can press. Only shown, never asked: the buttons come in through Input.
// A menu of our own over an empty file (Interface\WastelandPokerMenu.swf, tools\menu\make_swf.py); the game goes on and the view can be turned while it is there.
namespace Strip
{
	struct Button
	{
		const char* pad{ "" };  // the letter that draws it in the game's button font
		std::string key;        // on the keyboard: its name, as the player has set it (Keys.h)
		std::string does;       // empty: not there
		bool        dim{ false };
		bool        operator==(const Button&) const = default;
	};

	struct View
	{
		std::array<Poker::Card, 2> cards{ Poker::kNoCard, Poker::kNoCard };
		bool                       folded{ false };  // her cards are dim
		std::string                line;             // what has just happened, or what is asked
		std::array<std::string, 3> facts;            // "POT 340", "YOUR CHIPS 1,480", ...
		std::array<Button, 4>      buttons;
		std::array<Button, 4>      looks;            // on a tab of their own over the strip, at its right end: what can be held (Try::list, Try::looksAt), and leaving, always at the same place
		std::string                has;              // what she has, on a tab at the left end; only with the setting "HUD Card Display"
		struct List  // the ten hands, the strongest first (Arli, 2026-12-21: picture "B, thin"), as long as its button is held
		{
			bool          on{ false };
			int           has{ -1 };  // of Poker::LineOf; -1: she has no cards
			std::uint16_t can{ 0 };   // which can still come, a bit each
			bool          operator==(const List&) const = default;
		};
		List                       list;
		struct Won  // the message at the top when somebody has won (Try::winners)
		{
			std::string who, with;     // who empty: none
			bool        alone{ false };  // the strip is away meanwhile: the cards in the middle are where it is
			bool        operator==(const Won&) const = default;
		};
		Won                        won;
		bool                       operator==(const View&) const = default;
	};

	struct Sign  // over somebody's head (Signs.h)
	{
		std::string what, amount;  // what empty: none
		bool        lit{ false }, dim{ false };
		bool        operator==(const Sign&) const = default;
	};
	void SetSigns(const std::array<Sign, 6>& a_signs);
	struct Body  // somebody so big that he hides who sits behind him: where he is on the screen, in the same parts, and how far away; far 0: nobody
	{
		float left{ 0.0f }, top{ 0.0f }, right{ 0.0f }, bottom{ 0.0f }, far{ 0.0f };
	};
	void PlaceSigns(const std::array<std::array<float, 3>, 6>& a_at, const std::array<Body, 6>& a_bodies);  // the point under each sign's middle, as parts of the whole screen from the left and from the top; [2] 0: not on the screen

	void Register();              // once the game's data is loaded
	void Set(const View& a_view);  // what it shows from now on
	void Show(bool a_show);
	inline bool tellsSmall{ false };  // test runs: writes down which words had to be made smaller to fit
	inline bool asPad{ false };  // test runs: draw a controller's buttons although there is none
	bool Gamepad();               // buttons are shown for the gamepad
}
