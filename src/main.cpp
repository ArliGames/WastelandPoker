// Wasteland Poker, an F4SE plugin. Build 0 (2026-12-19): nothing of the mod yet, only the log, the crash log and the test runs (TestMode.h).
#include "HandTrace.h"
#include "CrashLog.h"
#include "Cuts.h"
#include "Decks.h"
#include "Doors.h"
#include "Engine.h"
#include "Evenings.h"
#include "Platform.h"
#include "Play.h"
#include "Save.h"
#include "Session.h"
#include "Settings.h"
#include "Strip.h"
#include "Texts.h"
#include "TestMode.h"
#include "Try.h"
#include "Workshop.h"
#include "Glow.h"
#include "Guests.h"
#include "Voices.h"

namespace
{
	// Once a frame. The game updates the player in every view but the free camera's (the one our cuts use), and the free camera's state only in that one: both lead here.
	// The time is the game's: it stands still while the game does.
	void Frame()
	{
		static std::uint32_t last{ 0 };
		const auto           state = RE::BSGraphics::State::GetSingleton();
		const auto           timer = RE::BSTimer::GetSingleton();
		if (!state || !timer || state->frameCount == last) {
			return;
		}
		last = state->frameCount;
		struct Cost  // for the trace
		{
			double began{ Platform::NowSeconds() };
			~Cost() { Try::cost = static_cast<float>((Platform::NowSeconds() - began) * 1000.0); }
		} cost;
		const float seconds = std::clamp(timer->delta, 0.0f, 0.25f);
		Decks::Update(seconds);
		Doors::Update(seconds);  // they swing on while somebody talks
		const bool talking = Engine::Talking();
		Play::Talking(talking);
		if (talking) {
			Guests::Wait(seconds);
			return;  // the table waits
		}
		Play::Update(seconds);
		Evenings::Update(seconds);
		Session::Update(seconds);
		Voices::Update(seconds);
		Guests::Update(seconds);
	}

	using PlayerUpdateFn = void (*)(RE::Actor*, float);
	PlayerUpdateFn g_playerUpdate{ nullptr };
	void           PlayerUpdate(RE::Actor* a_player, float a_seconds)
	{
		HandTrace::Mark("before the player's update");
		g_playerUpdate(a_player, a_seconds);
		HandTrace::Mark("after the player's update");
		Frame();
	}

	using CameraUpdateFn = void (*)(RE::TESCameraState*, RE::BSTSmartPointer<RE::TESCameraState>&);
	CameraUpdateFn g_cameraUpdate{ nullptr };
	void           CameraUpdate(RE::TESCameraState* a_state, RE::BSTSmartPointer<RE::TESCameraState>& a_next)
	{
		g_cameraUpdate(a_state, a_next);
		HandTrace::Mark("after the camera's update");
		Frame();
	}

	void OnF4SEMessage(F4SE::MessagingInterface::Message* a_msg)
	{
		if (!a_msg) {
			return;
		}
		if (TestMode::Bare() && a_msg->type != F4SE::MessagingInterface::kGameDataReady) {
			return;
		}
		switch (a_msg->type) {
		case F4SE::MessagingInterface::kGameDataReady:
			REX::INFO("game data ready");
			if (TestMode::Bare()) {
				TestMode::DataReady();
				break;
			}
			Texts::Load();
			Strip::Register();
			Settings::Register();
			TestMode::DataReady();
			Workshop::AddCategory();
			Voices::EndWell();
			if (!TestMode::Running()) {
				Try::Build5();  // build 5: the animation day's parts on (Try.h)
			}
			break;
		case F4SE::MessagingInterface::kPreSaveGame:
			Glow::Off();
			Cuts::Forget();  // the game writes the camera in use into the save: loaded, the player had ours, with her body never faded in, and after a look at somebody never got theirs back (gone4, gone5, 2026-12-20)
			break;
		case F4SE::MessagingInterface::kPostLoadGame:
			{
				const auto camera = RE::PlayerCamera::GetSingleton();
				const auto me = RE::PlayerCharacter::GetSingleton();
				const auto high = me->currentProcess ? me->currentProcess->high : nullptr;
				int        state = -1;
				for (int i = 0; i < 13; ++i) {
					state = camera->cameraStates[i].get() == camera->currentState.get() ? i : state;
				}
				REX::INFO("game ready (post load game): camera state {}, body {}, fading {} {:.2f}", state, me->Get3D(false) ? "there" : "not there", high ? static_cast<int>(high->fadeState.get()) : -1, high ? high->fadeAlpha : -1.0f);
			}
			Doors::Forget();
			Save::Ready();
			break;
		case F4SE::MessagingInterface::kNewGame:
			REX::INFO("game ready (new game)");
			break;
		default:
			break;
		}
	}
}

F4SE_PLUGIN_LOAD(const F4SE::LoadInterface* a_f4se)
{
	F4SE::Init(a_f4se);
	REX::INFO("Wasteland Poker plugin loaded, runtime {}", a_f4se->RuntimeVersion().string());
	CrashLog::Install([](const char* a_line) { REX::INFO("{}", a_line); }, [] {});

	TestMode::Start();
	if (!TestMode::Bare()) {
		REL::Relocation<std::uintptr_t> player{ RE::VTABLE::PlayerCharacter[0] }, camera{ RE::VTABLE::FreeCameraState[0] };
		g_playerUpdate = reinterpret_cast<PlayerUpdateFn>(player.write_vfunc(0xCF, reinterpret_cast<std::uintptr_t>(&PlayerUpdate)));  // Actor::Update
		g_cameraUpdate = reinterpret_cast<CameraUpdateFn>(camera.write_vfunc(0x0B, reinterpret_cast<std::uintptr_t>(&CameraUpdate)));  // TESCameraState::Update
		Save::Register();
	}

	if (const auto messaging = F4SE::GetMessagingInterface(); !messaging || !messaging->RegisterListener(OnF4SEMessage)) {
		REX::ERROR("failed to register for F4SE's messages");
	}
	return true;
}
