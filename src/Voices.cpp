#include "Voices.h"

#include "Engine.h"
#include "Forms.h"
#include "Guests.h"
#include "Try.h"

namespace Voices
{
	namespace
	{
#include "Voices.inc"

		struct Coming
		{
			RE::ObjectRefHandle who, to;
			Moment              moment;
			float               in;
		};

		std::vector<Coming>        g_coming;
		std::deque<std::uint16_t>  g_said;         // the last ones, not to be said again
		float                      g_quiet{ 0.0f };  // until the one who speaks is done, and a breath
		RE::ObjectRefHandle        g_speaker;        // of the last line, until it is known whether it was heard
		float                      g_since{ 0.0f };
		int                        g_spoken{ 0 };
		float                      g_trace{ -1.0f };  // test runs: until the next look
		std::mt19937               g_random{ std::random_device{}() };

		std::uint32_t VoiceOf(RE::Actor* a_who)
		{
			const auto base = a_who->GetNPC();
			const auto voice = base ? base->voiceType : nullptr;
			if (voice) {
				for (std::size_t i = 0; i < std::size(kVoices); ++i) {
					if (voice->GetFormID() == kVoices[i]) {
						return 1u << i;
					}
				}
			}
			return 0;
		}

		// The game loads a topic when it is first asked for, and ours comes without its quest; then nothing is built from its lines. Set once, it stays.
		void Link(RE::TESTopic* a_topic)
		{
			if (a_topic && !a_topic->ownerQuest) {
				a_topic->ownerQuest = Forms::Find<RE::TESQuest>(Forms::kQuest);
				REX::INFO("voices: the lines' topic had no quest, has it now: {}", a_topic->ownerQuest != nullptr);
			}
		}

		// what Papyrus' Say calls: a line of a topic, said by somebody to somebody
		void Speak(RE::TESObjectREFR* a_who, RE::TESTopic* a_topic, RE::TESTopicInfo* a_line, RE::TESObjectREFR* a_to)
		{
			using func_t = void (*)(RE::TESObjectREFR*, RE::TESTopic*, RE::TESTopicInfo*, RE::Actor*, RE::TESObjectREFR*, bool);
			static REL::Relocation<func_t> func{ REL::ID(2254291) };
			func(a_who, a_topic, a_line, nullptr, a_to, false);
		}

		// test runs: what the game makes of it
		void Trace(const char* a_when, RE::Actor* a_who)
		{
			const auto process = a_who->currentProcess;
			const auto high = process ? process->high : nullptr;
			REX::INFO("voices: {} {:08X} talks {}, bits {:08X}, timer {:.2f} of {:.2f}, level {}, high {}, fired {}, playing {}, failed {}, line {}, sound {:X}, lips {}", a_when, a_who->GetFormID(), a_who->IsTalking(),
				*reinterpret_cast<std::uint32_t*>(reinterpret_cast<std::uintptr_t>(a_who) + 0x2D0), a_who->voiceTimer, a_who->voiceLengthTotal, process ? *(reinterpret_cast<std::uint8_t*>(process) + 0xDF) : 255, high != nullptr,
				high && high->pCapLineFired, high && high->pCapLinePlaying, high && high->pCapLineFailed, high && high->greetTopic, high ? high->soundHandle[0].soundID : 0, high && high->lipSynchAnim);
			if (const auto item = high ? high->greetTopic : nullptr) {
				const auto r = item->GetCurrentResponse();
				REX::INFO("voices:   the game's item: line {:08X}, topic {:08X}, quest {:08X}, parts {}, now {}, speaker {}", item->info ? item->info->GetFormID() : 0, item->topic ? item->topic->GetFormID() : 0,
					item->quest ? item->quest->GetFormID() : 0, item->responses.size(), item->currentResponse, item->speaker == a_who);
				if (r) {
					REX::INFO("voices:   part \"{}\", file \"{}\", look {}, lips {}, sound form {}", r->text.c_str() ? r->text.c_str() : "", r->voice.c_str() ? r->voice.c_str() : "", r->useEmotion, r->soundLip, r->voiceSound != nullptr);
				}
			}
		}

		// One of our lines, with the sound of the game's line. The game names the file of a line after the line it shares its data with, if it has one. That other line would have to be in
		// memory, and the game only keeps the lines of running quests there; so for this one call it gets a stand-in: our line's own data under the number of the game's line.
		void Voice(RE::Actor* a_who, RE::TESTopic* a_topic, RE::TESTopicInfo* a_line, std::uint32_t a_game, RE::TESObjectREFR* a_to)
		{
			alignas(RE::TESTopicInfo) std::byte room[sizeof(RE::TESTopicInfo)];
			std::memcpy(room, a_line, sizeof(room));
			const auto game = reinterpret_cast<RE::TESTopicInfo*>(room);
			game->formID = a_game;  // Fallout4.esm is always the first file, so this is the whole number
			game->sourceFiles.array = nullptr;
			game->dataInfo = nullptr;
			a_line->dataInfo = game;
			Speak(a_who, a_topic, a_line, a_to);
			a_line->dataInfo = nullptr;
		}

