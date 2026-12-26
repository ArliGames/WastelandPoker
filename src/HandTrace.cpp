#include "HandTrace.h"

#include "Engine.h"
#include "Platform.h"

namespace HandTrace
{
	namespace
	{
		double g_until{ 0.0 }, g_from{ 0.0 };
		using UpdateFn = void (*)(RE::TESObjectREFR*, float);
		UpdateFn g_update{ nullptr };

		bool On() { return g_until > 0.0 && Platform::NowSeconds() < g_until; }

		std::string Slots(RE::Actor* a_actor)
		{
			RE::BSTSmartPointer<RE::BSAnimationGraphManager> graphs;
			if (!static_cast<RE::IAnimationGraphManagerHolder*>(a_actor)->GetAnimationGraphManagerImpl(graphs) || !graphs || graphs->activeGraph >= graphs->graph.size()) {
				return "no graph";
			}
			const auto graph = reinterpret_cast<const std::byte*>(graphs->graph[graphs->activeGraph].get());
			const auto list = graph ? *reinterpret_cast<const std::byte* const*>(graph + 0x3A0) : nullptr;  // Engine::Loads
			const auto clips = list ? *reinterpret_cast<const std::byte* const*>(list) : nullptr;
			const auto size = list ? *reinterpret_cast<const std::uint32_t*>(list + 0x10) : 0u;
			std::string all = std::format("graph {} of {}:", graphs->activeGraph, graphs->graph.size());
			for (std::uint32_t i = 0; clips && i < size && i < 64; ++i) {
				const auto c = clips + i * 0x48;
				const int  used = static_cast<int>(c[0x40]), goes = static_cast<int>(c[0x41]);
				const auto name = *reinterpret_cast<const std::uint64_t*>(c);
				if (name || used || goes) {
					all += std::format(" {}={:04X}/{}{}{}", i, name >> 4 & 0xFFFF, used, goes ? "x" : "", *reinterpret_cast<void* const*>(c + 8) ? "r" : "-");
				}
			}
			return all;
		}

		std::string Arm(RE::Actor* a_actor)
		{
			const auto root = a_actor->Get3D(false);
			const auto upper = root ? root->GetObjectByName("RArm_UpperArm") : nullptr;
			const auto fore = root ? root->GetObjectByName("RArm_ForeArm1") : nullptr;
			const auto hand = root ? root->GetObjectByName("RArm_Hand") : nullptr;
			if (!upper || !fore || !hand) {
				return "no arm";
			}
			const auto& u = upper->local.rotate.entry[0];
			const auto& f = fore->local.rotate.entry[0];
			const auto  at = hand->world.translate - root->world.translate;
			return std::format("upper {:.3f} {:.3f} fore {:.3f} {:.3f} hand {:.1f} {:.1f} {:.1f}", u.x, u.y, f.x, f.y, at.x, at.y, at.z);
		}

		std::string Waits(RE::Actor* a_actor)
		{
			const auto process = a_actor->currentProcess;
			const auto high = process ? process->high : nullptr;
			const auto middle = process ? process->middleHigh : nullptr;
			if (!high || !middle) {
				return "no process";
			}
			return std::format("{} {}", Engine::Loads(a_actor) ? "WAITS for" : "has", high->loadingDynamicIdleFilename.c_str());
		}

		void Line(const char* a_what)
		{
			const auto player = RE::PlayerCharacter::GetSingleton();
			const auto state = RE::BSGraphics::State::GetSingleton();
			REX::INFO("HAND {:6.1f} ms picture {} thread {} {}: {} | {} | {}", (Platform::NowSeconds() - g_from) * 1000.0, state ? state->frameCount : 0, REX::W32::GetCurrentThreadId() % 100000, a_what, Arm(player), Waits(player), Slots(player));
		}

		void Update(RE::TESObjectREFR* a_ref, float a_delta)
		{
			g_update(a_ref, a_delta);
			if (On()) {
				Line(std::format("{} {:.4f}", a_delta == 0.05f ? "OURS" : "own ", a_delta).c_str());
			}
		}
	}

	void For(float a_seconds)
	{
		if (!g_update) {
			REL::Relocation<std::uintptr_t> player{ RE::VTABLE::PlayerCharacter[0] };
			g_update = reinterpret_cast<UpdateFn>(player.write_vfunc(0x9F, reinterpret_cast<std::uintptr_t>(&Update)));  // TESObjectREFR::UpdateAnimation
		}
		g_from = Platform::NowSeconds();
		g_until = g_from + a_seconds;
	}

	void Mark(const char* a_what)
	{
		if (On()) {
			Line(a_what);
		}
	}
}
