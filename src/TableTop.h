#pragma once

#include "poker/Cards.h"

#include <algorithm>
#include <array>
#include <optional>

// What lies on the table: cards, caps or chips, deck and dealer button. They are pieces of the table's own model (tools\nif\make_table.py has the same names and sizes); this only
// moves, turns and hides them. Nothing here knows the rules.
class TableTop
{
public:
	enum class Pile
	{
		kBank,  // what a player has before him
		kBet,   // what he has bet on this street
		kPot
	};

	// a cash game with real caps at so high a buy-in (0: chips that stand for caps), in such steps: one cap lies there for each cap. Before Take
	void Real(int a_buyIn, int a_step) { _buyIn = a_buyIn; _step = a_step; }
	bool Take(RE::TESObjectREFR* a_table);  // finds the pieces in the table's 3D; false if it has none (not loaded, or another model). Needed again when the 3D is a new one
	bool Has(RE::TESObjectREFR* a_table) const;
	void Drop();  // lets go of them

	void FacePlace(int a_place) { _front = a_place; }  // the board is laid out to be read from here

	void Clear();     // an empty table with the deck on it
	void AtRest();    // how the model comes: the deck, the button and a few chips
	void Button(int a_place, bool a_at_once = false);
	void Deal(int a_place, int a_index, Poker::Card a_card, float a_delay = 0.0f, Poker::Card a_decoy = Poker::kNoCard);  // face down, from the deck; with a decoy that card lies there until they are shown
	void Board(int a_index, Poker::Card a_card, float a_delay = 0.0f);              // face up
	void Show(int a_place, float a_delay = 0.0f);                                                         // his two cards are turned over
	void Fold(int a_place, float a_delay = 0.0f);                                                         // they go to the pile of thrown away cards
	void Gather();                                                                  // every card goes back to the deck
	bool  Lies(int a_place) const { return _hole[a_place][0] >= 0 && _hole[a_place][1] >= 0 && !_up[a_place] && _pieces[_hole[a_place][0]].length <= 0.0f && _pieces[_hole[a_place][1]].length <= 0.0f; }  // his two cards, face down
	float Peeked(int a_place) const { return _peek[a_place]; }
	void  HeldAt(float a_ahead) { _heldAt = a_ahead; }                              // her own lifted cards: so far ahead of where a body right on its place would hold them
	float HeldAt() const { return _heldAt; }
	void Peek(int a_place, float a_amount);                                         // 0 flat, 1 lifted at the near edge

	void LightBoard(float a_amount);                                                // the cards in the middle do
	void Light(int a_place, float a_amount);                                        // his two cards give a light of their own, 0 none (experiment)

	void Chips(Pile a_pile, int a_place, int a_amount);                           // how much lies there, at once
	void Bet(int a_place, int a_bankAfter, int a_betAfter, bool a_byHand = false);  // from his chips to his bet. By hand: the amounts count at once, what lies there waits for Pushes()
	void Pushes(int a_place, float a_takes);                                      // his hand sets out now; how long the whole movement is (from a hand at the chin it is a longer way)
	bool WaitsForHand(int a_place) const { return _push[a_place].on && !_push[a_place].begun; }
	bool Pushing(int a_place) const { return _push[a_place].on; }
	std::optional<RE::NiPoint3> Pushed(int a_place, int& a_size) const;           // for the tests: where what is being pushed lies now, in the table's own space; its size
	void Collect(const std::array<int, 6>& a_bets, int a_potAfter);               // all bets to the middle
	void Win(int a_place, int a_potAfter, int a_bankAfter, int a_amount);         // from the middle to him
	void BuysIn(int a_place, int a_amount, float a_in);                           // he puts so many before him, under his hand, in so many seconds
	int  Amount(Pile a_pile, int a_place) const;

	void Update(float a_seconds);  // the movements
	bool Moving() const;

