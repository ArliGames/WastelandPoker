#include "Game.h"

#include <algorithm>
#include <ranges>

namespace Poker
{
	namespace
	{
		constexpr Blinds kLevels[]{ { 10, 20 }, { 15, 30 }, { 25, 50 }, { 50, 100 }, { 75, 150 }, { 100, 200 }, { 150, 300 }, { 200, 400 }, { 300, 600 }, { 400, 800 }, { 500, 1000 }, { 750, 1500 },
			{ 1000, 2000 }, { 1500, 3000 }, { 2000, 4000 }, { 3000, 6000 } };

		constexpr std::int8_t S8(int a_value) { return static_cast<std::int8_t>(a_value); }
	}

	Blinds BlindsAt(int a_level)
	{
		return kLevels[std::clamp(a_level, 0, static_cast<int>(std::size(kLevels)) - 1)];
	}

	Rules CashRules(int a_buyIn)
	{
		Rules r{ .startChips = a_buyIn, .handsPerLevel = 0, .backAtOnce = true, .cash = true };
		r.blinds = a_buyIn >= 1000 ? Blinds{ 10, 20 } : a_buyIn >= 500 ? Blinds{ 5, 10 } : a_buyIn >= 250 ? Blinds{ 2, 5 } : Blinds{ 1, 2 };
		r.step = r.blinds.small % kSmallestChip == 0 ? kSmallestChip : 1;
		return r;
	}

	const char* EventName(Event::Type a_type)
	{
		constexpr const char* names[]{ "hand starts", "blinds up", "small blind", "big blind", "hole card", "turn", "folds", "checks", "calls", "bets", "raises", "gets back", "pot", "board", "shows", "mucks",
			"wins", "out", "buys back in", "hand ends", "game over", "sits down", "too few", "adds" };
		return names[a_type];
	}

	int Game::Worth(int a_chips, int a_startChips, int a_buyIn)
	{
		return a_chips > 0 && a_startChips > 0 ? static_cast<int>(static_cast<std::int64_t>(a_chips) * a_buyIn / a_startChips) : 0;
	}

	void Game::Start(const std::array<bool, kSeats>& a_who, const Rules& a_rules, std::uint64_t a_seed, const Backs& a_backs)
	{
		Snapshot s;
		s.random = a_seed;
		s.startChips = a_rules.startChips;
		s.handsPerLevel = std::max(0, a_rules.handsPerLevel);
		s.in = a_who;
		std::vector<int> in;
		for (int i = 0; i < kSeats; ++i) {
			s.chips[i] = a_who[i] ? a_rules.startChips : 0;
			if (a_who[i]) {
				in.push_back(i);
			}
		}
		Random pick{ a_seed ^ 0xB0770Full };  // the first button by lot
		s.button = in.empty() ? -1 : in[pick.Below(static_cast<int>(in.size()))];
		_habits = {};  // other people may sit there now
		_rules.backAtOnce = a_rules.backAtOnce;
		_rules.cash = a_rules.cash;
		Restore(s, a_backs);
	}

	void Game::Restore(const Snapshot& a_from, const Backs& a_backs)
	{
		_saved = a_from;
		_backs = _savedBacks = a_backs;
		_queue.clear();
		_seats = {};
		_leaving = {};
		const bool atOnce = _rules.backAtOnce, cash = _rules.cash;  // as the game was begun: the saves don't have it
		_rules = cash ? CashRules(a_from.startChips) : Rules{ .startChips = a_from.startChips, .handsPerLevel = std::max(0, a_from.handsPerLevel) };
		_rules.backAtOnce = atOnce;
		_random.state = a_from.random;
		_hand = a_from.hand;
		_button = a_from.button;
		_turn = -1;
		_boardCount = 0;
		_board.fill(kNoCard);
		_street = Street::kPreflop;
		_highest = 0;
		_winner = -1;
		_entrants = 0;
		for (int i = 0; i < kSeats; ++i) {
			_seats[i].in = a_from.in[i];
			_seats[i].chips = a_from.chips[i];
			_seats[i].place = a_from.place[i];
			_entrants += a_from.in[i] || a_from.place[i] > 0 || SitsOut(i);
			if (a_from.place[i] == 1) {
				_winner = i;
			}
		}
		_over = Playing() + Waiting() < 2 && !_rules.cash;  // a cash game waits for somebody to sit down
		_phase = _over ? Phase::kDone : Phase::kBetweenHands;
	}

