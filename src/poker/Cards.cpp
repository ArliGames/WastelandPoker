#include "Cards.h"

#include <bit>

namespace Poker
{
	namespace
	{
		// the highest rank of a straight in a set of ranks, -1 without one; the ace also counts below the two
		int StraightTop(std::uint32_t a_ranks)
		{
			const std::uint32_t r = (a_ranks << 1) | (a_ranks >> 12 & 1);
			const std::uint32_t run = r & (r >> 1) & (r >> 2) & (r >> 3) & (r >> 4);
			return run ? std::bit_width(run) - 1 + 3 : -1;
		}

		// the highest a_count ranks of a set, four bits each, the highest first
		std::uint32_t Top(std::uint32_t a_ranks, int a_count)
		{
			std::uint32_t out = 0;
			for (int i = 0; i < a_count; ++i) {
				const int top = static_cast<int>(std::bit_width(a_ranks)) - 1;
				out = out << 4 | static_cast<std::uint32_t>(top < 0 ? 0 : top);
				if (top >= 0) {
					a_ranks &= ~(1u << top);
				}
			}
			return out;
		}

		constexpr std::uint32_t Value(int a_category, std::uint32_t a_rest) { return static_cast<std::uint32_t>(a_category) << 20 | a_rest; }
		int                     High(std::uint32_t a_ranks) { return static_cast<int>(std::bit_width(a_ranks)) - 1; }

		constexpr const char* kNames[13][2]{ { "two", "twos" }, { "three", "threes" }, { "four", "fours" }, { "five", "fives" }, { "six", "sixes" }, { "seven", "sevens" }, { "eight", "eights" },
			{ "nine", "nines" }, { "ten", "tens" }, { "jack", "jacks" }, { "queen", "queens" }, { "king", "kings" }, { "ace", "aces" } };
	}

	std::uint32_t Evaluate(const Card* a_cards, int a_count)
	{
		std::uint32_t suits[4]{}, seen1 = 0, seen2 = 0, seen3 = 0, seen4 = 0;  // ranks seen at least once, twice, three times, four times
		for (int i = 0; i < a_count; ++i) {
			const std::uint32_t bit = 1u << Rank(a_cards[i]);
			suits[Suit(a_cards[i])] |= bit;
			seen4 |= seen3 & bit;
			seen3 |= seen2 & bit;
			seen2 |= seen1 & bit;
			seen1 |= bit;
		}
		std::uint32_t flush = 0;
		for (const auto s : suits) {
			if (std::popcount(s) >= 5) {
				flush = s;
			}
		}
		if (flush) {
			if (const int top = StraightTop(flush); top >= 0) {
				return Value(kStraightFlush, static_cast<std::uint32_t>(top));
			}
		}
		if (seen4) {
			const int q = High(seen4);
			return Value(kQuads, static_cast<std::uint32_t>(q) << 4 | Top(seen1 & ~(1u << q), 1));
		}
		if (seen3) {
			const int t = High(seen3);
			if (const std::uint32_t pairs = seen2 & ~(1u << t)) {
				return Value(kFullHouse, static_cast<std::uint32_t>(t) << 4 | static_cast<std::uint32_t>(High(pairs)));
			}
		}
		if (flush) {
			return Value(kFlush, Top(flush, 5));
		}
		if (const int top = StraightTop(seen1); top >= 0) {
			return Value(kStraight, static_cast<std::uint32_t>(top));
		}
		if (seen3) {
			const int t = High(seen3);
			return Value(kTrips, static_cast<std::uint32_t>(t) << 8 | Top(seen1 & ~(1u << t), 2));
		}
		if (seen2) {
			const int a = High(seen2);
			if (const std::uint32_t rest = seen2 & ~(1u << a)) {
				const int b = High(rest);
				return Value(kTwoPair, static_cast<std::uint32_t>(a) << 8 | static_cast<std::uint32_t>(b) << 4 | Top(seen1 & ~(1u << a) & ~(1u << b), 1));
			}
			return Value(kPair, static_cast<std::uint32_t>(a) << 12 | Top(seen1 & ~(1u << a), 3));
		}
		return Value(kHighCard, Top(seen1, 5));
	}

