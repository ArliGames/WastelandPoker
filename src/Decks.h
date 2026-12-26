#pragma once

// Which cards lie on the tables: chosen in the settings (Settings::Deck), worn by every table near the player, played at or not. The table's model brings a small hidden sample of each deck, WP_Look00, WP_Look01 ... (tools\nif\make_table.py), and
// the cards take over the sample's material. A new deck needs nothing here: tools\cards\decks.py says how to add one.
namespace Decks
{
	void Update(float a_seconds);
}
