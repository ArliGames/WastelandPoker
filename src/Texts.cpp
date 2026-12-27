#include "Texts.h"

#include "Platform.h"
#include "poker/Cards.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <string_view>

// Without anything of the game: tools\simtest\texts_test.cpp tries it offline
namespace Texts
{
	namespace
	{
		constexpr std::size_t kAll = static_cast<std::size_t>(Id::kAll);

		struct Line
		{
			const char* key;
			const char* english;
		};
		constexpr std::array<Line, kAll> kLines{ {
#define T(a_key, a_english) { #a_key, a_english },
#include "Texts.inc"
#undef T
		} };

		std::array<std::string, kAll> g_other;           // in the game's language; empty: English
		std::string                   g_thousands{ "," };  // from Number1500

		constexpr Id Plus(Id a_first, int a_by) { return static_cast<Id>(static_cast<int>(a_first) + a_by); }
		static_assert(Plus(Id::CardTwo, 12) == Id::CardAce && Plus(Id::CardsTwo, 12) == Id::CardsAce);
		static_assert(Plus(Id::OutSecond, 4) == Id::OutSixth);
		static_assert(Plus(Id::ListHighCard, 9) == Id::ListRoyalFlush && Plus(Id::HandHighCard, 9) == Id::HandRoyalFlush && Plus(Id::SaysHighCard, 9) == Id::SaysRoyalFlush &&
					  Plus(Id::WinHighCard, 9) == Id::WinRoyalFlush && Plus(Id::SignHighCard, 9) == Id::SignRoyalFlush);

		const char* Text(Id a_id)
		{
			const auto i = static_cast<std::size_t>(a_id);
			return g_other[i].empty() ? kLines[i].english : g_other[i].c_str();
		}

		std::string Small(std::string_view a_text)  // of a slot's name: English letters only
		{
			std::string s(a_text);
			for (auto& c : s) {
				c = c >= 'A' && c <= 'Z' ? static_cast<char>(c + 32) : c;
			}
			return s;
		}

		// calls a_with(what stands between the braces); false: a brace without its other one
		template <class F>
		bool EachSlot(std::string_view a_text, F&& a_with)
		{
			for (std::size_t at = 0; (at = a_text.find_first_of("{}", at)) != std::string_view::npos;) {
				const auto end = a_text.find_first_of("{}", at + 1);
				if (a_text[at] != '{' || end == std::string_view::npos || a_text[end] != '}') {
					return false;
				}
				a_with(a_text.substr(at + 1, end - at - 1));
				at = end + 1;
			}
			return true;
		}

		bool HandLine(Id a_id) { return a_id >= Id::HandHighCard && a_id <= Id::SignRoyalFlush; }
		static_assert(static_cast<int>(Id::SignRoyalFlush) - static_cast<int>(Id::HandHighCard) == 39);

		std::vector<std::string> SlotsOf(Id a_id)
		{
			std::vector<std::string> all;
			if (HandLine(a_id)) {
				const int line = (static_cast<int>(a_id) - static_cast<int>(Id::HandHighCard)) % 10;
				all = { "card", "cards" };
				if (line == Poker::kTwoPair || line == Poker::kFullHouse) {
					all.insert(all.end(), { "other", "others" });
				}
				return all;
			}
			EachSlot(kLines[static_cast<std::size_t>(a_id)].english, [&](std::string_view s) { all.push_back(Small(s)); });
			return all;
		}

		std::string Trimmed(std::string_view a_text)
		{
			const auto blank = [](char c) { return c == ' ' || c == '\t' || c == '\r'; };
			while (!a_text.empty() && blank(a_text.front())) {
				a_text.remove_prefix(1);
			}
			while (!a_text.empty() && blank(a_text.back())) {
				a_text.remove_suffix(1);
			}
			return std::string(a_text);
		}

		// as UTF-8, whichever way it was saved; empty: none of the ways
		std::string Decoded(const std::string& a_file)
		{
			const auto byte = [&](std::size_t i) { return static_cast<unsigned char>(a_file[i]); };
			const auto wide = [&](std::size_t a_from, bool a_bigFirst) {
				std::u16string s;
				for (std::size_t i = a_from; i + 1 < a_file.size(); i += 2) {
					s += static_cast<char16_t>(a_bigFirst ? byte(i) << 8 | byte(i + 1) : byte(i + 1) << 8 | byte(i));
				}
				return Platform::Utf8(s);
			};
			if (a_file.size() >= 2 && byte(0) == 0xFF && byte(1) == 0xFE) {
				return wide(2, false);
			}
			if (a_file.size() >= 2 && byte(0) == 0xFE && byte(1) == 0xFF) {
				return wide(2, true);
			}
			if (a_file.find('\0') != std::string::npos) {  // without the mark at its beginning
				return wide(0, a_file[0] == '\0');
			}
			auto s = a_file.starts_with("\xEF\xBB\xBF") ? a_file.substr(3) : a_file;
			return Platform::IsUtf8(s) ? s : std::string{};
		}
	}

