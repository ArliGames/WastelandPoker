#pragma once

// Our own records (tools\esp\make_esp.py has the same numbers)
namespace Forms
{
	inline constexpr const char* kPlugin = "WastelandPoker.esp";

	enum : std::uint32_t
	{
		kVersion = 0x800,
		kTableKeyword = 0x801,
		kTable = 0x802,
		kQuest = 0x803,
		kSitPackage = 0x804, kGoPackage = 0x806, kStayPackage = 0x80C,
		kLargeTable = 0x807, kLargerTable = 0x808,  // experiments, see Try.h
		kSaloonDoors = 0x834,  // ACTI, and 836, 838: the three pairs
		kDoorPush = 0x83B, kDoorCreakOut = 0x83C, kDoorCreakBack = 0x83D,  // SNDR: what is heard of them (Doors.cpp)
		kVaultTable = 0x820, kCasinoTable = 0x821,  // two more looks of the same table (Arli, 2026-12-21): the same places, the same pieces
		kSaloonSign = 0x830,  // the saloon (build 24): a static, only built; 832 and 833 were the door post; 834 to 839 are the doors, 83A the sign's view in the menu
		kFirstRobotPose = 0x8C0, kFirstRobotRest = 0x8C8, kMoreRobotRest = 0x8CC, kFirstPassing = 0x8D0,  // Protectron: sits, taps; Assaultron: sits, taps
		kTapSound = 0x81F,  // SNDR: a check
		kTossSound = 0x8EA, kShuffleSound = 0x8EB,  // SNDR: a card lands on the table; all cards go back to the deck
		kRobotNod = 0x81A,  // Protectron, Assaultron: the quiet win
		kMixedRobot = 0xD80,  // to DBF, and DC0 to DC5 for Drinking Buddy: robots of mixed parts, by what they are built of (Guests.cpp, BuiltAs) times four: waits, taps, nods, bets
		kGlow = 0x827,       // EFSH: the light on whoever has to decide (Glow.cpp)
		kGlowStrong = 0x82F, // the same, stronger (the setting Turn Glow, 82E)
		kMutant = 0x828,     // to 82D: a super mutant sits, taps, pushes, wins, sulks, scratches his head (Mutants.cpp)
		kMutantStares = 0x8E0,  // to 8E8: he looks at the first chair on his left, the second, to the fifth, and back; then the first and the fifth once more each, for somebody who leans on the table and for somebody who leans back
		kRobotPush = 0x824,  // Protectron, Assaultron: a bet (Arli, 2026-12-21)
		kWorkshopCategory = 0x809,  // the workshop category Wasteland Poker: its keyword, the recipe's filter, in the workshop's top row (Workshop.cpp)
		kFirstRest = 0xE00, kFirstRestPassing = 0xF9C, kFirstGoing = 0xFAA,  // our own ways of sitting, poses.py RESTS
		kFirstOther = 0xD00,  // some of their movements once more, for the other of the game's two slots: poses.py BOTH
		kFirstPose = 0x840,  // two for each pose of tools\esp\poses.py: the man's and the woman's
	};

	template <class T>
	T* Find(std::uint32_t a_id)
	{
		const auto data = RE::TESDataHandler::GetSingleton();
		const auto form = data ? data->LookupForm(a_id, kPlugin) : nullptr;  // untyped: a lookup with a type only finds exactly that record type (motorcycle builds 60 and 127)
		return form ? form->As<T>() : nullptr;
	}

	// Every table there is; whoever looks through many things asks once for these
	inline std::array<const RE::TESForm*, 5> Tables()
	{
		return { Find<RE::TESForm>(kTable), Find<RE::TESForm>(kVaultTable), Find<RE::TESForm>(kCasinoTable), Find<RE::TESForm>(kLargeTable), Find<RE::TESForm>(kLargerTable) };
	}

	inline bool IsTable(const RE::TESForm* a_base, const std::array<const RE::TESForm*, 5>& a_tables = Tables())
	{
		return a_base && std::ranges::find(a_tables, a_base) != a_tables.end();
	}
}
