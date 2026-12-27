#pragma once

// What people say at the table: the game's own recorded lines (tools\esp\voices.py has the list). One at a time, never the same twice in an evening if it can be helped.
namespace Voices
{
	enum class Moment : std::uint8_t  // the order of MOMENTS in voices.py
	{
		kGreet,
		kTalk,
		kWait,  // somebody takes his time
		kHmm,
		kCall,
		kRaise,
		kAllIn,
		kFold,
		kWin,
		kLose,
		kReact,  // to what another one did
		kLaugh,
		kLeave,
		kTotal
	};

	inline std::atomic_bool enabled{ true };

	void Say(RE::Actor* a_who, Moment a_moment, float a_chance = 1.0f, RE::TESObjectREFR* a_to = nullptr, float a_in = 0.0f);  // a_in: seconds from now; nothing is said while another one speaks
	void Update(float a_seconds);
	void Forget();
	void EndWell();  // once, when the game is ready: in the old game everybody's sentence ends before the game closes, or it crashes there
	void Try(RE::Actor* a_who, std::uint32_t a_topic, std::uint32_t a_line, RE::TESObjectREFR* a_to);  // test runs: any line of any topic (the game's numbers; 0: the topic chooses)
	int  Spoken();  // test runs: how many lines were really heard (the game had the speaker's mouth moving to a sound)
}
