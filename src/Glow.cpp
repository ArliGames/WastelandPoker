#include "Glow.h"

#include "Engine.h"
#include "Forms.h"

namespace Glow
{
	namespace
	{
		RE::ObjectRefHandle  g_who;
		RE::TESEffectShader* g_shader{ nullptr };  // the one he has

		// What EffectShader.Stop calls: marks this shader's effects on this reference as finished, and they fade out by the shader's own times (decompiled 1.11.240, rva DB5110)
		void Stop(RE::TESObjectREFR* a_who, RE::TESEffectShader* a_shader)
		{
			using func_t = void (*)(RE::ProcessLists*, RE::TESObjectREFR*, RE::TESEffectShader*);
			static REL::Relocation<func_t> func{ REL::ID(2234097) };
			func(RE::ProcessLists::GetSingleton(), a_who, a_shader);
		}
	}

	void On(RE::Actor* a_who)
	{
		const auto was = g_who.get();
		if (!strength) {
			a_who = nullptr;
		}
		const auto shader = reinterpret_cast<RE::TESEffectShader*>(Forms::Find<RE::TESForm>(strength == 2 ? Forms::kGlowStrong : Forms::kGlow));
		if (was.get() == a_who && (!a_who || shader == g_shader)) {  // the setting changed in the middle of a turn: he gets the other one (glow5, 2026-12-22: STRONG came only with the next turn)
			return;
		}
		if (was && g_shader) {
			Stop(was.get(), g_shader);
		}
		g_who = {};
		g_shader = shader;
		if (g_shader && a_who && a_who->Get3D()) {
			a_who->ApplyEffectShader(g_shader);
			g_who = Engine::HandleOf(a_who);
		}
	}

	void Off() { On(nullptr); }
}