		// five of our lines of small talk are what settlers say by themselves all day ("My back hurts, my feet hurt"): with the others' remarks gone these would still sound like them
		bool Farm(std::uint16_t a_line) { return a_line >= 0x91C && a_line <= 0x920; }

		// "Human, this not milk of human kindness. Only human beer.": Strong, and only beside Drinking Buddy (Arli, 2026-12-22: "if they would fit somewhere? It might be funny")
		bool Beer(std::uint32_t a_game) { return a_game == 0x135B1B; }

		bool Now(RE::Actor* a_who, Moment a_moment, RE::TESObjectREFR* a_to)
		{
			if (!a_who || a_who->IsDead(true) || !a_who->Get3D()) {
				return false;
			}
			const auto voice = VoiceOf(a_who);
			if (!voice) {
				return false;
			}
			auto moment = a_moment;
			std::vector<std::size_t> fits;
			const bool               buddy = Guests::BuddySits();
			for (int go = 0; go < 2 && fits.empty(); ++go) {
				for (std::size_t i = 0; i < std::size(kLines); ++i) {
					if (kLines[i].moment == static_cast<std::uint8_t>(moment) && kLines[i].voices & voice && !(Try::hush && Farm(kLines[i].id)) && (buddy || !Beer(kLines[i].game)) && std::ranges::find(g_said, kLines[i].id) == g_said.end()) {
						fits.push_back(i);
					}
				}
				moment = moment == Moment::kAllIn ? Moment::kRaise : moment == Moment::kTalk ? Moment::kWait : moment == Moment::kLaugh ? Moment::kReact : moment;  // who has nothing for this
			}
			if (fits.empty()) {
				return false;
			}
			const auto& line = kLines[fits[std::uniform_int_distribution<std::size_t>(0, fits.size() - 1)(g_random)]];
			const auto  topic = Forms::Find<RE::TESTopic>(kTopic);
			const auto  info = Forms::Find<RE::TESTopicInfo>(line.id);
			if (!topic || !info) {
				REX::WARN("voices: {:X} isn't there (topic {}, line {})", line.id, topic ? "yes" : "no", info ? "yes" : "no");
				enabled = false;
				return false;
			}
			Link(topic);
			Voice(a_who, topic, info, line.game, a_to);
			g_speaker = Engine::HandleOf(a_who);
			g_since = 0.0f;
			g_said.push_back(line.id);
			if (g_said.size() > 60) {
				g_said.pop_front();
			}
			g_quiet = static_cast<float>(line.tenths) / 10.0f + 1.2f;
			REX::INFO("says ({:08X}): {}", a_who->GetFormID(), line.text);
			return true;
		}
	}

	void Say(RE::Actor* a_who, Moment a_moment, float a_chance, RE::TESObjectREFR* a_to, float a_in)
	{
		if (!enabled || !a_who || a_who == RE::PlayerCharacter::GetSingleton() || std::uniform_real_distribution<float>(0.0f, 1.0f)(g_random) >= a_chance) {
			return;
		}
		g_coming.push_back({ Engine::HandleOf(a_who), Engine::HandleOf(a_to), a_moment, a_in });
	}

	void Update(float a_seconds)
	{
		g_quiet = std::max(0.0f, g_quiet - a_seconds);
		if (const auto who = Engine::AsActor(g_speaker)) {
			g_since += a_seconds;
			const bool talks = who->IsTalking();
			if (g_trace >= 0.0f && (g_trace -= a_seconds) < 0.0f) {
				Trace("later", who);
				g_trace = g_since < 1.5f ? 0.4f : -1.0f;
			}
			if (talks || g_since > 2.5f) {
				g_spoken += talks ? 1 : 0;
				if (!talks) {
					REX::WARN("voices: {:08X} was to speak but nothing was heard", who->GetFormID());
				}
				g_speaker = {};
			}
		}
		for (auto& c : g_coming) {
			c.in -= a_seconds;
		}
		for (std::size_t i = 0; i < g_coming.size(); ++i) {
			if (g_coming[i].in > 0.0f) {
				continue;
			}
			if (g_quiet <= 0.0f) {
				const auto c = g_coming[i];
				g_coming.erase(g_coming.begin() + static_cast<std::ptrdiff_t>(i));
				const auto to = c.to.get();
				Now(Engine::AsActor(c.who), c.moment, to.get());
				return;
			}
			if (g_coming[i].in < -1.5f) {  // too late for it
				g_coming.erase(g_coming.begin() + static_cast<std::ptrdiff_t>(i));
				--i;
			}
		}
	}

