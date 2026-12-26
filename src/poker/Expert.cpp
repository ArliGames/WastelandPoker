// The one good player some tables have. The others look at their own cards and the price; this one asks what each move is worth against what everybody else is likely to hold,
// and how likely they are to fold: from what they did in this hand and how they have played since the game began (Habits). It sees nothing the others couldn't see.

#include "Player.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <numeric>

namespace Poker
{
	namespace
	{
		constexpr int kPairs = 1326;  // two cards out of 52
		constexpr int kTrials = 420;

		struct Pair
		{
			Card one, two;
		};
		const std::array<Pair, kPairs>& Pairs()
		{
			static const auto all = [] {
				std::array<Pair, kPairs> out{};
				for (int a = 1, i = 0; a < kDeck; ++a) {
					for (int b = 0; b < a; ++b) {
						out[i++] = { static_cast<Card>(a), static_cast<Card>(b) };
					}
				}
				return out;
			}();
			return all;
		}

		// how good each pair of cards is on this board, 0 the best and 1 the worst; -1: it can't be held. Cards still to come: the mean over some of the ways they could fall
		void Rate(const Card* a_board, int a_count, Random& a_random, std::array<float, kPairs>& a_out)
		{
			const int                                     ways = a_count >= 5 ? 1 : 8;
			std::array<float, kPairs>                     sum{};
			std::array<int, kPairs>                       seen{};
			std::array<std::pair<std::uint32_t, int>, kPairs> all;
			for (int w = 0; w < ways; ++w) {
				Card          cards[7];
				std::uint64_t used = 0;
				for (int i = 0; i < 5; ++i) {
					Card c = i < a_count ? a_board[i] : kNoCard;
					while (c == kNoCard || (i >= a_count && (used >> c & 1))) {
						c = static_cast<Card>(a_random.Below(kDeck));
						if (std::find(a_board, a_board + a_count, c) != a_board + a_count) {
							c = kNoCard;
						}
					}
					used |= 1ull << c;
					cards[2 + i] = c;
				}
				int n = 0;
				for (int p = 0; p < kPairs; ++p) {
					const auto& h = Pairs()[p];
					if (!((used >> h.one | used >> h.two) & 1)) {
						cards[0] = h.one;
						cards[1] = h.two;
						all[n++] = { Evaluate(cards, 7), p };
					}
				}
				std::sort(all.begin(), all.begin() + n, [](const auto& a, const auto& b) { return a.first > b.first; });
				for (int i = 0; i < n;) {
					int end = i;
					while (end < n && all[end].first == all[i].first) {
						++end;
					}
					for (int k = i; k < end; ++k) {
						sum[all[k].second] += static_cast<float>(i + end) * 0.5f / static_cast<float>(n);
						++seen[all[k].second];
					}
					i = end;
				}
			}
			for (int p = 0; p < kPairs; ++p) {
				a_out[p] = seen[p] ? sum[p] / static_cast<float>(seen[p]) : -1.0f;
			}
		}

		struct Guess  // of how somebody plays; a stranger is taken for an ordinary player at first
		{
			float comes, raises, bets, folds;
		};
		Guess GuessOf(const Habits& a_h)
		{
			const auto g = [](int a_did, int a_could, float a_usual, float a_weight) { return (static_cast<float>(a_did) + a_usual * a_weight) / (static_cast<float>(a_could) + a_weight); };
			return { g(a_h.came, a_h.hands, 0.32f, 8.0f), g(a_h.raised, a_h.hands, 0.16f, 8.0f), g(a_h.bets, a_h.bets + a_h.checks, 0.35f, 8.0f), g(a_h.folds, a_h.faced, 0.45f, 8.0f) };
		}

		struct Other
		{
			int                       seat;
			Guess                     guess;
			std::array<float, kPairs> upTo;   // the weights added up, in the order from the best pair to the worst
			float                     all{ 0.0f };
			std::array<int, kPairs>*  order;

			int Draw(Random& a_random) const
			{
				const float at = a_random.Unit() * all;
				return static_cast<int>(std::min<std::ptrdiff_t>(kPairs - 1, std::upper_bound(upTo.begin(), upTo.end(), at) - upTo.begin()));
			}
			int Share(float a_share) const  // the best that many of what he may hold end at this place in the order
			{
				return static_cast<int>(std::lower_bound(upTo.begin(), upTo.end(), all * std::clamp(a_share, 0.0f, 1.0f)) - upTo.begin());
			}
		};