	void Game::Remember()
	{
		_savedBacks = _backs;
		_saved.random = _random.state;
		_saved.hand = _hand;
		_saved.button = _button;
		_saved.startChips = _rules.startChips;
		_saved.handsPerLevel = _rules.handsPerLevel;
		for (int i = 0; i < kSeats; ++i) {
			_saved.chips[i] = _seats[i].chips;
			_saved.in[i] = _seats[i].in;
			_saved.place[i] = S8(_seats[i].place);
		}
	}

	int Game::PotTotal() const
	{
		int sum = 0;
		for (const auto& s : _seats) {
			sum += s.total;
		}
		return sum;
	}

	int Game::Playing() const
	{
		return static_cast<int>(std::ranges::count_if(_seats, [](const Seat& s) { return s.in; }));
	}

	int Game::Waiting() const
	{
		return static_cast<int>(std::ranges::count_if(_backs.hand, [](int a_hand) { return a_hand > 0; }));
	}

	int Game::InHand() const
	{
		return static_cast<int>(std::ranges::count_if(_seats, [](const Seat& s) { return s.dealt && !s.folded; }));
	}

	int Game::CountCanAct() const
	{
		int n = 0;
		for (int i = 0; i < kSeats; ++i) {
			n += CanAct(i);
		}
		return n;
	}

	// what a seat still has to put in to stay in the hand. Against players who are all in only what they really put in counts (a blind somebody couldn't pay in full)
	int Game::Owed(int a_seat) const
	{
		int  most = 0;
		bool others = false;
		for (int i = 0; i < kSeats; ++i) {
			if (i != a_seat) {
				most = std::max(most, _seats[i].bet);
				others |= CanAct(i);
			}
		}
		return std::max(0, (others ? _highest : std::min(_highest, most)) - _seats[a_seat].bet);
	}

	// the next one round the table after a_from: who is in the tournament, or (a_canAct) who still holds cards and has chips
	int Game::NextSeat(int a_from, bool a_canAct) const
	{
		for (int i = 1; i <= kSeats; ++i) {
			const int s = (a_from + i + kSeats) % kSeats;
			if (a_canAct ? CanAct(s) : _seats[s].in) {
				return s;
			}
		}
		return -1;
	}

	Event Game::Next()
	{
		while (_queue.empty()) {
			if (_phase == Phase::kBetweenHands) {
				if (std::ranges::any_of(_leaving, [](bool l) { return l; })) {
					EndHand();  // somebody left between two hands: he is out right away
				} else if (Short()) {
					return Event{ .type = Event::kShort };  // stays until somebody sits down, or the end
				} else {
					BeginHand();
				}
			} else if (_phase == Phase::kBetting) {
				if (_leaving[_turn]) {
					Act(Choices().canCheck ? Move::kCheck : Move::kFold);
					continue;
				}
				return Event{ .type = Event::kTurn, .seat = S8(_turn), .amount = Choices().call };  // stays until Act()
			} else {
				return Event{ .type = Event::kGameOver, .seat = S8(_winner) };
			}
		}
		const Event e = _queue.front();
		_queue.pop_front();
		return e;
	}

	void Game::Put(int a_seat, int a_amount)
	{
		auto& s = _seats[a_seat];
		s.chips -= a_amount;
		s.bet += a_amount;
		s.total += a_amount;
	}

