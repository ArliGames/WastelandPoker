#pragma once

// Cards and what a hand is worth. Nothing of Fallout 4 in here: tools\simtest\poker.cpp tests it offline.

#include <cstdint>
#include <string>
#include <vector>

namespace Poker
{
	using Card = std::uint8_t;  // 0 to 51: rank + 13 * suit. Rank 0 is the two, 12 the ace; suits are clubs, diamonds, hearts, spades

	constexpr Card kNoCard = 0xFF;
	constexpr int  kDeck = 52;

	constexpr int  Rank(Card a_card) { return a_card % 13; }
	constexpr int  Suit(Card a_card) { return a_card / 13; }
	constexpr Card MakeCard(int a_rank, int a_suit) { return static_cast<Card>(a_rank + 13 * a_suit); }

	enum Category : int
	{
		kHighCard,
		kPair,
		kTwoPair,
		kTrips,
		kStraight,
		kFlush,
		kFullHouse,
		kQuads,
		kStraightFlush
	};

	// what five to seven cards are worth: the better hand has the higher number, equal hands the same one. The category is in the bits from 20 up
	std::uint32_t Evaluate(const Card* a_cards, int a_count);
	constexpr int CategoryOf(std::uint32_t a_value) { return static_cast<int>(a_value >> 20); }

	// the ten hands of the list a player can look at (Strip): the categories, and the royal flush apart
	inline constexpr int           kLines = 10;
	inline constexpr std::uint16_t kAllLines = (1 << kLines) - 1;
	constexpr int LineOf(std::uint32_t a_value) { return CategoryOf(a_value) + (CategoryOf(a_value) == kStraightFlush && (a_value & 15) == 12 ? 1 : 0); }
	std::uint16_t Reach(const Card* a_hole, const std::vector<Card>& a_board);  // which of them can still come out with these two cards, a bit each; fewer than three cards in the middle: all

	std::string CardName(Card a_card);                // "Ah"
	std::string WinName(std::uint32_t a_value);       // "Two Pair with Aces and Fours", for the message over the winner (Arli, 2026-12-22: "Three of a Kind with Aces")
	std::string HandName(std::uint32_t a_value);      // "Two pair, aces and fours"
	const char* RankName(int a_rank, bool a_plural);  // "ace", "aces"

	// small and quick, and its whole state is one number, so a hand can be dealt again after loading a save
	struct Random
	{
		std::uint64_t state{ 1 };

		std::uint64_t Next()
		{
			std::uint64_t z = (state += 0x9E3779B97F4A7C15ull);
			z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull;
			z = (z ^ (z >> 27)) * 0x94D049BB133111EBull;
			return z ^ (z >> 31);
		}
		int   Below(int a_end) { return static_cast<int>(((Next() >> 32) * static_cast<std::uint64_t>(a_end)) >> 32); }
		float Unit() { return static_cast<float>(Next() >> 40) / 16777216.0f; }  // 0 to just under 1
		float Between(float a_low, float a_high) { return a_low + (a_high - a_low) * Unit(); }
		bool  Chance(float a_share) { return Unit() < a_share; }
	};
}
