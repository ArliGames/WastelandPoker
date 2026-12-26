#include "Player.h"

#include "HandRanks.h"

#include <algorithm>
#include <cmath>

namespace Poker
{
	namespace
	{
		constexpr Manner kTable[kManners]{
			{ "careful", 0.16f, 0.45f, 0.04f, -0.03f, 0.70f, 2.6f },
			{ "solid", 0.24f, 0.55f, 0.10f, 0.00f, 0.60f, 2.0f },
			{ "sharp", 0.26f, 0.75f, 0.22f, 0.00f, 0.95f, 2.4f },
			{ "curious", 0.50f, 0.20f, 0.05f, 0.12f, 0.15f, 1.8f },
			{ "bully", 0.38f, 0.90f, 0.35f, 0.04f, 0.35f, 1.3f },
			{ "reckless", 0.60f, 0.65f, 0.30f, 0.14f, 0.05f, 1.0f },
			{ "expert", 0.26f, 0.80f, 0.25f, 0.00f, 1.00f, 2.2f },  // the numbers only for the last few big blinds, all in or nothing
		};

		// an amount as a person would say it
		int Sensible(float a_amount, int a_bigBlind, int a_step)
		{
			const int unit = a_bigBlind >= 400 ? 100 : a_bigBlind >= 100 ? 50 : a_bigBlind >= 50 ? 25 : a_step;
			return static_cast<int>(std::lround(a_amount / static_cast<float>(unit))) * unit;
		}
	}

	const Manner& MannerOf(int a_kind)
	{
		return kTable[std::clamp(a_kind, 0, static_cast<int>(kManners) - 1)];
	}

	int MannerFor(std::uint32_t a_id)
	{
		if (Random{ a_id * 0x9E3779B1ull + 4099 }.Below(10) == 0) {  // by a draw of its own: everybody else stays as they were
			return kExpert;
		}
		constexpr int share[]{ kCareful, kSolid, kSolid, kSharp, kCurious, kCurious, kBully, kReckless };  // out of eight settlers
		Random        r{ a_id * 0x9E3779B1ull + 77 };
		return share[r.Below(static_cast<int>(std::size(share)))];
	}

	float HandRank(Card a_one, Card a_two)
	{
		const int  high = std::max(Rank(a_one), Rank(a_two)), low = std::min(Rank(a_one), Rank(a_two));
		const bool suited = Suit(a_one) == Suit(a_two);
		// rows are the first rank, columns the second; suited above the diagonal, unsuited below
		return (suited ? kHandRanks[low][high] : kHandRanks[high][low]) / 1000.0f;
	}

	float WinChance(const Card* a_hole, const Card* a_board, int a_boardCount, const float* a_tight, int a_others, int a_trials, Random& a_random)
	{
		Card rest[kDeck];
		int  count = 0;
		for (int c = 0; c < kDeck; ++c) {
			bool known = c == a_hole[0] || c == a_hole[1];
			for (int i = 0; i < a_boardCount; ++i) {
				known |= c == a_board[i];
			}
			if (!known) {
				rest[count++] = static_cast<Card>(c);
			}
		}
		Card mine[7]{ a_hole[0], a_hole[1] };
		for (int i = 0; i < a_boardCount; ++i) {
			mine[2 + i] = a_board[i];
		}
		float won = 0.0f;
		for (int t = 0; t < a_trials; ++t) {
			int        left = count;
			const auto draw = [&]() {
				const int  i = a_random.Below(left);
				const Card c = rest[i];
				rest[i] = rest[--left];
				rest[left] = c;
				return c;
			};
			Card theirs[kSeats][7];
			for (int o = 0; o < a_others; ++o) {
				for (int tries = 0;; ++tries) {  // cards they could have come in with
					theirs[o][0] = draw();
					theirs[o][1] = draw();
					if (tries >= 12 || HandRank(theirs[o][0], theirs[o][1]) <= a_tight[o]) {
						break;
					}
					left += 2;
				}
			}
			for (int i = a_boardCount; i < 5; ++i) {
				mine[2 + i] = draw();
			}
			const auto me = Evaluate(mine, 7);
			int        same = 1;
			bool       beaten = false;
			for (int o = 0; o < a_others && !beaten; ++o) {
				std::copy_n(mine + 2, 5, theirs[o] + 2);
				const auto v = Evaluate(theirs[o], 7);
				beaten = v > me;
				same += v == me;
			}
			if (!beaten) {
				won += 1.0f / static_cast<float>(same);
			}
		}
		return won / static_cast<float>(std::max(1, a_trials));
	}

