#pragma once
// Only for test runs (step handtrace): where the player's right arm is and what the body's animations are waiting for, at each of the body's updates, the game's own and ours
namespace HandTrace
{
	void For(float a_seconds);        // from now on
	void Mark(const char* a_what);    // a line of its own
}