	int Game::NextBack() const
	{
		int next = -1;
		for (int i = 0; i < kSeats; ++i) {
			if (SitsOut(i) && !_leaving[i] && (next < 0 || _backs.hand[i] < _backs.hand[next])) {
				next = i;
			}
		}
		return next;
	}

	void Game::ComeBack(int a_seat)
	{
		_backs.hand[a_seat] = 0;
		--_backs.left[a_seat];
		_seats[a_seat].in = true;
		_seats[a_seat].chips = _seats[a_seat].atStart = _rules.startChips;
		Push({ .type = Event::kBack, .seat = S8(a_seat), .amount = _rules.startChips });
	}

	void Game::BeginHand()
	{
		for (int next = NextBack(); next >= 0 && (_backs.hand[next] <= _hand + 1 || Playing() < 2); next = NextBack()) {  // who sat out long enough buys back in; at once when nobody else is left to play against
			ComeBack(next);
		}
		Remember();  // a save made from now on deals this hand again
		const int before = Level();
		++_hand;
		if (_hand > 1 && Level() != before) {
			Push({ .type = Event::kBlindsUp, .amount = Now().big });
		}
		for (auto& s : _seats) {
			s.bet = s.total = 0;
			s.atStart = s.chips;
			s.hole[0] = s.hole[1] = kNoCard;
			s.dealt = s.in;
			s.folded = s.shown = s.acted = false;
			s.last = Move::kCheck;
			s.raised = s.called = {};
			_habits[static_cast<std::size_t>(&s - _seats.data())].hands += s.in;
		}
		_board.fill(kNoCard);
		_boardCount = 0;
		_street = Street::kPreflop;
		_aggressor = -1;
		for (int i = 0; i < kDeck; ++i) {
			_deck[i] = static_cast<Card>(i);
		}
		for (int i = kDeck - 1; i > 0; --i) {
			std::swap(_deck[i], _deck[_random.Below(i + 1)]);
		}
		_at = 0;
		if (_hand > 1) {
			_button = NextSeat(_button, false);
		}
		Push({ .type = Event::kHandStart, .seat = S8(_button), .amount = _hand });

		const bool two = Playing() == 2;  // with two left the button pays the small blind
		const int  small = two ? _button : NextSeat(_button, false);
		const int  big = NextSeat(small, false);
		const auto blinds = Now();
		for (const int seat : { small, big }) {
			const int due = std::min(seat == small ? blinds.small : blinds.big, _seats[seat].chips);
			Put(seat, due);
			Push({ .type = seat == small ? Event::kPostSmall : Event::kPostBig, .seat = S8(seat), .allIn = _seats[seat].chips == 0, .amount = due, .to = due });
		}
		for (int c = 0; c < 2; ++c) {
			int s = _button;
			for (int i = 0; i < Playing(); ++i) {
				s = NextSeat(s, false);
				_seats[s].hole[c] = Draw();
				static_assert(2 * kSeats + 3 + 5 <= kDeck - 2 * kSeats, "the decoys are never drawn");  // hole cards, burnt ones and the board come from the front
				Push({ .type = Event::kHoleCard, .seat = S8(s), .index = S8(c), .card = _seats[s].hole[c], .decoy = _deck[kDeck - 1 - (2 * s + c)] });
			}
		}
		_highest = blinds.big;  // also when the big blind couldn't pay all of it
		_raiseBy = blinds.big;
		_phase = Phase::kBetting;
		_turn = big;  // AfterAction goes on from him
		AfterAction();
	}

	Options Game::Choices() const
	{
		Options o;
		if (_phase != Phase::kBetting || _turn < 0 || !_queue.empty()) {
			return o;
		}
		const auto& s = _seats[_turn];
		const int   owed = Owed(_turn);
		o.canCheck = owed == 0;
		o.call = std::min(owed, s.chips);
		// a raise needs chips beyond the call, somebody left who could answer it, and the right to raise (an all-in smaller than a full raise doesn't give it back)
		if (s.chips > owed && CountCanAct() > 1 && !s.acted) {
			o.maxTo = s.bet + s.chips;
			o.minTo = std::min(_highest + _raiseBy, o.maxTo);
		}
		return o;
	}