	void Try(RE::Actor* a_who, std::uint32_t a_topic, std::uint32_t a_line, RE::TESObjectREFR* a_to)
	{
		const auto topic = RE::TESForm::GetFormByID<RE::TESTopic>(a_topic);
		const auto line = a_line ? RE::TESForm::GetFormByID<RE::TESTopicInfo>(a_line) : nullptr;
		if (!a_who || !topic || (a_line && !line)) {
			REX::WARN("voices: nothing to try ({}, topic {:X}, line {:X})", a_who != nullptr, a_topic, a_line);
			return;
		}
		Trace("before", a_who);
		for (auto r = line ? line->responses.head : nullptr; r; r = r->pNext) {
			REX::INFO("voices:   the line's own part: \"{}\", number {}", r->GetResponseText() ? r->GetResponseText() : "", reinterpret_cast<std::uint8_t*>(r)[0x12]);
		}
		if (line && line->GetFormID() >> 24 == 0xFE) {
			Link(topic);
		}
		const auto ours = std::ranges::find_if(kLines, [&](const auto& l) { return line && (line->GetFormID() & 0xFFF) == l.id && line->GetFormID() >> 24 == 0xFE; });
		if (ours != std::end(kLines)) {
			Voice(a_who, topic, line, ours->game, a_to);
		} else {
			Speak(a_who, topic, line, a_to);
		}
		Trace("after", a_who);
		g_speaker = Engine::HandleOf(a_who);
		g_since = 0.0f;
		g_trace = 0.2f;
	}

	int Spoken() { return g_spoken; }

	// 1.10.163 closes in this order: the dialogue menu's part (MenuTopicManager), the subtitles, and at last the people, who end their sentences only then and ask for the first two: a crash whenever
	// somebody speaks, with or without this mod. So everybody's sentence ends right before the first of the three goes. (Build 53 did it when the exit save was written: a conversation had begun its next
	// line by then, og_quit6, and it knew only the people at the table.) 1.11.240 has never done it
	void EndWell()
	{
		if (REX::FModule::GetExecutingModule().GetFileVersion() != REL::Version(1, 10, 163)) {
			return;
		}
		const REL::Relocation<void***> topics{ REL::ID(4796064) };  // as the game's own way of ending a sentence reads it (DA8ED0); CommonLibF4 has the number of something else for it
		const auto                     object = *topics;
		if (!object) {
			REX::WARN("no menu of topics yet: whoever speaks isn't stopped when the game closes");
			return;
		}
		using EndFn = void* (*)(void*, std::uint32_t);
		static EndFn before = nullptr;
		EndFn        mine = [](void* a_this, std::uint32_t a_how) -> void* {
			// the game's own mark on whoever is speaking, and what it looks for at the end: the radio stations have it too, wherever the player is (og_quit6: Codsworth was stopped, and Diamond City Radio crashed it)
			std::vector<RE::TESObjectREFR*> speak;
			{
				const auto& [forms, lock] = RE::TESForm::GetAllForms();
				const RE::BSAutoReadLock held{ lock };
				if (forms) {
					for (const auto& [id, form] : *forms) {
						if (form && (form->GetFormType() == RE::ENUM_FORM_ID::kREFR || form->GetFormType() == RE::ENUM_FORM_ID::kACHR)) {
							const auto who = static_cast<RE::TESObjectREFR*>(form);
							if (who->extraList && who->extraList->HasType(RE::EXTRA_DATA_TYPE::kSayToTopicInfo)) {
								speak.push_back(who);
							}
						}
					}
				}
			}
			for (const auto who : speak) {
				who->StopCurrentDialogue(true);  // as the game does it a moment later
				REX::INFO("the game closes: {:08X} was in the middle of a sentence{}", who->GetFormID(), who->extraList && who->extraList->HasType(RE::EXTRA_DATA_TYPE::kSayToTopicInfo) ? ", and still is" : "");
			}
			return before(a_this, a_how);
		};
		static_assert(static_cast<int>(RE::EXTRA_DATA_TYPE::kSayToTopicInfo) == 0x71);
		REL::Relocation<std::uintptr_t> table{ reinterpret_cast<std::uintptr_t>(*object) };
		before = reinterpret_cast<EndFn>(table.write_vfunc(0, reinterpret_cast<std::uintptr_t>(mine)));
	}

	void Forget()
	{
		g_coming.clear();
		g_speaker = {};
		g_quiet = 0.0f;
	}
}
