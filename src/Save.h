#pragma once

// What our mod writes next to a save (F4SE's co-save): a game that is being played, so that it goes on after a load and no caps are lost. The save itself has nothing of ours but the quest.
namespace Save
{
	void Register();
	void Ready();  // the load is done, the world is there
}