	bool Game::Act(Move a_move, int a_to)
	{
		if (_phase != Phase::kBetting || _turn < 0 || !_queue.empty()) {
			return false;
		}
		const auto can = Choices();
		auto&      s = _seats[_turn];
		Event      e{ .seat = S8(_turn) };
		switch (a_move) {
		case Move::kFold:
			s.folded = true;
			e.type = Event::kFold;
			break;
		case Move::kCheck:
			if (!can.canCheck) {
				return false;
			}
			e.type = Event::kCheck;
			break;
		case Move::kCall:
			if (can.canCheck) {
				return false;
			}
			Put(_turn, can.call);
			e.type = Event::kCall;
			e.amount = can.call;
			e.to = s.bet;
			e.allIn = s.chips == 0;
			break;
		case Move::kRaise:
			{
				if (can.maxTo == 0) {
					return false;
				}
				// whole chips, not less than the smallest raise; all in is always allowed
				int to = std::clamp(a_to, can.minTo, can.maxTo);
				if (to != can.maxTo) {
					to = std::clamp((to + _rules.step - 1) / _rules.step * _rules.step, can.minTo, can.maxTo);
				}
				const bool opens = _highest == 0;
				const int  by = to - _highest;
				e.amount = to - s.bet;
				Put(_turn, e.amount);
				e.type = opens ? Event::kBet : Event::kRaise;
				e.to = to;
				e.allIn = s.chips == 0;
				if (by >= _raiseBy) {  // a full raise: everybody may raise again
					_raiseBy = by;
					for (auto& other : _seats) {
						other.acted = false;
					}
				}
				_highest = std::max(_highest, to);
				_aggressor = _turn;
				break;
			}
		}
		auto&      h = _habits[_turn];
		const auto street = static_cast<std::size_t>(_street);
		h.shoves += a_move == Move::kRaise && s.chips == 0;
		if (street == 0) {
			const bool before = s.raised[0] + s.called[0] > 0;
			h.came += !before && (a_move == Move::kCall || a_move == Move::kRaise);
			h.raised += s.raised[0] == 0 && a_move == Move::kRaise;
		} else if (can.canCheck) {
			++(a_move == Move::kRaise ? h.bets : h.checks);
		} else {
			++h.faced;
			h.folds += a_move == Move::kFold;
		}
		s.raised[street] += a_move == Move::kRaise;
		s.called[street] += a_move == Move::kCall;
		s.acted = true;
		s.last = a_move;
		Push(e);
		AfterAction();
		return true;
	}

	// who is next, or the end of the street or of the hand
	void Game::AfterAction()
	{
		if (InHand() == 1) {
			LastOneLeft();
			return;
		}
		const int canAct = CountCanAct();
		for (int i = 1; i <= kSeats; ++i) {
			const int s = (_turn + i) % kSeats;
			// with nobody else left who could bet, only an open bet still has to be answered
			if (CanAct(s) && (Owed(s) > 0 || (!_seats[s].acted && canAct > 1))) {
				_turn = s;
				return;
			}
		}
		EndStreet();
	}

	std::vector<Pot> Game::Pots() const
	{
		std::vector<int> steps;  // the different amounts put in by those still in the hand
		for (const auto& s : _seats) {
			if (s.dealt && !s.folded && s.total > 0) {
				steps.push_back(s.total);
			}
		}
		std::ranges::sort(steps);
		steps.erase(std::ranges::unique(steps).begin(), steps.end());
		std::vector<Pot> pots;
		int              below = 0;
		for (const int step : steps) {
			Pot p;
			for (int i = 0; i < kSeats; ++i) {
				const auto& s = _seats[i];
				p.amount += std::clamp(s.total, below, step) - below;
				p.may[i] = s.dealt && !s.folded && s.total >= step;
			}
			pots.push_back(p);
			below = step;
		}
		// what somebody put in above all who are left and then folded goes to the last pot
		for (const auto& s : _seats) {
			if (s.total > below && !pots.empty()) {
				pots.back().amount += s.total - below;
			}
		}
		return pots;
	}

