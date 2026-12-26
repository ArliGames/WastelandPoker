#pragma once

// A soft rim of light on whoever has to decide (Arli, 2026-12-22, from Prominence Poker: "a subtle colored spotlight that glows a little bit for each character's turn. We could use the VATS highlight
// on the character, but hopefully we can do a calmer version of that"). An effect shader of our own (make_esp.py, WP_TurnGlow), put on and taken off as the game's scripts do it; it comes and goes softly by
// itself. Always equally strong (Arli, 2026-12-22: "keep it the same [...] most players will provide their own light and most of the time it will be in a building"). Try::glow.
namespace Glow
{
	inline std::atomic_int strength{ 1 };  // the setting Turn Glow: 0 off, 1 on, 2 stronger, which is a shader of its own (Arli, 2026-12-22: "an option in the settings for it to be a bit stronger or off")

	void On(RE::Actor* a_who);  // him and nobody else; nullptr: nobody. May be called with every picture
	void Off();                 // also before a save: an effect without an end would be written into it
}
