#pragma once

// The saloon doors are heard (Arli, 2026-12-25, chosen from four rounds of clips in the ideas chat; docs\IDEAS.md): a push and a creak when somebody opens them, a creak each time they swing through the middle,
// two different ones in turn, softer the slower they are; none when they come to rest. The leaves move by the game's physics alone (tools\nif\make_doors.py): this only reads how far they are open.
namespace Doors
{
	void Update(float a_seconds);  // once a frame
	void Forget();                 // a load
}