	void Game::EndStreet()
	{
		// the part of the highest bet that nobody called goes back
		int top = 0, second = 0;
		for (int i = 1; i < kSeats; ++i) {
			if (_seats[i].bet > _seats[top].bet) {
				top = i;
			}
		}
		for (int i = 0; i < kSeats; ++i) {
			if (i != top) {
				second = std::max(second, _seats[i].bet);
			}
		}
		if (const int back = _seats[top].bet - second; back > 0 && !_seats[top].folded) {
			Put(top, -back);
			Push({ .type = Event::kGiveBack, .seat = S8(top), .amount = back });
		}
		bool bets = false;
		for (auto& s : _seats) {
			bets |= s.bet > 0;
			s.bet = 0;
			s.acted = false;
			s.last = Move::kCheck;
		}
		if (bets) {
			Push({ .type = Event::kCollect, .amount = PotTotal() });
		}
		_highest = 0;
		_raiseBy = Now().big;

		if (_street == Street::kRiver) {
			Showdown();
			return;
		}
		if (CountCanAct() < 2) {  // nobody can bet any more: cards up, then the rest of the board
			for (int i = 1; i <= kSeats; ++i) {
				const int s = (_button + i) % kSeats;
				if (_seats[s].dealt && !_seats[s].folded) {
					_seats[s].shown = true;
					Push({ .type = Event::kShow, .seat = S8(s) });
				}
			}
			DealBoard(5 - _boardCount);
			_street = Street::kRiver;
			Showdown();
			return;
		}
		DealBoard(_street == Street::kPreflop ? 3 : 1);
		_street = static_cast<Street>(static_cast<int>(_street) + 1);
		_aggressor = -1;
		_turn = NextSeat(_button, true);
	}

	void Game::DealBoard(int a_count)
	{
		for (int i = 0; i < a_count; ++i) {
			if (_boardCount == 0 || _boardCount >= 3) {
				Draw();  // the burnt card
			}
			_board[_boardCount] = Draw();
			Push({ .type = Event::kBoard, .index = S8(_boardCount), .card = _board[_boardCount] });
			++_boardCount;
		}
	}

	void Game::LastOneLeft()
	{
		_turn = -1;
		int winner = -1, others = 0;
		for (int i = 0; i < kSeats; ++i) {
			if (_seats[i].dealt && !_seats[i].folded) {
				winner = i;
			}
		}
		for (int i = 0; i < kSeats; ++i) {
			if (i != winner) {
				others = std::max(others, _seats[i].total);
			}
		}
		if (const int back = _seats[winner].total - others; back > 0) {  // what he bet above the others was never called
			Put(winner, -back);
			Push({ .type = Event::kGiveBack, .seat = S8(winner), .amount = back });
		}
		const int all = PotTotal();
		Push({ .type = Event::kCollect, .amount = all });
		_seats[winner].chips += all;
		Push({ .type = Event::kWin, .seat = S8(winner), .amount = all });
		EndHand();
	}

