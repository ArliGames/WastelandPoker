#pragma once

// While she sits at the table nobody greets her or chatters by himself: settlers near the player go on saying their hellos ("Hope you ain't one of them synths"), and at the table she is near them all the time (Arli, 2026-12-21).
// The game asks two things before anybody speaks up, and both are the game's own to set:
// - the order he follows has a bit each for hellos to the player, for talks with others and for idle chatter. Ours for the table have them on; here they go off, for those who sit at the table
// - how near she must be for a hello (fAIMinGreetingDistance) and for idle chatter (fAIIdleChatterDistance). The game reads each of them in one place only, the one that begins such lines (2232088)
// Lines said on demand don't ask: our own (Voices), a scene's, a quest's order to speak to her, somebody she talks to. Neither thing is written into a save.
namespace Hush
{
	void Set(bool a_on);  // changes something only when it isn't so already
}
