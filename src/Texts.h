#pragma once

#include <cstdint>
#include <initializer_list>
#include <string>
#include <vector>

// Every text of ours that isn't in the ESP, in the game's language. English is built in (Texts.inc); what Interface\Translations\WastelandPoker_<language>.txt says goes before it, line by line, so a missing file, a
// missing line or a wrong one leaves English there (Arli, 2026-12-26: "Yes, build it", for HumanKvas's question on Nexus).
namespace Texts
{
	enum class Id : int
	{
#define T(a_key, a_english) a_key,
#include "Texts.inc"
#undef T
		kAll
	};

	struct Slot
	{
		const char* name;   // "amount" fills {amount}; {Amount} begins with a capital and {AMOUNT} is all in capitals
		std::string value;
	};

	std::string Say(Id a_id, std::initializer_list<Slot> a_slots = {});
	std::string Number(int a_number);  // 1,500 as the language writes it

	enum class As  // where the name of a hand stands
	{
		kHand,  // over the strip: "Two pair, aces and fours"
		kSays,  // in the middle of a sentence: "a straight to the king"
		kWin,   // under the message about who has won: "Two Pair with Aces and Fours"
		kSign   // over a head: "PAIR OF ACES"
	};
	std::string Hand(std::uint32_t a_value, As a_as);
	std::string HandKind(int a_line);  // in the list: "Two pair"; a_line as Poker::LineOf

	struct Read
	{
		bool                     understood{ false };  // it is text at all
		int                      used{ 0 };
		std::vector<std::string> missing, wrong;       // keys that stay English; what is wrong with a line, in words
	};
	Read Take(const std::string& a_file);  // the whole content of a translators' file: UTF-16 or UTF-8. What was there before is forgotten
	void Load();                            // the one of the game's language, once its settings are there
	void LoadFile(const std::string& a_path, const std::string& a_what);
}