	// The numbers of the calm way were found with tools\simtest\cash (2026-12-21): with caps that keep their worth nobody has a reason to hurry, and the stacks are deep
	Decision Decide(const Game& a_game, const Manner& a_manner, Random& a_random, float a_calm, bool a_shovers)
	{
		Decision   d;
		const int  me = a_game.Turn();
		const auto can = a_game.Choices();
		if (me < 0) {
			return d;
		}
		if (&a_manner == &kTable[kExpert] && a_game.At(me).chips + a_game.At(me).bet > 10 * a_game.Now().big) {
			return Expert(a_game, a_manner, a_random);
		}
		const auto& s = a_game.At(me);
		const int   big = a_game.Now().big;
		const int   pot = a_game.PotTotal();
		const float bigs = static_cast<float>(s.chips + s.bet) / static_cast<float>(big);  // how many big blinds deep
		const bool  preflop = a_game.On() == Street::kPreflop;
		int         others = 0, behind = 0, raisers = 0, callers = 0, deepest = 0;
		float       tight[kSeats]{};
		float       shover = 0.0f;  // how often the one whose all in is to be answered has gone all in (Habits::Shoving), 0 if it is no all in
		for (int i = 1; i < kSeats; ++i) {
			const auto& o = a_game.At((me + i) % kSeats);
			if (!o.dealt || o.folded) {
				continue;
			}
			// what their betting in this hand says about their cards, as far as this player notices
			const float paid = static_cast<float>(o.total) / static_cast<float>(big);
			float       range = paid <= 1.0f ? 0.85f : paid <= 4.0f ? 0.40f : paid <= 10.0f ? 0.25f : 0.16f;
			if (bigs < 12.0f) {
				range += 0.12f;  // short stacks push with more
			}
			if (a_shovers && o.chips == 0 && o.acted && o.last == Move::kRaise) {  // who goes all in in most hands does it with most hands, and anybody at the table can see that
				const float often = a_game.HabitsOf((me + i) % kSeats).Shoving();
				range = std::max(range, often);
				if (o.bet == a_game.HighestBet()) {
					shover = often;
				}
			}
			tight[others++] = range + (1.0f - range) * (1.0f - a_manner.sense) * 0.8f;
			behind += !o.acted && o.chips > 0;
			raisers += o.acted && o.last == Move::kRaise;
			callers += o.acted && o.last == Move::kCall;
			deepest = std::max(deepest, o.chips + o.bet);
		}
		// how much there is to lose: 0 with 15 big blinds or less, all of a_calm with 50 and more, for the smaller of the own stack and the deepest one against it
		const float deep = a_calm * std::clamp((std::min(bigs, static_cast<float>(deepest) / static_cast<float>(big)) - 15.0f) / 35.0f, 0.0f, 1.0f);
		const auto  stake = [&](float a_more) { return std::clamp((static_cast<float>(s.total) + a_more) / std::max(1.0f, static_cast<float>(s.chips + s.total)), 0.0f, 1.0f); };  // the part of the stack that is in after this
		const float mood = a_random.Between(-0.03f, 0.03f);  // nobody plays the same hand the same way every time
		const float think = a_manner.pace * a_random.Between(0.6f, 1.5f);

		const auto raiseTo = [&](float a_to, bool a_bluff) {
			if (can.maxTo == 0) {
				d.move = can.canCheck ? Move::kCheck : Move::kCall;
				return;
			}
			int to = std::clamp(Sensible(a_to, big, a_game.Step()), can.minTo, can.maxTo);
			if (deep > 0.0f && to - s.bet > (s.chips * 2) / 5 && d.chance < 0.80f + 0.12f * deep) {  // a raise that would drag everything in: only with a very good hand
				d.move = can.canCheck ? Move::kCheck : a_bluff ? Move::kFold : Move::kCall;
				return;
			}
			if (to - s.bet > (s.chips * 2) / 5 || to >= deepest) {  // with that much in, the rest goes too, as far as anybody can answer it
				to = to >= deepest && deepest < can.maxTo ? std::clamp(deepest, can.minTo, can.maxTo) : can.maxTo;
			}
			d.move = Move::kRaise;
			d.to = to;
			d.bluff = a_bluff;
		};
		const auto passOrFold = [&] { d.move = can.canCheck ? Move::kCheck : Move::kFold; };

		d.think = think;
		// against all in from somebody who does it in most hands: the better part of what he might hold, about half of it, the sharper the more; less with somebody else in already
		const float wide = raisers == 1 ? shover * 0.5f * (0.6f + 0.4f * a_manner.sense) / static_cast<float>(1 + callers) : 0.0f;
		if (preflop) {
			const float rank = HandRank(s.hole[0], s.hole[1]) + mood;
			d.chance = 1.0f - rank;
			float       play = a_manner.loose * (behind <= 1 ? 1.5f : behind == 2 ? 1.25f : 1.0f);  // more hands with fewer still to come
			play *= 1.0f - 0.3f * deep;
			play *= others <= 1 ? 2.0f : others == 2 ? 1.5f : others == 3 ? 1.2f : 1.0f;               // and with fewer at the table
			if (bigs <= 9.0f) {  // too short for anything but all in or nothing
				const float push = std::max(play * (raisers ? 0.55f : 1.1f) + (9.0f - bigs) * 0.035f, wide);
				if (rank < push) {
					if (can.maxTo > 0 && !(raisers && s.chips <= can.call)) {
						raiseTo(static_cast<float>(can.maxTo), false);
						if (d.move == Move::kRaise && deepest >= can.maxTo) {
							d.to = can.maxTo;
						}
					} else {
						d.move = can.canCheck ? Move::kCheck : Move::kCall;
					}
				} else if (!can.canCheck && can.call <= pot / 6 && rank < 0.8f) {
					d.move = Move::kCall;  // nearly free
				} else {
					passOrFold();
				}
				d.think = think * 1.3f;
				return d;
			}
			const float price = static_cast<float>(can.call) / static_cast<float>(std::max(1, pot + can.call));
			const float cost = static_cast<float>(can.call) / static_cast<float>(std::max(1, s.chips));
			if (raisers == 0) {
				if (rank < play * (0.35f + 0.5f * a_manner.push) && a_random.Chance(0.35f + 0.65f * a_manner.push)) {
					raiseTo(static_cast<float>(big) * (2.5f - 0.3f * deep + callers * (1.0f - 0.5f * deep) + a_random.Between(0.0f, 1.0f - 0.4f * deep)), false);
				} else if (can.canCheck) {
					d.move = Move::kCheck;
				} else if (rank < play) {
					d.move = Move::kCall;
				} else if (behind <= 2 && callers == 0 && a_random.Chance(a_manner.bluff * 0.5f)) {
					raiseTo(static_cast<float>(big) * 2.5f, true);  // after the blinds
				} else {
					passOrFold();
				}
			} else {
				const float in = stake(static_cast<float>(can.call));
				const float again = a_manner.loose * 0.22f * (others <= 2 ? 1.6f : 1.0f) / static_cast<float>(raisers) / (1.0f + deep * (raisers - 1 + 6.0f * in));  // the rarer the more it costs
				const float less = 1.0f - 0.75f * std::min(1.0f, deep * 2.5f * std::max(0.0f, in - 0.05f));
				const float call = less * play * (0.75f - a_manner.sense * 0.2f + a_manner.stubborn) / static_cast<float>(raisers) * (1.0f - std::min(0.7f, cost * 1.4f)) + (0.33f - price) * 0.25f * less;
				if (rank < again && a_random.Chance(0.3f + 0.7f * a_manner.push)) {
					raiseTo(static_cast<float>(a_game.HighestBet()) * a_random.Between(2.4f - 0.2f * deep, 3.2f - 0.6f * deep), false);
				} else if (rank < again || rank < call || rank < wide) {
					d.move = Move::kCall;
				} else if (cost < 0.12f && a_random.Chance(a_manner.bluff * 0.12f)) {
					raiseTo(static_cast<float>(a_game.HighestBet()) * 2.6f, true);
				} else {
					passOrFold();
				}
				d.think = think * (cost > 0.3f ? 2.2f : 1.4f);
			}
			return d;
		}

		const float chance = std::clamp(WinChance(s.hole, a_game.Board(), a_game.BoardCount(), tight, others, 260, a_random) + mood, 0.0f, 1.0f);
		d.chance = chance;
		const float even = 1.0f / static_cast<float>(others + 1);
		const float potf = static_cast<float>(pot);
		if (can.canCheck) {
			// a bet for value when ahead of the field, sometimes one with nothing
			const float strong = even + (1.0f - even) * (0.34f + 0.12f * deep);
			const bool  last = behind == 0;
			if (chance > strong && a_random.Chance(0.35f + 0.6f * a_manner.push)) {
				raiseTo(potf * a_random.Between(0.45f - 0.18f * deep, 0.5f - 0.075f * deep + (0.5f - 0.45f * deep) * a_manner.push), false);
			} else if (others <= 2 && chance < strong && a_random.Chance(a_manner.bluff * (last ? 0.9f : 0.45f) / static_cast<float>(others))) {
				raiseTo(potf * a_random.Between(0.4f, 0.75f), true);
			} else {
				d.move = Move::kCheck;
				d.think = think * 0.7f;
			}
			return d;
		}
		const float price = static_cast<float>(can.call) / (potf + static_cast<float>(can.call));
		const float size = static_cast<float>(can.call) / std::max(1.0f, potf - static_cast<float>(can.call));  // the bet against the pot before it
		const float worry = a_manner.sense * 0.10f * std::min(1.5f, size) * static_cast<float>(raisers > 0 ? raisers : 1) * (1.0f - shover);  // a big bet usually has something behind it, not from who bets everything every time
		const float real = chance - worry;
		const float in = stake(static_cast<float>(can.call));
		const float ask = 2.5f * deep * (0.16f + 0.14f * a_manner.sense) * std::max(0.0f, in - 0.02f);  // what the stake asks for on top of the price
		const float again = 0.5f + 0.3f * even + deep * 0.45f * stake(static_cast<float>(a_game.HighestBet()) * 2.0f + potf * 0.45f);
		const bool  cardsToCome = a_game.On() != Street::kRiver;
		d.think = think * (size > 0.6f ? 1.9f : 1.3f);
		if (real > again && real > price + 0.2f + ask && a_random.Chance((0.2f + 0.7f * a_manner.push) * (1.0f - 0.5f * deep)) && can.maxTo > 0) {
			raiseTo(static_cast<float>(a_game.HighestBet()) * 2.0f + potf * a_random.Between(0.3f, 0.6f) * (1.0f - 0.6f * deep), false);
		} else if (real > price + ask - a_manner.stubborn * (1.0f - 0.6f * std::min(1.0f, deep * 2.0f * in)) - (cardsToCome ? 0.02f : 0.0f)) {
			d.move = Move::kCall;
		} else if (others == 1 && can.maxTo > 0 && can.call < s.chips / 5 && a_random.Chance(a_manner.bluff * 0.14f)) {
			raiseTo(static_cast<float>(a_game.HighestBet()) * 2.8f, true);
		} else {
			d.move = Move::kFold;
			d.think = think * (price > 0.25f && chance > 0.3f ? 1.8f : 0.8f);
		}
		return d;
	}
}
