#pragma once

// The workshop category Wasteland Poker (Arli, 2026-12-20: "Own category only"): our keyword (ESP, WP_WorkshopCategory, the recipe's filter) goes into the game's main list of the
// workshop menu at load. A keyword straight in that list is a category whose recipes are right inside it, as the game's own Crafting and Quest are; a list there would be a folder
// that needs keywords under its first one (Workshop::StartWorkshop, rva 3B53E0). In memory only, every time the game loads: the game's records and the saves are not changed by it.
namespace Workshop
{
	void AddCategory();
	void LogMenu();  // tests: the menu the game built when the workshop was opened, its top row and what is in each
}
