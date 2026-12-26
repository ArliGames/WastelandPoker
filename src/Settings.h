#pragma once

// The settings on the workshop's terminal and on the holotape made at a chemistry station (tools\esp\make_esp.py makes it and its menu): what applies to every table. The plugin hears which line was picked; the choices are kept with the save.
namespace Settings
{
	int  HandsPerLevel();     // how many hands until the blinds go up; 0: they stay
	bool Cuts();              // camera cuts
	bool Voices();
	bool Evenings();          // settlers play among themselves
	bool HandOnScreen();      // her cards and what they make on the strip; otherwise the slim one without (Arli, 2026-12-21: off by default)
	bool Caps();              // bottle caps in heaps on the table, otherwise chips; heard when a game begins
	bool Cash();              // a cash game: empty chairs are filled, it goes on until she leaves, the blinds stay, she may buy back in (Arli, 2026-12-21: switchable in the settings); on as it comes since build 28. Heard when a game begins

	int  Deck();              // which cards, a number out of tools\cards\decks.py; 0 as it comes

	void          Register();     // once, when the game's data is loaded
	std::uint32_t Saved();
	void          Restore(std::uint32_t a_saved);  // 0: as it comes
}