		// how likely he would have done what he did with these cards; a_rate: how good they are now (before the flop the same as a_first)
		float Weight(const Seat& a_seat, const Guess& a_guess, float a_first, float a_rate, int a_street)
		{
			const auto  within = [](float a_at, float a_width) { return a_at < a_width ? 1.0f : std::exp((a_width - a_at) / (0.22f * a_width + 0.025f)); };
			const float raises = std::clamp(a_guess.raises, 0.04f, 0.6f);
			float       w = 1.0f;
			if (a_seat.raised[0] >= 2) {
				w = within(a_first, std::clamp(raises * 0.35f, 0.025f, 0.15f));
			} else if (a_seat.raised[0] == 1) {
				w = within(a_first, raises);
			} else if (a_seat.called[0]) {
				w = within(a_first, std::clamp(a_guess.comes, 0.08f, 0.9f)) * (a_first < raises * 0.4f ? 0.4f : 1.0f);
			}
			for (int s = 1; s <= a_street; ++s) {
				const bool now = s == a_street;
				if (a_seat.raised[s]) {
					const float a = std::clamp(a_guess.bets, 0.08f, 0.8f) * (a_seat.raised[s] > 1 || a_seat.called[s] ? 0.4f : 1.0f);
					w *= a_rate < a * 0.7f ? 1.0f : a_rate < a * 1.3f ? 0.45f : 0.08f + 0.45f * std::max(0.0f, a - 0.2f);
				} else if (a_seat.called[s]) {
					w *= within(a_rate, 1.05f - a_guess.folds) * (a_rate < 0.05f ? 0.6f : 1.0f);
				} else if (!now || a_seat.acted) {
					w *= a_rate < 0.15f ? 0.55f : 1.0f;
				}
			}
			return w;
		}
	}