	void Game::Showdown()
	{
		_turn = -1;
		std::array<std::uint32_t, kSeats> value{};
		for (int i = 0; i < kSeats; ++i) {
			if (_seats[i].dealt && !_seats[i].folded) {
				const Card all[7]{ _seats[i].hole[0], _seats[i].hole[1], _board[0], _board[1], _board[2], _board[3], _board[4] };
				value[i] = Evaluate(all, 7);
			}
		}
		const auto pots = Pots();
		// whoever bet last shows first, otherwise the first after the button; then round the table. A hand that can't win any of the pots any more isn't shown
		const int                  first = _aggressor >= 0 && !_seats[_aggressor].folded ? _aggressor : _button + 1;
		std::vector<std::uint32_t> best(pots.size(), 0);
		for (int i = 0; i < kSeats; ++i) {
			const int s = (first + i) % kSeats;
			auto&     seat = _seats[s];
			if (!seat.dealt || seat.folded) {
				continue;
			}
			bool live = false;
			for (std::size_t p = 0; p < pots.size(); ++p) {
				if (pots[p].may[s] && value[s] >= best[p]) {
					live = true;
					best[p] = value[s];
				}
			}
			if (live || seat.shown) {
				seat.shown = true;
				Push({ .type = Event::kShow, .seat = S8(s), .value = value[s] });
			} else {
				Push({ .type = Event::kMuck, .seat = S8(s) });
			}
		}
		for (int p = static_cast<int>(pots.size()) - 1; p >= 0; --p) {  // the last side pot first, as at a real table
			std::uint32_t    top = 0;
			std::vector<int> winners;
			for (int i = 1; i <= kSeats; ++i) {  // from the button on: the odd chip goes to the first of them
				const int s = (_button + i) % kSeats;
				if (!pots[p].may[s]) {
					continue;
				}
				if (value[s] > top) {
					top = value[s];
					winners.clear();
				}
				if (value[s] == top) {
					winners.push_back(s);
				}
			}
			const int count = static_cast<int>(winners.size());
			const int share = pots[p].amount / count / _rules.step * _rules.step;
			int       rest = pots[p].amount - share * count;
			int       whose = 0;
			for (const int s : winners) {
				whose |= count > 1 ? 1 << s : 0;
			}
			for (const int s : winners) {
				const int extra = std::min(rest, _rules.step);
				rest -= extra;
				_seats[s].chips += share + extra;
				Push({ .type = Event::kWin, .seat = S8(s), .index = S8(p), .amount = share + extra, .to = whose, .value = top });
				whose = whose ? -1 : 0;
			}
		}
		EndHand();
	}

	void Game::EndHand()
	{
		_turn = -1;
		for (auto& s : _seats) {
			s.bet = s.total = 0;
		}
		ShareOutLeavers();
		// who has nothing left is out; of several in one hand, the one who began it with more is placed higher
		std::vector<int> out;
		for (int i = 0; i < kSeats; ++i) {
			if (_seats[i].in && _seats[i].chips <= 0) {
				if (_backs.left[i] > 0) {  // looks on for 3 to 6 hands, or buys back in before the next
					_seats[i].in = false;
					_backs.hand[i] = _rules.backAtOnce ? _hand + 1 : _hand + 4 + _random.Below(4);
					Push({ .type = Event::kOut, .seat = S8(i), .amount = 0 });
				} else {
					out.push_back(i);
				}
			}
		}
		std::ranges::stable_sort(out, [&](int a, int b) { return _seats[a].atStart < _seats[b].atStart; });
		for (const int s : out) {
			_seats[s].place = std::max(2, Playing() + Waiting());  // who can still come back is in the game. At least second: at a cash game one who leaves alone takes his chips home and is out
			_seats[s].in = false;
			Push({ .type = Event::kOut, .seat = S8(s), .amount = _seats[s].place });
		}
		Push({ .type = Event::kHandEnd });
		_phase = Phase::kBetweenHands;
		if (Playing() + Waiting() <= 1 && !_rules.cash) {
			_over = true;
			_phase = Phase::kDone;
			_winner = NextSeat(0, false);
			if (_winner >= 0) {
				_seats[_winner].place = 1;
			}
		}
		Remember();
	}

	bool Game::Short() const
	{
		return _rules.cash && BetweenHands() && _queue.empty() && std::ranges::none_of(_leaving, [](bool l) { return l; }) && Playing() + Waiting() < 2;
	}