	std::string Say(Id a_id, std::initializer_list<Slot> a_slots)
	{
		const std::string_view text = Text(a_id);
		std::string            said;
		std::size_t            from = 0;
		EachSlot(text, [&](std::string_view a_slot) {
			const auto begin = static_cast<std::size_t>(a_slot.data() - text.data()) - 1;
			said += text.substr(from, begin - from);
			from = begin + a_slot.size() + 2;
			const auto name = Small(a_slot);
			const auto slot = std::ranges::find_if(a_slots, [&](const Slot& s) { return name == s.name; });
			if (slot == a_slots.end()) {
				return;
			}
			const auto capital = [](char c) { return c >= 'A' && c <= 'Z'; };
			if (!a_slot.empty() && std::ranges::all_of(a_slot, capital)) {
				said += Platform::Upper(slot->value);
			} else if (!a_slot.empty() && capital(a_slot[0])) {
				std::size_t first = slot->value.empty() ? 0 : 1;  // the first letter's bytes
				while (first < slot->value.size() && (static_cast<unsigned char>(slot->value[first]) & 0xC0) == 0x80) {
					++first;
				}
				said += Platform::Upper(slot->value.substr(0, first)) + slot->value.substr(first);
			} else {
				said += slot->value;
			}
		});
		said += text.substr(std::min(from, text.size()));
		return said;
	}

	std::string Number(int a_number)
	{
		auto s = std::to_string(a_number);
		for (int i = static_cast<int>(s.size()) - 3; i > (a_number < 0 ? 1 : 0); i -= 3) {
			s.insert(static_cast<std::size_t>(i), g_thousands);
		}
		return s;
	}

	std::string HandKind(int a_line) { return Say(Plus(Id::ListHighCard, std::clamp(a_line, 0, 9))); }

	std::string Hand(std::uint32_t a_value, As a_as)
	{
		// where the ranks lie in the value (Cards.cpp): the first and the second one that the name speaks of
		constexpr int kAt[10][2]{ { 4, 4 }, { 3, 3 }, { 2, 1 }, { 2, 2 }, { 0, 0 }, { 4, 4 }, { 1, 0 }, { 1, 1 }, { 0, 0 }, { 0, 0 } };
		const int     line = std::clamp(Poker::LineOf(a_value), 0, 9);
		const auto    rank = [&](int a_which, Id a_first) { return Say(Plus(a_first, std::min(static_cast<int>(a_value >> (4 * kAt[line][a_which]) & 15), 12))); };
		const Id      first = a_as == As::kHand ? Id::HandHighCard : a_as == As::kSays ? Id::SaysHighCard : a_as == As::kWin ? Id::WinHighCard : Id::SignHighCard;
		return Say(Plus(first, line), { { "card", rank(0, Id::CardTwo) }, { "cards", rank(0, Id::CardsTwo) }, { "other", rank(1, Id::CardTwo) }, { "others", rank(1, Id::CardsTwo) } });
	}

	Read Take(const std::string& a_file)
	{
		Read read;
		g_other = {};
		g_thousands = ",";
		const auto all = Decoded(a_file);
		read.understood = !all.empty();
		int number = 0;
		for (std::size_t at = 0; at < all.size();) {
			const auto end = std::min(all.find('\n', at), all.size());
			const auto line = Trimmed(std::string_view(all).substr(at, end - at));
			at = end + 1;
			++number;
			if (!line.starts_with("$WP_")) {  // a remark, or nothing
				continue;
			}
			const auto gap = line.find_first_of(" \t");
			const auto key = line.substr(0, gap);
			const auto text = gap == std::string::npos ? std::string{} : Trimmed(std::string_view(line).substr(gap));
			const auto known = std::ranges::find_if(kLines, [&](const Line& l) { return std::string_view(key).substr(4) == l.key; });
			const auto wrong = [&](const std::string& a_what) { read.wrong.push_back("line " + std::to_string(number) + ", " + key + ": " + a_what); };
			if (known == kLines.end()) {
				wrong("there is no such text in this version");
				continue;
			}
			if (text.empty()) {
				continue;  // counted as missing
			}
			const auto id = static_cast<Id>(known - kLines.begin());
			if (id == Id::Number1500) {
				if (text.size() < 4 || text[0] != '1' || !text.ends_with("500")) {
					wrong("this has to be the number 1500, with the sign your language puts after the 1");
					continue;
				}
				g_thousands = text.substr(1, text.size() - 4);
			}
			const auto may = SlotsOf(id);
			std::string odd;
			if (!EachSlot(text, [&](std::string_view s) { odd = std::ranges::find(may, Small(s)) == may.end() ? "{" + std::string(s) + "}" : odd; })) {
				wrong("a { without its }, or the other way round");
				continue;
			}
			if (!odd.empty()) {
				wrong(odd + " can't stand here");
				continue;
			}
			g_other[static_cast<std::size_t>(id)] = text;
		}
		for (std::size_t i = 0; i < kAll; ++i) {
			if (g_other[i].empty()) {
				read.missing.push_back(std::string("$WP_") + kLines[i].key);
			} else {
				++read.used;
			}
		}
		return read;
	}
}