	std::uint16_t Reach(const Card* a_hole, const std::vector<Card>& a_board)
	{
		const int on = static_cast<int>(a_board.size());
		if (on < 3) {
			return kAllLines;
		}
		Card          all[7]{ a_hole[0], a_hole[1] };
		std::uint64_t gone = 1ull << a_hole[0] | 1ull << a_hole[1];
		for (int i = 0; i < on && i < 5; ++i) {
			all[2 + i] = a_board[i];
			gone |= 1ull << a_board[i];
		}
		std::uint16_t can = 0;
		const auto    count = [&] { can |= static_cast<std::uint16_t>(1 << LineOf(Evaluate(all, 7))); };
		if (on >= 5) {
			count();
			return can;
		}
		for (int a = 0; a < kDeck; ++a) {
			if (gone >> a & 1) {
				continue;
			}
			all[2 + on] = static_cast<Card>(a);
			if (on == 4) {
				count();
				continue;
			}
			for (int b = a + 1; b < kDeck; ++b) {
				if (!(gone >> b & 1)) {
					all[6] = static_cast<Card>(b);
					count();
				}
			}
		}
		return can;
	}

	const char* RankName(int a_rank, bool a_plural)
	{
		return a_rank >= 0 && a_rank < 13 ? kNames[a_rank][a_plural ? 1 : 0] : "?";
	}

	std::string CardName(Card a_card)
	{
		if (a_card >= kDeck) {
			return "--";
		}
		return std::string{ "23456789TJQKA"[Rank(a_card)], "cdhs"[Suit(a_card)] };
	}

	std::string WinName(std::uint32_t a_value)
	{
		const auto word = [&](int a_at, bool a_many) {
			std::string s = RankName(static_cast<int>(a_value >> (4 * a_at) & 15), a_many);
			s[0] = static_cast<char>(std::toupper(static_cast<unsigned char>(s[0])));
			return s;
		};
		switch (CategoryOf(a_value)) {
		case kHighCard:
			return word(4, false) + " High";
		case kPair:
			return "Pair of " + word(3, true);
		case kTwoPair:
			return "Two Pair with " + word(2, true) + " and " + word(1, true);
		case kTrips:
			return "Three of a Kind with " + word(2, true);
		case kStraight:
			return "Straight to the " + word(0, false);
		case kFlush:
			return "Flush, " + word(4, false) + " High";
		case kFullHouse:
			return "Full House with " + word(1, true) + " over " + word(0, true);
		case kQuads:
			return "Four of a Kind with " + word(1, true);
		case kStraightFlush:
			return (a_value & 15) == 12 ? std::string("Royal Flush") : "Straight Flush to the " + word(0, false);
		default:
			return "?";
		}
	}

	std::string HandName(std::uint32_t a_value)
	{
		const auto nibble = [&](int a_at) { return static_cast<int>(a_value >> (4 * a_at) & 15); };
		const auto one = [](int a_rank) { return std::string(RankName(a_rank, false)); };
		const auto many = [](int a_rank) { return std::string(RankName(a_rank, true)); };
		switch (CategoryOf(a_value)) {
		case kHighCard:
			return "High card, " + one(nibble(4));
		case kPair:
			return "Pair of " + many(nibble(3));
		case kTwoPair:
			return "Two pair, " + many(nibble(2)) + " and " + many(nibble(1));
		case kTrips:
			return "Three " + many(nibble(2));
		case kStraight:
			return "Straight to the " + one(nibble(0));
		case kFlush:
			return "Flush, " + one(nibble(4)) + " high";
		case kFullHouse:
			return "Full house, " + many(nibble(1)) + " over " + many(nibble(0));
		case kQuads:
			return "Four " + many(nibble(1));
		case kStraightFlush:
			return nibble(0) == 12 ? std::string("Royal flush") : "Straight flush to the " + one(nibble(0));
		default:
			return "?";
		}
	}
}