	bool Game::Join(int a_seat, int a_backs, bool a_stranger)
	{
		if (!_rules.cash || !BetweenHands() || a_seat < 0 || a_seat >= kSeats || _seats[a_seat].in || SitsOut(a_seat) || _leaving[a_seat]) {
			return false;
		}
		auto& s = _seats[a_seat];
		s = {};
		s.in = true;
		s.chips = s.atStart = _rules.startChips;
		if (a_stranger) {
			_habits[a_seat] = {};
		}
		_backs.left[a_seat] = S8(std::max(0, a_backs));
		_backs.hand[a_seat] = 0;
		++_entrants;
		Push({ .type = Event::kJoin, .seat = S8(a_seat), .amount = _rules.startChips });
		Remember();  // a save from now on has him at the table
		return true;
	}

	int Game::Room(int a_seat) const
	{
		if (!_rules.cash || a_seat < 0 || a_seat >= kSeats || !_seats[a_seat].in || _leaving[a_seat]) {
			return 0;
		}
		return std::max(0, _rules.startChips - _seats[a_seat].chips) / _rules.step * _rules.step;
	}

	bool Game::Add(int a_seat, int a_amount)
	{
		if (!BetweenHands() || a_amount <= 0 || a_amount > Room(a_seat) || a_amount % _rules.step) {
			return false;
		}
		auto& s = _seats[a_seat];
		s.chips += a_amount;
		s.atStart = s.chips;
		Push({ .type = Event::kAdd, .seat = S8(a_seat), .amount = a_amount, .to = s.chips });
		Remember();  // a save from now on has them on the table
		return true;
	}

	bool Game::End()
	{
		if (!Short()) {
			return false;
		}
		_over = true;
		_phase = Phase::kDone;
		_winner = NextSeat(0, false);
		if (_winner >= 0) {
			_seats[_winner].place = 1;
		}
		Remember();
		return true;
	}

	void Game::Leave(int a_seat)
	{
		if (a_seat >= 0 && a_seat < kSeats && (_seats[a_seat].in || SitsOut(a_seat)) && !_over) {
			_leaving[a_seat] = true;  // Next() and EndHand() see to it
		}
	}

	// shares out the chips of those who have left; they count as out
	void Game::ShareOutLeavers()
	{
		const auto stays = [&](int i) { return _seats[i].in && !_leaving[i] && _seats[i].chips > 0; };
		if (std::ranges::any_of(_leaving, [](bool l) { return l; }) && std::ranges::none_of(std::views::iota(0, kSeats), stays) && NextBack() >= 0) {
			ComeBack(NextBack());  // somebody has to be there who can win the leavers' chips
		}
		for (int i = 0; i < kSeats; ++i) {
			if (!_leaving[i]) {
				continue;
			}
			_leaving[i] = false;
			auto&            s = _seats[i];
			_backs.left[i] = 0;
			if (SitsOut(i)) {
				s.place = Playing() + Waiting();
				_backs.hand[i] = 0;
				Push({ .type = Event::kOut, .seat = S8(i), .amount = s.place });
				continue;
			}
			std::vector<int> others;
			for (int k = 1; k < kSeats; ++k) {
				const int o = (i + k) % kSeats;
				if (stays(o)) {
					others.push_back(o);
				}
			}
			if (others.empty() && _rules.cash && s.in && s.chips > 0) {
				s.atStart = 0;  // nobody is left to win them: at a cash game he takes them home
				s.chips = 0;
			}
			if (!s.in || s.chips <= 0 || others.empty()) {
				continue;
			}
			const int count = static_cast<int>(others.size());
			const int share = s.chips / count / _rules.step * _rules.step;
			int       rest = s.chips - share * count;
			for (const int o : others) {
				const int extra = std::min(rest, _rules.step);
				rest -= extra;
				_seats[o].chips += share + extra;
			}
			s.atStart = 0;  // placed behind anybody who lost his chips in this hand
			s.chips = 0;
		}
	}
}
