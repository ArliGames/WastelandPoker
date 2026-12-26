#include "Hush.h"
#include "Forms.h"

namespace Hush
{
	namespace
	{
		constexpr std::uint16_t kSpeaksUp = 1 << 0 | 1 << 1 | 1 << 7;  // hellos to the player, random conversations, idle chatter (2229644)
		constexpr std::uint32_t kOrders[]{ Forms::kSitPackage, Forms::kGoPackage, Forms::kStayPackage };
		constexpr const char*   kDistances[]{ "fAIMinGreetingDistance", "fAIIdleChatterDistance" };

		bool                                         g_on{ false };
		std::array<std::uint16_t, std::size(kOrders)> g_bits{};
		std::array<float, std::size(kDistances)>      g_far{};
	}

	void Set(bool a_on)
	{
		if (a_on == g_on) {
			return;
		}
		const auto settings = RE::GameSettingCollection::GetSingleton();
		if (!settings) {
			return;
		}
		g_on = a_on;
		for (std::size_t i = 0; i < std::size(kOrders); ++i) {
			if (const auto order = Forms::Find<RE::TESPackage>(kOrders[i])) {
				auto& bits = order->data.foBehaviorFlags;
				if (a_on) {
					g_bits[i] = bits;
				}
				bits = a_on ? static_cast<std::uint16_t>(bits & ~kSpeaksUp) : g_bits[i];
			}
		}
		std::string told;
		for (std::size_t i = 0; i < std::size(kDistances); ++i) {
			if (const auto far = settings->GetSetting(kDistances[i])) {
				if (a_on) {
					g_far[i] = far->GetFloat();
				}
				far->SetFloat(a_on ? 0.0f : g_far[i]);
				told += std::format(" {} {:.0f}", kDistances[i], far->GetFloat());
			}
		}
		REX::INFO("hellos and chatter {}:{}", a_on ? "off" : "as they were", told);
	}
}