	Decision Expert(const Game& a_game, const Manner& a_manner, Random& a_random)
	{
		Decision    d;
		const int   me = a_game.Turn();
		const auto  can = a_game.Choices();
		const auto& s = a_game.At(me);
		const int   street = static_cast<int>(a_game.On()), big = a_game.Now().big;
		const float pot = static_cast<float>(a_game.PotTotal()), bb = static_cast<float>(big);

		std::array<Other, kSeats - 1> others;
		int                           count = 0, behind = 0, raises = 0, callers = 0, raiser = -1;
		for (int i = 1; i < kSeats; ++i) {
			const int   seat = (me + i) % kSeats;
			const auto& o = a_game.At(seat);
			if (!o.dealt) {
				continue;
			}
			raises += o.raised[street];
			callers += !o.folded && o.called[street] > 0;
			if (o.raised[street] && o.bet == a_game.HighestBet()) {
				raiser = seat;
			}
			if (!o.folded) {
				behind += !o.acted && o.chips > 0;
				others[count].seat = seat;
				others[count++].guess = GuessOf(a_game.HabitsOf(seat));
			}
		}
		raises += s.raised[street];

		const float mood = a_random.Between(-0.012f, 0.012f);
		const float first = std::max(0.0f, HandRank(s.hole[0], s.hole[1]) + mood);
		d.think = a_manner.pace * a_random.Between(0.7f, 1.4f);
		const auto pass = [&] { d.move = can.canCheck ? Move::kCheck : Move::kFold; };
		const auto raiseTo = [&](float a_to) {
			if (can.maxTo == 0) {
				d.move = can.canCheck ? Move::kCheck : Move::kCall;
				return;
			}
			d.move = Move::kRaise;
			d.to = std::clamp(static_cast<int>(std::lround(a_to / static_cast<float>(a_game.Step()))) * a_game.Step(), can.minTo, can.maxTo);
			if (d.to - s.bet > s.chips * 3 / 5) {
				d.to = can.maxTo;
			}
		};

		// before the flop, as long as it is cheap: what is known to be sound, wider with fewer still to come and against who raises with anything
		const float cost = static_cast<float>(can.call) / static_cast<float>(std::max(1, s.chips));
		if (street == 0 && cost < 0.22f) {
			d.chance = 1.0f - first;
			const float price = static_cast<float>(can.call) / (pot + static_cast<float>(can.call));
			if (raises == 0) {
				constexpr float wide[]{ 0.15f, 0.42f, 0.40f, 0.27f, 0.21f, 0.17f };
				const float     width = wide[std::min(behind, 5)] * (callers ? 0.75f : 1.0f);
				if (first < width) {
					raiseTo(bb * (2.5f + static_cast<float>(callers) + a_random.Between(0.0f, 0.5f)));
					d.bluff = first > 0.35f;
				} else if (can.canCheck) {
					d.move = Move::kCheck;
				} else if (callers && first < width * 1.7f) {
					d.move = Move::kCall;
				} else {
					pass();
				}
				return d;
			}
			const auto  g = raiser >= 0 ? GuessOf(a_game.HabitsOf(raiser)) : Guess{ 0.32f, 0.16f, 0.35f, 0.45f };
			const float his = std::clamp(g.raises, 0.06f, 0.5f) * (raises > 1 ? 0.4f : 1.0f);
			const bool  late = behind == 0 || (behind <= 2 && callers == 0);
			if (first < his * 0.3f) {
				a_random.Chance(0.88f) ? raiseTo(static_cast<float>(a_game.HighestBet()) * a_random.Between(2.7f, 3.3f) + bb * static_cast<float>(callers)) : static_cast<void>(d.move = Move::kCall);
			} else if (raises == 1 && callers == 0 && late && his > 0.14f && first < 0.38f && a_random.Chance(0.10f)) {
				raiseTo(static_cast<float>(a_game.HighestBet()) * 3.0f);
				d.bluff = true;
			} else if (first < (his * 0.8f + (late ? 0.05f : 0.01f) + (0.33f - price) * 0.45f) * (1.0f - 2.0f * std::max(0.0f, cost - 0.08f))) {
				d.move = Move::kCall;
			} else {
				pass();
			}
			d.think *= 1.3f;
			return d;
		}

		// what everybody may hold, and how good it is on this board
		static thread_local std::array<float, kPairs> rate;
		static thread_local std::array<int, kPairs>   order;
		std::array<float, kPairs>                     start;
		for (int p = 0; p < kPairs; ++p) {
			start[p] = HandRank(Pairs()[p].one, Pairs()[p].two);
		}
		if (street == 0) {
			rate = start;
		} else {
			Rate(a_game.Board(), a_game.BoardCount(), a_random, rate);
		}
		std::iota(order.begin(), order.end(), 0);
		std::sort(order.begin(), order.end(), [](int a, int b) { return rate[a] < rate[b]; });
		std::uint64_t known = 1ull << s.hole[0] | 1ull << s.hole[1];
		for (int i = 0; i < a_game.BoardCount(); ++i) {
			known |= 1ull << a_game.Board()[i];
		}
		for (int i = 0; i < count; ++i) {
			auto&       o = others[i];
			const auto& seat = a_game.At(o.seat);
			o.order = &order;
			for (int k = 0; k < kPairs; ++k) {
				const auto& h = Pairs()[order[k]];
				if (!((known >> h.one | known >> h.two) & 1) && rate[order[k]] >= 0.0f) {
					o.all += Weight(seat, o.guess, start[order[k]], rate[order[k]], street);
				}
				o.upTo[k] = o.all;
			}
		}

		// some hundred ways it could be: who holds what, and who wins with the cards still to come
		struct Trial
		{
			std::array<short, kSeats - 1> at;    // the place in the order of what each one holds
			std::array<std::int8_t, kSeats - 1> beats;  // 2: I beat him, 1: the same, 0: he beats me
		};
		static thread_local std::array<Trial, kTrials> trials;
		int                                            done = 0;
		double                                         equity = 0.0;
		for (int t = 0; t < kTrials; ++t) {
			auto          used = known;
			Card          theirs[kSeats - 1][7], mine[7]{ s.hole[0], s.hole[1] };
			bool          ok = true;
			for (int i = 0; i < count && ok; ++i) {
				for (int tries = 0;; ++tries) {
					const int   at = others[i].Draw(a_random);
					const auto& h = Pairs()[order[at]];
					if (!((used >> h.one | used >> h.two) & 1)) {
						used |= 1ull << h.one | 1ull << h.two;
						theirs[i][0] = h.one;
						theirs[i][1] = h.two;
						trials[done].at[i] = static_cast<short>(at);
						break;
					}
					if (tries > 20) {
						ok = false;
						break;
					}
				}
			}
			if (!ok) {
				continue;
			}
			for (int i = 0; i < 5; ++i) {
				Card c = i < a_game.BoardCount() ? a_game.Board()[i] : static_cast<Card>(a_random.Below(kDeck));
				while (i >= a_game.BoardCount() && (used >> c & 1)) {
					c = static_cast<Card>(a_random.Below(kDeck));
				}
				used |= 1ull << c;
				mine[2 + i] = c;
			}
			const auto v = Evaluate(mine, 7);
			int        same = 1;
			bool       lost = false;
			for (int i = 0; i < count; ++i) {
				std::copy_n(mine + 2, 5, theirs[i] + 2);
				const auto his = Evaluate(theirs[i], 7);
				trials[done].beats[i] = v > his ? 2 : v == his ? 1 : 0;
				same += v == his;
				lost |= his > v;
			}
			equity += lost ? 0.0 : 1.0 / same;
			++done;
		}
		if (!done) {
			pass();
			return d;
		}
		const float chance = static_cast<float>(equity / done);
		d.chance = chance;

		// what each move is worth, against giving up now
		const int  left = 3 - street;  // streets still to come
		const auto winnable = [&](int a_total) {  // from everybody no more than he puts in himself
			int sum = 0;
			for (int i = 0; i < kSeats; ++i) {
				sum += std::min(a_game.At(i).total, a_total);
			}
			return static_cast<float>(sum);
		};
		const float keeps = 1.0f - 0.035f * static_cast<float>(left) - (behind ? 0.02f : 0.0f);  // not every chance is played to its end
		float       best = 0.0f;
		d.move = Move::kFold;
		if (can.canCheck) {
			best = chance * keeps * pot;
			d.move = Move::kCheck;
		} else {
			const float worth = chance * keeps * (winnable(s.total + can.call) + static_cast<float>(can.call)) - static_cast<float>(can.call);
			if (worth > 0.0f) {
				best = worth;
				d.move = Move::kCall;
			}
		}
		if (can.maxTo > 0 && raises < 4) {
			const float after = pot + static_cast<float>(can.call);
			const float sizes[]{ 0.35f, 0.6f, 0.9f, 9.0f };
			for (const float size : sizes) {
				if (size > 2.0f && static_cast<float>(s.chips) > after * 1.6f) {
					continue;  // no throwing in ten times the pot
				}
				int to = size > 2.0f ? can.maxTo : std::clamp(static_cast<int>(std::lround((static_cast<float>(a_game.HighestBet()) + size * a_random.Between(0.9f, 1.1f) * after) / static_cast<float>(a_game.Step()))) * a_game.Step(), can.minTo, can.maxTo);
				if (to - s.bet > s.chips * 3 / 5) {
					to = can.maxTo;
				}
				std::array<int, kSeats - 1>   stays{}, strong{};
				std::array<float, kSeats - 1> pays{};
				int                           most = 0;
				for (int i = 0; i < count; ++i) {
					const auto& o = a_game.At(others[i].seat);
					const int   needs = std::min(to, o.bet + o.chips) - o.bet;
					pays[i] = static_cast<float>(needs);
					if (o.chips == 0 || needs <= 0) {
						stays[i] = kPairs;
						continue;
					}
					const float asks = pays[i] / (pot + static_cast<float>(to - s.bet) + pays[i]);
					const float share = std::clamp((1.0f - others[i].guess.folds) * (1.0f - 2.0f * (asks - 0.27f)) + (o.raised[street] ? 0.12f : 0.0f), 0.05f, 0.97f);
					stays[i] = others[i].Share(share);
					strong[i] = others[i].Share(share * 0.16f);
					most = std::max(most, o.bet + o.chips);
				}
				const float mine = static_cast<float>(std::min(to, most) - s.bet);
				double      sum = 0.0;
				int         alone = 0;
				for (int t = 0; t < done; ++t) {
					float gets = pot;
					int   same = 1, stay = 0;
					bool  lost = false, back = false;
					for (int i = 0; i < count; ++i) {
						if (trials[t].at[i] <= stays[i]) {
							++stay;
							gets += pays[i];
							lost |= trials[t].beats[i] == 0;
							same += trials[t].beats[i] == 1;
							back |= trials[t].at[i] < strong[i] && to < can.maxTo;
						}
					}
					alone += !stay;
					if (!stay) {
						sum += pot;
					} else if (back && chance < 0.6f) {
						sum -= mine;  // he comes over the top, and it is given up
					} else {
						sum += lost ? -mine : (gets + mine) / static_cast<float>(same) - mine;
					}
				}
				const float worth = static_cast<float>(sum / done) * (left ? 0.98f : 1.0f);
				if (worth > best + 0.02f * pot + 0.02f * mine) {
					best = worth;
					d.move = Move::kRaise;
					d.to = to;
					d.bluff = chance < 1.0f / static_cast<float>(count + 1) * 0.8f;
				}
			}
			if (d.move == Move::kRaise && can.canCheck && left && chance > 0.85f && a_random.Chance(0.15f)) {
				d.move = Move::kCheck;  // now and then the best cards keep quiet
			}
		}
		const bool hard = d.move != Move::kCheck && (cost > 0.2f || d.bluff);
		d.think = d.think * (hard ? 1.9f : d.move == Move::kCheck ? 0.7f : 1.2f);
		return d;
	}
}