	enum class What { kCaps, kCard, kShuffle, kTap };  // kCard: one card tossed on the table; kShuffle: all of them go back to the deck
	struct Landing  // caps and cards on their way: when and where they will lie (Landed); and a finger that taps for a check
	{
		float        in;
		Pile         pile;
		int          place, amount;
		RE::NiPoint3 at;
		What         what{ What::kCaps };
	};
	void Taps(int a_place, bool a_robot);  // twice, when the hand does it (tap() in tools\anim\rest.py, LOW in robots.py)
	std::vector<Landing> Landed();  // those that have come to lie since the last question

private:
	struct Pose
	{
		RE::NiPoint3 at;
		float        heading{ 0.0f };  // which way the top of a card points, clockwise from +y
		float        roll{ 0.0f };     // 0 face up, pi face down
		float        tilt{ 0.0f };     // lifted at its near edge
	};
	struct Piece
	{
		RE::NiPointer<RE::NiAVObject> node;
		Pose                          now, from, to;
		float                         delay{ 0.0f }, time{ 0.0f }, length{ 0.0f }, arc{ 0.0f };
		bool                          shown{ false }, hideAfter{ false };
		bool                          moved{ false };  // the game still takes its last step for a movement (Settle)
		int                           caps{ 0 }, capsTo{ 0 };  // so many are drawn (Caps), so many will be (CapsLater)
		float                         capsIn{ 0.0f };          // in so many seconds, 0: that's how it stays
	};
	struct Push  // a bet on its way with a hand
	{
		bool  on{ false }, begun{ false }, lies{ false };
		float time{ 0.0f };                // since the hand set out; before that, how long it has been waited for
		int   before{ 0 }, slot{ -1 };     // what lay there already; the heap that moves
	};
	static constexpr int kCards = 52, kDeckPiece = 52, kButtonPiece = 53, kSlots = 12, kPotPiles = 54, kBankPiles = kPotPiles + kSlots, kBetPiles = kBankPiles + 6 * kSlots, kHidden = kBetPiles + 6 * kSlots, kPieces = kHidden + 12;  // kHidden: two blurred cards for each place; a pile's slots: the four worths of chips, or the sizes of a heap of caps

	void Put(int a_piece, const Pose& a_pose, bool a_show = true);
	void Move(int a_piece, const Pose& a_to, float a_seconds, float a_delay = 0.0f, float a_arc = 0.0f, bool a_hideAfter = false);
	void Hide(int a_piece);
	void Apply(Piece& a_piece);
	void Settle(Piece& a_piece);
	Pose CardAt(int a_place, int a_index, bool a_up) const;
	Pose BoardAt(int a_index) const;
	Pose PileAt(Pile a_pile, int a_place, int a_worth, int a_count) const;
	Pose DeckAt() const;
	Pose InFront(float a_right, float a_ahead, float a_up, float a_turn) const;  // a point seen from the place the board faces
	static int First(Pile a_pile, int a_place);
	void  MovePushed(int a_place, float a_seconds);
	void  EndPush(int a_place);
	bool  ByHand() const;  // with our own ways of sitting the hand takes them along
	void  Grow(Pile a_pile, int a_place, int a_amount, float a_delay);
	bool  Ones() const { return _heaps && _buyIn > 0; }
	bool  Few() const { return !_heaps && _buyIn > 0 && _step < 5; }  // chips, and what is less than the smallest of them as single caps
	void  Caps(int a_piece, int a_count);
	void  CapsLater(int a_piece, const Pose& a_pose, int a_count, float a_in);
	std::array<int, 12> Count(int a_amount, Pile a_pile) const;
	float Further(int a_slot) const;
	float Lead(int a_slot, int a_count) const;
	Pose  PushedAt(int a_place, int a_slot, int a_count, float a_time) const;

	std::array<Piece, kPieces>          _pieces;
	RE::NiPointer<RE::NiAVObject>       _root;
	std::array<std::array<int, 2>, 6>   _hole{};   // which cards lie before whom (pieces: a card or, before the others, a blurred one), -1 none
	std::array<std::array<int, 2>, 6>   _real{};   // what they are: another one than _hole while a blurred card or a decoy lies there
	std::array<int, 5>                  _board{};  // which cards lie in the middle
	std::array<int, 6>                  _bank{}, _bet{};
	std::array<Push, 6>                 _push{};
	std::vector<Landing>                _landings;
	std::array<float, 6>                _peek{};
	float                               _heldAt{ 0.0f };
	std::array<bool, 6>                 _up{};
	int                                 _pot{ 0 }, _front{ 0 }, _thrown{ 0 };
	int                                 _buyIn{ 0 }, _step{ 5 };
	bool                                _heaps{ true };  // caps in heaps, not chips (Settings::Caps when the table was taken)
};
