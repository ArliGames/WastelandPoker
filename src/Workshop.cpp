#include "Workshop.h"

#include "Forms.h"

namespace Workshop
{
	void AddCategory()
	{
		const auto main = RE::TESForm::GetFormByID<RE::BGSListForm>(0x00106DA2);  // WorkshopMenuMain: the categories in the workshop's top row
		const auto ours = Forms::Find<RE::BGSKeyword>(Forms::kWorkshopCategory);
		if (!main || !ours) {
			REX::WARN("workshop category: {} not found", main ? "our keyword" : "WorkshopMenuMain");
			return;
		}
		if (!main->ContainsItem(ours)) {
			main->arrayOfForms.push_back(ours);
		}
		REX::INFO("workshop category Wasteland Poker: in the menu ({} categories)", main->arrayOfForms.size());
	}

	void LogMenu()
	{
		using Node = RE::Workshop::WorkshopMenuNode;
		static REL::Relocation<Node*> root{ REL::ID(4797365) };  // the menu's tree, built by StartWorkshop
		const auto name = [](const Node* a_node) -> std::string {
			if (!a_node) {
				return "-";
			}
			if (a_node->recipe && a_node->recipe->GetCreatedItem()) {
				return std::format("item {}", RE::TESFullName::GetFullName(*a_node->recipe->GetCreatedItem()));
			}
			return a_node->filterKeyword ? std::format("{} ({})", RE::TESFullName::GetFullName(*a_node->filterKeyword), a_node->filterKeyword->GetFormEditorID()) : "?";
		};
		std::string out;
		for (const auto& top : root->children) {
			out += std::format(" | {}: {} in it", name(top.get()), top->children.size());
			for (std::uint32_t i = 0; i < top->children.size() && i < 8; ++i) {
				out += std::format("{}{}", i ? ", " : " (", name(top->children[i].get()));
			}
			out += top->children.empty() ? "" : ")";
		}
		REX::INFO("workshop menu, top row{}", out);
		// does the game still take a table that stands for one of the workshop's things that people have to walk around (TESObjectREFR::UpdateDynamicNavmesh, rva 519A10, asks these two; the second also asks the recipe's conditions)
		static REL::Relocation<bool (*)(RE::TESObjectREFR*, bool)>                  byKind{ REL::ID(2194959) };
		static REL::Relocation<bool (*)(RE::TESObjectREFR*, RE::TESObjectREFR*)> byRecipe{ REL::ID(2194962) };
		const auto me = RE::PlayerCharacter::GetSingleton();
		const auto world = RE::TES::GetSingleton();
		const auto kinds = Forms::Tables();
		if (me && world) {
			world->ForEachReferenceInRange(me, 3000.0f, [&](RE::TESObjectREFR* a_ref) {
				if (a_ref && Forms::IsTable(a_ref->GetObjectReference(), kinds) && !a_ref->IsDeleted() && !a_ref->IsDisabled()) {
					REX::INFO("workshop: table {:08X} at {:.0f} {:.0f}: in the way by its kind {} {}, by its recipe {}", a_ref->GetFormID(), a_ref->GetPosition().x, a_ref->GetPosition().y, byKind(a_ref, true), byKind(a_ref, false), byRecipe(nullptr, a_ref));
				}
				return RE::BSContainer::ForEachResult::kContinue;
			});
		}
	}
}
