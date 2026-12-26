#include "Decks.h"

#include "Forms.h"
#include "Settings.h"

namespace Decks
{
	namespace
	{
		constexpr float kNear = 4000.0f, kEvery = 2.0f;

		int   g_worn{ 0 };       // what the tables were last told to wear
		bool  g_other{ false };  // another deck than the one the model comes with has been chosen since the game was started: until then there is nothing to look after
		float g_look{ 0.0f };

		RE::BSShaderProperty* Shader(RE::NiAVObject* a_shape)
		{
			const auto geometry = a_shape ? a_shape->IsGeometry() : nullptr;
			return geometry ? static_cast<RE::BSShaderProperty*>(geometry->properties[1].get()) : nullptr;
		}

		// All cards, the pile and the backs of those that are still hidden. Their faces are blurred, the same for every deck
		int Dress(RE::NiAVObject* a_table, int a_deck)
		{
			auto sample = Shader(a_table->GetObjectByName(std::format("WP_Look{:02}", a_deck).c_str()));
			if (!sample) {
				sample = Shader(a_table->GetObjectByName("WP_Look00"));
			}
			if (!sample || !sample->material) {
				return -1;
			}
			// The pictures are compared, not the materials: a sample's own is one of a kind, and the cards get a copy of it that they share (2201A10)
			static REL::Relocation<void (*)(RE::BSShaderProperty*)> clearPasses{ REL::ID(2316284) };  // as TableTop's Redraw
			const auto picture = sample->GetBaseTexture();
			if (!picture) {
				return -1;
			}
			int        changed = 0;
			const auto wear = [&](RE::NiAVObject* a_shape) {
				if (const auto shader = Shader(a_shape); shader && shader->GetBaseTexture() != picture) {
					shader->SetMaterial(sample->material, false);
					clearPasses(shader);  // what has been drawn already goes on as it was: the pile and the others' cards kept their backs (deck4, 2026-12-25)
					++changed;
				}
			};
			const auto pile = a_table->GetObjectByName("WP_Deck");
			if (const auto shader = Shader(pile); shader && shader->GetBaseTexture() == picture) {
				return 0;  // the pile is the last to change: this table has it all
			}
			for (int i = 0; i < 52; ++i) {
				wear(a_table->GetObjectByName(std::format("WP_Card{:02}", i).c_str()));
			}
			for (int i = 0; i < 12; ++i) {
				if (const auto card = a_table->GetObjectByName(std::format("WP_Hidden{:02}", i).c_str())) {
					wear(card->GetObjectByName("WP_HiddenBack"));
				}
			}
			wear(pile);
			return changed;
		}
	}

	void Update(float a_seconds)
	{
		const int deck = Settings::Deck();
		g_other = g_other || deck != 0;
		if (!g_other) {
			return;
		}
		g_look -= a_seconds;
		if (deck == g_worn && g_look > 0.0f) {
			return;
		}
		g_worn = deck;
		g_look = kEvery;
		const auto world = RE::TES::GetSingleton();
		const auto me = RE::PlayerCharacter::GetSingleton();
		if (!world || !me) {
			return;
		}
		const auto kinds = Forms::Tables();
		world->ForEachReferenceInRange(me, kNear, [&](RE::TESObjectREFR* a_ref) {
			if (const auto root = a_ref && Forms::IsTable(a_ref->GetObjectReference(), kinds) && !a_ref->IsDeleted() && !a_ref->IsDisabled() ? a_ref->Get3D() : nullptr) {
				static bool said = false;
				if (const int changed = Dress(root, deck); changed > 0) {
					REX::INFO("table {:08X} has deck {} now: {} pieces changed", a_ref->GetFormID(), deck, changed);
				} else if (changed < 0 && !std::exchange(said, true)) {
					REX::WARN("table {:08X}: its model has no sample of a deck", a_ref->GetFormID());
				}
			}
			return RE::BSContainer::ForEachResult::kContinue;
		});
	}
}
