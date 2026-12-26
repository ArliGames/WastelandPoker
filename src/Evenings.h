#pragma once

// Settlers playing among themselves: from 8 PM to midnight, the game's own hours for a settlement's free time, at the poker table nearest to the player, while she is near enough to see it.
// One chair stays free for her. Nothing of it costs or earns caps.
namespace Evenings
{
	void Update(float a_seconds);  // once a frame
	void Forget();                 // a load
	bool On();                     // people were called for a game of their own
	void Over();                   // the player sits down at the table: the table is hers now, whoever sits there stays
}
