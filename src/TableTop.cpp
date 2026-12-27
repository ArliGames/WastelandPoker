#include "TableTop.h"

#include "Places.h"
#include "Settings.h"
#include "Try.h"

namespace
{
	// what a piece's surface is drawn with
	RE::BSLightingShaderProperty* Surface(RE::NiAVObject* a_node)
	{
		const auto geometry = a_node ? a_node->IsGeometry() : nullptr;
		const auto shader = geometry ? geometry->properties[1].get() : nullptr;
		return shader && std::string_view(shader->GetRTTI()->GetName()) == "BSLightingShaderProperty" ? static_cast<RE::BSLightingShaderProperty*>(shader) : nullptr;
	}

	// The game keeps how a shape is drawn (its render passes, the number of triangles in them) from the first picture on; this lets go of it, and the next picture asks the shape again.
	// 2169580: takes the property's lock, clears its passes, sets lastRenderPassState to "none"; the game calls it when it has changed something about a shape
	void Redraw(RE::BSGeometry* a_shape)
	{
		static REL::Relocation<void (*)(RE::BSShaderProperty*)> clearPasses{ REL::ID(2316284) };
		if (const auto shader = a_shape->properties[1].get()) {
			clearPasses(static_cast<RE::BSShaderProperty*>(shader));
		}
	}

	// A copy of a piece of the model, as the game copies a model it has read (434C70; the motorcycle mod's Handlebar1st::Load, seen in the game there): a cloning
	// process set up as the game sets it up, its two tables let go after. The copy is new (nothing holds it yet), and shares the shape's vertices and material.
	RE::NiAVObject* Copy(RE::NiAVObject* a_from)
	{
		using clone_t = RE::NiObject* (*)(RE::NiObject*, void*);
		using drop_t = void (*)(void*);
		static REL::Relocation<clone_t>        clone{ REL::ID(2269855) };       // 16BAE00: CreateClone, then ProcessClone
		static REL::Relocation<drop_t>         dropCopies{ REL::ID(2193874) };  // 33E8F0: the table of what was copied, let go
		static REL::Relocation<drop_t>         dropDone{ REL::ID(2193875) };    // 33E9A0: the table of what was gone through, let go
		static REL::Relocation<std::uintptr_t> endCopies{ REL::ID(2661450) }, endDone{ REL::ID(2661449) };  // the tables' end marks
		static REL::Relocation<std::uint32_t*> copyType{ REL::ID(2703475) };
		static REL::Relocation<char*>          appendChar{ REL::ID(2666440) };
		static_assert(sizeof(RE::NiCloningProcess) == 0x78 && offsetof(RE::NiCloningProcess, processMap) == 0x30 && offsetof(RE::NiCloningProcess, copyType) == 0x60 &&
		              offsetof(RE::NiCloningProcess, appendChar) == 0x64 && offsetof(RE::NiCloningProcess, scale) == 0x68);
		alignas(16) std::array<std::byte, 0x78> proc{};  // two empty tables (no slots, no entries) with their end marks, and:
		const auto put = [&](std::size_t a_at, const auto& a_v) { std::memcpy(proc.data() + a_at, &a_v, sizeof(a_v)); };
		put(0x18, endCopies.address());
		put(0x48, endDone.address());
		put(0x60, *copyType);
		put(0x64, *appendChar);
		put(0x68, std::array<float, 3>{ 1.0f, 1.0f, 1.0f });  // scale
		const auto made = clone(a_from, proc.data());
		dropDone(proc.data() + 0x38);
		dropCopies(proc.data() + 0x08);
		return made ? static_cast<RE::NiAVObject*>(made) : nullptr;  // a copy of what it was made from
	}

	constexpr float kSlap = 0.13f;  // so long before a card lies its sound begins: 55 ms of the card on its way are in every file (LEAD in tools\sound\cards.py), the game takes about 90 ms until it is heard (sound5, 2026-12-27), a picture about 15
	constexpr float kTop = 56.5f, kPi = 3.14159265f, kCardLong = 7.7f, kChip = 0.36f, kUnder = 3.5f;  // kUnder: a heap that far down is out of sight in the wood

	// Caps lie in loose heaps, dropped with physics in Blender (tools\cards\cap_heaps): one whole shape for each size, standing on the wood. How many caps each slot shows; make_table.py has the same
	// Since 2026-12-21 (Arli: "larger cap piles that make more sense ... A huge pile of caps in the pot is fun"): mounds poured in a ring (tools\cards\cap_heaps\drop2.py, heap_m24/m34.json), more of them
	// for the same amount (Try::bigHeaps); before a player no more than 33, or the neighbour's resting arm lies in them (build\bigheap.py)
	constexpr int kHeaps[3][12]{ { 1, 2, 3, 5, 8, 12, 17, 24, 33, 0, 0, 0 }, { 1, 2, 3, 5, 8, 12, 17, 24, 33, 0, 0, 0 }, { 2, 3, 5, 8, 12, 17, 24, 33, 45, 60, 80, 110 } };  // before a player, a bet, the pot
	constexpr int kSmallHeaps[3]{ 17, 12, 33 };  // the biggest each had before
	// the pot's middle goes away from the board as it grows, a big bet further along its way, clear of the own cards (outer radius - 6.6; radius - 4.4, build\bigheap.py)
	constexpr float kPotBack[12]{ 0, 0, 0, 0, 0, 0, 0, 0, 0.2f, 1.6f, 2.1f, 2.5f }, kBetFurther[12]{ 0, 0, 0, 0, 0, 0, 1.0f, 1.5f, 2.5f, 0, 0, 0 };
	constexpr int   kWorth[]{ 5, 25, 100, 500 }, kPileMax = 20;  // what the four chips stand for: what is printed on them
	constexpr int   kFew = 4;  // the slot after them (Few): 1 to 4 single caps in a cash game with real caps, one on the other (make_table.py, WP_OneFew)

	// The cash game with real caps (Arli, 2026-12-22: one cap for each cap): three heaps poured one by one (tools\cards\cap_heaps\grow.py), the first n caps of each are a heap of n: only so many of its
	// triangles are drawn. Before a player round everybody's arms (room.py), a bet and the pot clear of cards, deck and button (room_table.py, the same places as here). Up to kEach one for one, above
	// slower: all the money of six buy-ins is the biggest
	constexpr int   kCapTriangles = 68, kEach = 60, kOneMost[3]{ 80, 80, 110 };  // before a player, a bet, the pot; the model has 80, 90, 110
	constexpr float kOneFurther = 2.0f, kOnePotAhead = 5.6f;                      // always the same, so that nothing that lies there moves when more comes
	// a bet's reach back towards the fingers, less what they lie over it
	float OneLead(int a_count) { return a_count < 3 ? 0.4f : a_count < 12 ? 3.4f : a_count < 48 ? 4.2f : a_count < 71 ? 4.9f : 6.5f; }

	float Ease(float a_t) { return a_t * a_t * (3.0f - 2.0f * a_t); }

	// A bet goes the way of the fingertips: push() in tools\anim\rest.py has the same numbers. Seen from the seat, to the right and ahead: from what he has to beside his cards.
	// The hand stops there; the last bit the caps slide alone
	constexpr float kGripRight = 18.6f, kGripAhead = 32.9f, kWayRight = -0.8129f, kWayAhead = 0.5824f, kWay = 17.35f, kPushSpeed = 29.0f, kRests = 0.80f, kGathers = 0.28f, kSteady = 0.26f;
	constexpr float kHeapRight = 20.0f, kHeapAhead = 31.5f, kChipsRight = 20.0f, kChipsAhead = 31.5f;  // the middle of what a player has: clear of the table's edge (at 22, 28 the biggest hung 3 over it, Arli, 2026-12-22; build\overhang.py), of the own arms and of the neighbour's left elbow in every way of sitting (build\elbow_heap.py, grid4.py, 2026-12-21; at 24, 32 a head on a hand had its elbow in the caps)
	constexpr float kPushTakes = 2.7f;       // the whole movement from a hand that lies near by (rest.py PUSH_TAKES; since build 28 0.24 s more to turn to the caps and as much less for the way home)
	constexpr float kTouches = 0.69f;        // then the fingers lie on them, and what they take along is no longer part of the rest
	constexpr float kDraws = 0.40f;          // so long from then on until they lie before the fingertips and no longer under them: they begin exactly where they lay, or they would jump (push1)
	constexpr float kHandPatience = 3.0f;    // a hand that doesn't come at all: they go alone
	constexpr float kLead[]{ 0.4f, 0.6f, 1.0f, 1.3f, 1.5f, 2.6f, 3.1f, 3.7f, 4.4f, 4.4f, 4.4f, 4.4f };  // the mounds' reach backwards + 0.5, as before  // how far the middle of each size is ahead of the fingertips, which lie on its near edge
	constexpr float kChipsLead = 3.7f;

	// the way done after so many seconds by what is pushed, its middle that far ahead of the fingertips; and whether it lies still
	std::pair<float, bool> WayOf(float a_time, float a_lead, float a_way = kWay)
	{
		const float t = a_time - kRests, letGo = kGathers + kSteady, there = kPushSpeed * (kSteady + 0.5f * kGathers);
		if (t <= 0.0f) {
			return { a_lead, false };
		}
		if (t < letGo) {
			return { a_lead + (t < kGathers ? kPushSpeed * t * t / (2.0f * kGathers) : kPushSpeed * (t - 0.5f * kGathers)), false };
		}
		const float left = std::max(0.5f, a_way - there - a_lead), takes = 2.0f * left / kPushSpeed, u = std::min(1.0f, (t - letGo) / takes);
		return { a_lead + there + left * (2.0f * u - u * u), u >= 1.0f };
	}

	float TurnTo(float a_from, float a_to, float a_t)
	{
		const float d = std::remainder(a_to - a_from, 2.0f * kPi);
		return a_from + d * a_t;
	}

}

// how an amount lies there: a player's own chips as a useful mix, a bet or the pot in as few as will do
std::array<int, 12> TableTop::Count(int a_amount, Pile a_pile) const
{
	const bool          mixed = a_pile == Pile::kBank;
	std::array<int, 12> n{};
	if (_buyIn > 0 && _heaps) {
		const int   most = kOneMost[static_cast<int>(a_pile)];
		const float above = static_cast<float>(most - kEach) * std::log(static_cast<float>(std::max(a_amount, kEach)) / static_cast<float>(kEach)) / std::log(6.0f * static_cast<float>(_buyIn) / static_cast<float>(kEach));
		n[0] = std::clamp(a_amount, 0, kEach) + std::clamp(static_cast<int>(above), 0, most - kEach);
		return n;
	}
	if (_heaps) {  // one heap, the size nearest to what the amount is worth. Big: the pot 100 three caps, 500 twelve, 1,500 twenty-four, 3,000 thirty-three, 6,000 sixty, 9,000 eighty, 13,000 a hundred and ten;
		// before a player and a bet fewer, so that a big winner has twice as many as a buy-in: 100 three, 500 eight, 1,500 seventeen, 3,000 twenty-four, 6,000 thirty-three. Before: 100 two, 500 five, 1,500 twelve, 3,000 seventeen
		if (a_amount > 0) {
			const auto& sizes = kHeaps[static_cast<int>(a_pile)];
			const float worth = static_cast<float>(a_amount) / 1500.0f, caps = !Try::bigHeaps ? 17.0f * std::pow(worth / 2.0f, 0.65f) : a_pile == Pile::kPot ? 24.0f * std::pow(worth, 0.68f) : 17.0f * std::pow(worth, 0.55f);
			const int   most = Try::bigHeaps ? 1000 : kSmallHeaps[static_cast<int>(a_pile)];
			int         best = 0;
			for (int i = 1; i < 12; ++i) {
				if (sizes[i] && sizes[i] <= most && std::abs(static_cast<float>(sizes[i]) - caps) < std::abs(static_cast<float>(sizes[best]) - caps)) {
					best = i;
				}
			}
			n[best] = 1;
		}
		return n;
	}
	int           left = std::max(0, a_amount);
	constexpr int keep[]{ 0, 50, 200, 700 };
	for (int i = 3; i >= 0; --i) {
		n[i] = std::max(0, left - (mixed ? keep[i] : 0)) / kWorth[i];
		n[i] = std::min(n[i], kPileMax);
		left -= n[i] * kWorth[i];
	}
	n[kFew] = Few() ? std::min(left, kWorth[0] - 1) : 0;
	return n;
}

float TableTop::Further(int a_slot) const { return !_heaps ? 0.0f : _buyIn > 0 ? kOneFurther : kBetFurther[a_slot]; }
float TableTop::Lead(int a_slot, int a_count) const { return !_heaps ? kChipsLead : _buyIn > 0 ? OneLead(a_count) : kLead[a_slot]; }

// so many caps of a heap that can show any number (Real): the first ones, the shape has them in the order they were poured in
void TableTop::Caps(int a_piece, int a_count)
{
	auto& p = _pieces[a_piece];
	p.capsIn = 0.0f;
	const bool few = Few() && a_piece >= kPotPiles && (a_piece - kPotPiles) % kSlots == kFew;
	if (const auto shape = (few || (Ones() && a_piece >= kPotPiles)) && p.node ? p.node->IsTriShape() : nullptr) {
		const auto triangles = static_cast<std::uint32_t>(kCapTriangles * std::clamp(a_count, 1, few ? 4 : a_piece >= kBankPiles && a_piece < kBetPiles ? 80 : a_piece < kBankPiles ? 110 : 90));
		if (shape->numTriangles != triangles) {
			shape->numTriangles = triangles;
			Redraw(shape);
		}
		p.caps = a_count;
	}
}

// the same in so many seconds, when what is on its way there arrives; until then what lies there stays
void TableTop::CapsLater(int a_piece, const Pose& a_pose, int a_count, float a_in)
{
	auto& p = _pieces[a_piece];
	Put(a_piece, a_pose, p.shown && p.caps > 0);
	p.capsTo = a_count;
	p.capsIn = std::max(0.01f, a_in);
}

int TableTop::First(Pile a_pile, int a_place)
{
	return a_pile == Pile::kPot ? kPotPiles : (a_pile == Pile::kBank ? kBankPiles : kBetPiles) + kSlots * a_place;
}

int TableTop::Amount(Pile a_pile, int a_place) const
{
	return a_pile == Pile::kPot ? _pot : a_pile == Pile::kBank ? _bank[a_place] : _bet[a_place];
}

bool TableTop::Has(RE::TESObjectREFR* a_table) const
{
	return _root && a_table && a_table->Get3D() == _root.get();
}

bool TableTop::Take(RE::TESObjectREFR* a_table)
{
	Drop();
	const auto root = a_table ? a_table->Get3D() : nullptr;
	if (!root) {
		return false;
	}
	_heaps = Settings::Caps();
	int        found = 0, wanted = 0, copied = 0;
	const auto node = root->IsNode();
	const auto start = std::chrono::steady_clock::now();
	for (int i = 0; i < kPieces; ++i) {
		const int   k = i >= kBetPiles ? i - kBetPiles : i - kBankPiles;
		const bool  caps = i >= kPotPiles && i < kHidden;
		std::string name = i >= kHidden ? std::format("WP_Hidden{:02}", i - kHidden) : i < kCards ? std::format("WP_Card{:02}", i) : i == kDeckPiece ? "WP_Deck"s : i == kButtonPiece ? "WP_Button"s : i < kBankPiles ? std::format("Pot{}", i - kPotPiles) :
			std::format("{}{}{}", i < kBetPiles ? "Bank" : "Bet", k / kSlots, k % kSlots);
		const int  slot = i < kPotPiles ? 0 : (i - kPotPiles) % kSlots;
		const bool ones = caps && Ones(), few = caps && Few() && slot == kFew;
		const bool want = !caps || (ones ? slot < (i >= kBetPiles ? 2 : 1) : _heaps ? kHeaps[i < kBankPiles ? 2 : i < kBetPiles ? 0 : 1][slot] > 0 : slot < 4 || few);
		if (caps) {
			const auto kind = ones ? "WP_One"s : _heaps ? "WP_Heap"s : "WP_"s;
			for (const auto& other : { "WP_"s, "WP_Heap"s, "WP_One"s }) {  // the model has all kinds
				if (const auto lies = other != kind ? root->GetObjectByName((other + name).c_str()) : nullptr) {
					lies->SetAppCulled(true);
				}
			}
			name = kind + name;
		}
		auto& piece = _pieces[i];
		piece = {};
		if (!want) {  // copied for an earlier game that was played with something else
			if (const auto lies = root->GetObjectByName(name.c_str())) {
				lies->SetAppCulled(true);
			}
			continue;
		}
		++wanted;
		piece.node.reset(root->GetObjectByName(name.c_str()));
		if (!piece.node && node && (few || ones)) {  // copies too: what lies there, and of a bet what is on its way
			if (const auto from = root->GetObjectByName(few ? "WP_OneFew" : i < kBankPiles ? "WP_OnePot" : i < kBetPiles ? "WP_OnePlayer" : "WP_OneBet")) {
				piece.node.reset(Copy(from));
				if (piece.node) {
					piece.node->name = name.c_str();
					node->AttachChild(piece.node.get(), false);
					++copied;
				}
			}
		}
		if (const int seat = (i - kBankPiles) / kSlots % 6; !piece.node && !ones && _heaps && node && caps && i >= kBankPiles && seat >= 2) {  // the model holds the heaps of the first two places once
			// (2026-12-21: bigger heaps would have made it twice as big); the others are copies, made here and kept on the table's model under their own names
			if (const auto from = root->GetObjectByName(std::format("WP_Heap{}{}{}", i < kBetPiles ? "Bank" : "Bet", seat % 2, k % kSlots).c_str())) {
				piece.node.reset(Copy(from));
				if (piece.node) {
					piece.node->name = name.c_str();
					node->AttachChild(piece.node.get(), false);
					++copied;
				}
			}
		}
		if (const auto surface = i < kCards ? Surface(piece.node.get()) : nullptr) {  // a card must be drawn for the first time without a light of its own, or it never gets one (look3, 2026-12-20)
			surface->flags.reset(RE::BSShaderProperty::EShaderPropertyFlag::kOwnEmit);
			if (surface->emitColor) {
				*surface->emitColor = { 1.0f, 0.95f, 0.85f };
			}
			surface->emitColorScale = 0.0f;
		}
		found += piece.node ? 1 : 0;
	}
	if (copied > 0) {
		REX::INFO("table top: {} heaps of caps copied ({:.1f} ms)", copied, std::chrono::duration<float, std::milli>(std::chrono::steady_clock::now() - start).count());
	}
	if (found != wanted) {
		REX::WARN("table top: {} of {} pieces found", found, wanted);
		Drop();
		return false;
	}
	_root.reset(root);
	for (auto& h : _hole) {
		h = { -1, -1 };
	}
	for (auto& h : _real) {
		h = { -1, -1 };
	}
	_board.fill(-1);
	return true;
}

void TableTop::Drop()
{
	for (auto& p : _pieces) {
		p.node.reset();
	}
	_root.reset();
}

void TableTop::Apply(Piece& a_piece)
{
	if (!a_piece.node) {
		return;
	}
	const auto& p = a_piece.now;
	const float ch = std::cos(p.heading), sh = std::sin(p.heading), cr = std::cos(p.roll), sr = std::sin(p.roll), ct = std::cos(p.tilt), st = std::sin(p.tilt);
	// the card's own right, top and face, first rolled about its long side, then lifted about its far edge, then turned on the table
	const RE::NiPoint3 right{ cr, st * sr, -ct * sr }, top{ 0.0f, ct, st }, face{ sr, -st * cr, ct * cr };
	const auto         turned = [&](const RE::NiPoint3& a_v) { return RE::NiPoint3{ a_v.x * ch + a_v.y * sh, -a_v.x * sh + a_v.y * ch, a_v.z }; };
	auto               x = turned(right), y = turned(top);
	const auto         z = turned(face);
	if (Try::headsUp && cr < 0.0f) {
		// Lifted at its near edge a card shows its owner its foot on top: the big suit in its middle stood on its head, with every card (Arli, 2026-12-22). So while it lies face down it is turned half
		// round; no back shows it, and when it is turned over it changes as it stands on its edge: the table reads it as before
		x = -x;
		y = -y;
	}
	auto&              m = a_piece.node->local;
	m.rotate.entry[0] = { x.x, x.y, x.z, 0.0f };  // the engine keeps the three axes as rows
	m.rotate.entry[1] = { y.x, y.y, y.z, 0.0f };
	m.rotate.entry[2] = { z.x, z.y, z.z, 0.0f };
	m.translate = p.at;
	a_piece.node->SetAppCulled(!a_piece.shown);
	RE::NiUpdateData data{};
	a_piece.node->Update(data);
	a_piece.moved = true;
}

// Every update keeps the place before it as "where it was a picture ago" (NiAVObject::previousWorld), and the smoothing of edges (TAA) takes the difference for movement: a thing that gets no update after
// its last step counts as sliding for good, and the picture of an earlier place is blended into it: cards printed double, a deck that shimmers (Arli, 2026-12-21). One update more, and it lies still.
void TableTop::Settle(Piece& a_piece)
{
	if (a_piece.moved && a_piece.node && Try::settles) {
		RE::NiUpdateData data{};
		a_piece.node->Update(data);
		a_piece.moved = false;
	}
}

void TableTop::Put(int a_piece, const Pose& a_pose, bool a_show)
{
	auto& p = _pieces[a_piece];
	p.now = p.from = p.to = a_pose;
	p.length = p.delay = p.time = 0.0f;
	p.shown = a_show;
	p.hideAfter = false;
	p.capsIn = 0.0f;
	Apply(p);
	Settle(p);  // put there, not moved there
}

void TableTop::Hide(int a_piece)
{
	Put(a_piece, _pieces[a_piece].now, false);
}

void TableTop::Move(int a_piece, const Pose& a_to, float a_seconds, float a_delay, float a_arc, bool a_hideAfter)
{
	auto& p = _pieces[a_piece];
	p.from = p.now;
	p.to = a_to;
	p.time = 0.0f;
	p.length = std::max(0.01f, a_seconds);
	p.delay = a_delay;
	p.arc = a_arc;
	p.hideAfter = a_hideAfter;
	p.shown = true;
	Apply(p);
}

std::vector<TableTop::Landing> TableTop::Landed()
{
	std::vector<Landing> there;
	std::erase_if(_landings, [&](const Landing& l) {
		if (l.in > 0.0f) {
			return false;
		}
		there.push_back(l);
		return true;
	});
	return there;
}

bool TableTop::Moving() const
{
	return std::ranges::any_of(_pieces, [](const Piece& p) { return p.length > 0.0f; });
}

void TableTop::Update(float a_seconds)
{
	if (!_root) {
		return;
	}
	for (auto& l : _landings) {
		l.in -= a_seconds;
	}
	for (int i = 0; i < 6; ++i) {
		MovePushed(i, a_seconds);
	}
	for (int i = kPotPiles; i < kHidden; ++i) {
		if (auto& p = _pieces[i]; p.capsIn > 0.0f && (p.capsIn -= a_seconds) <= 0.0f) {
			Caps(i, p.capsTo);
			p.shown = p.capsTo > 0;
			Apply(p);
		}
	}
	for (auto& p : _pieces) {
		if (p.length <= 0.0f) {
			Settle(p);
			continue;
		}
		if (p.delay > 0.0f) {
			p.delay -= a_seconds;
			Settle(p);
			continue;
		}
		p.time += a_seconds;
		const float t = std::min(1.0f, p.time / p.length), e = Ease(t);
		p.now.at = p.from.at + (p.to.at - p.from.at) * e;
		p.now.at.z += p.arc * 4.0f * t * (1.0f - t);
		p.now.heading = TurnTo(p.from.heading, p.to.heading, e);
		p.now.roll = p.from.roll + (p.to.roll - p.from.roll) * e;
		p.now.tilt = p.from.tilt + (p.to.tilt - p.from.tilt) * e;
		if (t >= 1.0f) {
			p.now = p.to;
			p.length = 0.0f;
			p.shown = !p.hideAfter;
		}
		Apply(p);
	}
}

// ---------------------------------------------------------------- where things lie

TableTop::Pose TableTop::InFront(float a_right, float a_ahead, float a_up, float a_turn) const
{
	const float h = Places::Of(_front).heading;
	return { Places::ToWorld({ 0.0f, 0.0f, kTop }, h, { a_right, a_ahead, a_up }), h + a_turn, 0.0f, 0.0f };
}

// clear of the bet of the second to the player's left, twelve caps and on its way, of the button and of cards turned up (build\deckfind.py; until build 16 at (-24.5, 1), where big bets lay in it)
TableTop::Pose TableTop::DeckAt() const { return InFront(-20.5f, -0.5f, 0.0f, 0.12f); }

TableTop::Pose TableTop::BoardAt(int a_index) const { return InFront((static_cast<float>(a_index) - 2.0f) * 6.1f, -8.0f, 0.05f, 0.0f); }

TableTop::Pose TableTop::CardAt(int a_place, int a_index, bool a_up) const
{
	const auto place = Places::Of(a_place);
	if (Try::overlap) {
		// Half a card's width apart, one over the other. The second to come lies left and on top: when they are lifted one sees them from below, and then the right one is in front and the left one's number is
		// free. Turned up, whoever plays reads them: the one further left for the player is underneath, whichever side of the table they lie on
		const bool  left = a_index == 1;
		const bool  same = std::cos(place.heading - Places::Of(_front).heading) > 0.0f;  // the owner's left is the player's left too
		const bool  over = a_up ? left != same : left;
		const float ahead = (a_up ? (same ? 1.0f : -1.0f) : 1.0f) * (over ? 0.35f : -0.35f);
		const auto  at = Places::ToWorld({ place.at.x, place.at.y, kTop }, place.heading, { left ? -1.3f : 1.45f, (!a_up ? 34.0f : Try::hands ? 46.0f : 37.0f) + ahead, over ? 0.12f : 0.05f });
		return { at, place.heading + (over ? 0.06f : -0.04f), a_up ? 0.0f : kPi, 0.0f };
	}
	// side by side before the player, a little crooked, as they come; turned up they lie straight and apart, nearer the middle
	const float side = a_up ? (a_index ? 3.0f : -3.0f) : (a_index ? 1.9f : -1.7f), far = !a_up ? 34.0f : Try::hands ? 46.0f : 37.0f;  // by hand: ahead of where a hand rests, or it hides them from the others (show1, 2026-12-20)
	const auto  at = Places::ToWorld({ place.at.x, place.at.y, kTop }, place.heading, { side, far, a_index ? 0.12f : 0.05f });
	return { at, place.heading + (a_up ? 0.0f : a_index ? 0.10f : -0.06f), a_up ? 0.0f : kPi, 0.0f };
}

TableTop::Pose TableTop::PileAt(Pile a_pile, int a_place, int a_worth, int a_count) const
{
	const float up = _heaps || a_worth == kFew ? 0.0f : static_cast<float>(a_count) * kChip;
	const float turn = _heaps && _buyIn > 0 ? 0.0f : _heaps ? 1.3f * static_cast<float>(a_place) : 0.7f * static_cast<float>(a_worth) + 0.4f * static_cast<float>(a_place);  // every size of a heap the same way round: it is the smaller one with more caps on it
	if (_heaps) {
		if (a_pile == Pile::kPot) {
			return InFront(0.0f, _buyIn > 0 ? kOnePotAhead : 3.0f + kPotBack[a_worth], up, 0.0f);
		}
		const auto place = Places::Of(a_place);
		return { Places::ToWorld({ place.at.x, place.at.y, kTop }, place.heading, a_pile == Pile::kBank ? (Try::rest ? RE::NiPoint3{ kHeapRight, kHeapAhead, up } : RE::NiPoint3{ 18.5f, 30.5f, up }) : ByHand() ? RE::NiPoint3{ kGripRight + kWayRight * (kWay + Further(a_worth)), kGripAhead + kWayAhead * (kWay + Further(a_worth)), up } : RE::NiPoint3{ 0.0f, 44.0f, up }), place.heading + turn, 0.0f, 0.0f };
	}
	const int spot = Few() ? (a_worth + 1) % 5 : a_worth;  // single caps have the first spot, and the fingers right behind them: most bets at such a table are small. 500 lies behind the others then
	if (a_pile == Pile::kPot) {
		return spot == 4 ? InFront(0.0f, 7.3f, up, turn) : InFront(-6.0f + 4.0f * static_cast<float>(3 - spot), 3.0f + (spot & 1 ? 0.6f : 0.0f), up, turn);
	}
	const auto  place = Places::Of(a_place);
	if (a_pile == Pile::kBet && ByHand()) {  // two by two, or one hand doesn't push them
		return { Places::ToWorld({ place.at.x, place.at.y, kTop }, place.heading, { kGripRight + kWayRight * kWay + 3.9f * static_cast<float>(spot & 1) - 1.95f, kGripAhead + kWayAhead * kWay + 3.9f * static_cast<float>(spot >> 1) - 1.95f, up }), place.heading + turn, 0.0f, 0.0f };
	}
	const float side = a_pile == Pile::kBank ? (Try::rest ? kChipsRight - 1.95f : 16.5f) + 3.9f * static_cast<float>(spot & 1) : -5.7f + 3.8f * static_cast<float>(3 - spot);
	const float far = a_pile == Pile::kBank ? (Try::rest ? kChipsAhead - 1.95f : 28.5f) + 3.9f * static_cast<float>(spot >> 1) : 43.5f;
	return { Places::ToWorld({ place.at.x, place.at.y, kTop }, place.heading, { side, far, up }), place.heading + turn, 0.0f, 0.0f };
}

// ---------------------------------------------------------------- what happens

void TableTop::Clear()
{
	for (int i = 0; i < kPieces; ++i) {
		Hide(i);
	}
	for (auto& h : _hole) {
		h = { -1, -1 };
	}
	for (auto& h : _real) {
		h = { -1, -1 };
	}
	_board.fill(-1);
	_bank.fill(0);
	_bet.fill(0);
	_push = {};
	_landings.clear();
	_up.fill(false);
	_peek.fill(0.0f);
	_pot = _thrown = 0;
	Put(kDeckPiece, DeckAt());
}

void TableTop::AtRest()
{
	Clear();
	Put(kButtonPiece, InFront(-24.5f, -8.0f, 0.0f, 0.3f));
	const auto n = !_heaps ? std::array<int, 12>{ 12, 15, 9, 6 } : _buyIn > 0 ? std::array<int, 12>{ 24 } : Count(1000, Pile::kPot);
	for (int i = 0; i < kSlots; ++i) {
		Caps(kPotPiles + i, n[i]);
		Put(kPotPiles + i, PileAt(Pile::kPot, 0, i, n[i]), n[i] > 0);
	}
}

void TableTop::Button(int a_place, bool a_at_once)
{
	const auto place = Places::Of(a_place);
	const Pose to{ Places::ToWorld({ place.at.x, place.at.y, kTop }, place.heading, { -9.0f, 41.0f, 0.0f }), place.heading, 0.0f, 0.0f };
	if (a_at_once || !_pieces[kButtonPiece].shown) {
		Put(kButtonPiece, to);
	} else {
		Move(kButtonPiece, to, 0.7f, 0.0f, 1.5f);
	}
}

void TableTop::Deal(int a_place, int a_index, Poker::Card a_card, float a_delay, Poker::Card a_decoy)
{
	if (a_card >= kCards) {
		return;
	}
	// The others' faces can be seen when they lift them, and the camera may go round the table: until they are shown a card lies there whose face is blurred, the same one for all. Up to build 36 it was a decoy,
	// a card that couldn't come out in that hand: nothing given away, but it looked like the real thing (Arli, 2026-12-22)
	const int lies = a_decoy >= kCards ? a_card : Try::blurred ? kHidden + 2 * a_place + a_index : a_decoy;
	auto      from = DeckAt();
	from.at.z += 2.1f;
	from.roll = kPi;
	Put(lies, from);
	auto to = CardAt(a_place, a_index, false);
	Move(lies, to, 0.38f, a_delay, 1.2f);
	_hole[a_place][a_index] = lies;
	_real[a_place][a_index] = a_card;
	_up[a_place] = false;
	_peek[a_place] = 0.0f;
	_landings.push_back({ a_delay + 0.36f - kSlap, Pile::kBet, a_place, 0, to.at, What::kCard });
}

void TableTop::Taps(int a_place, bool a_robot)
{
	const auto place = Places::Of(a_place);
	const auto at = Places::ToWorld({ place.at.x, place.at.y, kTop }, place.heading, { 13.4f, 24.4f, 0.0f });
	for (const float in : { a_robot ? 0.60f : 0.68f, a_robot ? 1.06f : 0.90f }) {
		_landings.push_back({ in, Pile::kBet, a_place, 0, at, What::kTap });
	}
}

void TableTop::Board(int a_index, Poker::Card a_card, float a_delay)
{
	if (a_card >= kCards) {
		return;
	}
	auto from = DeckAt();
	from.at.z += 2.1f;
	from.roll = kPi;
	Put(a_card, from);
	Move(a_card, BoardAt(a_index), 0.5f, a_delay, 4.5f);
	_landings.push_back({ a_delay + 0.48f - kSlap, Pile::kPot, 0, 0, BoardAt(a_index).at, What::kCard });
	_board[a_index] = a_card;
}

void TableTop::Show(int a_place, float a_delay)
{
	if (_up[a_place]) {
		return;
	}
	_up[a_place] = true;
	_peek[a_place] = 0.0f;
	for (int i = 0; i < 2; ++i) {
		if (const int decoy = _hole[a_place][i], real = _real[a_place][i]; decoy >= 0 && real >= 0 && real != decoy) {  // face down still: the real one takes its place, the same back
			Put(real, _pieces[decoy].now);
			Hide(decoy);
			_hole[a_place][i] = real;
		}
		if (_hole[a_place][i] >= 0) {
			const auto to = CardAt(a_place, i, true);
			const float delay = a_delay + 0.12f * static_cast<float>(i);
			Move(_hole[a_place][i], to, 0.45f, delay, 5.0f);
			_landings.push_back({ delay + 0.43f - kSlap, Pile::kBet, a_place, 0, to.at, What::kCard });
		}
	}
}

void TableTop::Fold(int a_place, float a_delay)
{
	for (int i = 0; i < 2; ++i) {
		if (_hole[a_place][i] >= 0) {
			auto to = InFront(24.0f, 0.5f, 0.05f + 0.07f * static_cast<float>(_thrown), 0.35f * static_cast<float>(_thrown % 5 - 2) + 0.2f);
			to.at.x += 0.5f * static_cast<float>(_thrown % 3 - 1);
			to.roll = kPi;
			const float delay = a_delay + 0.08f * static_cast<float>(i);
			Move(_hole[a_place][i], to, 0.5f, delay, 0.8f);
			_landings.push_back({ delay + 0.47f - kSlap, Pile::kPot, 0, 0, to.at, What::kCard });
			_hole[a_place][i] = -1;
			++_thrown;
		}
	}
	_up[a_place] = false;
	_peek[a_place] = 0.0f;
}

void TableTop::Gather()
{
	auto to = DeckAt();
	to.at.z += 0.5f;
	to.roll = kPi;
	float delay = 0.0f;
	for (int i = 0; i < kPieces; ++i) {
		if ((i < kCards || i >= kHidden) && _pieces[i].shown) {
			Move(i, to, 0.45f, delay, 1.5f, true);
			delay += 0.02f;
		}
	}
	if (delay > 0.0f) {  // only when there were cards on the table: not before the first hand
		_landings.push_back({ 0.02f, Pile::kPot, 0, 0, to.at, What::kShuffle });
	}
	for (auto& h : _hole) {
		h = { -1, -1 };
	}
	for (auto& h : _real) {
		h = { -1, -1 };
	}
	_board.fill(-1);
	_up.fill(false);
	_thrown = 0;
}

void TableTop::Peek(int a_place, float a_amount)
{
	if (_up[a_place] || std::abs(a_amount - _peek[a_place]) < 0.002f) {
		return;
	}
	for (int i = 0; i < 2; ++i) {
		const int card = _hole[a_place][i];
		if (card < 0 || _pieces[card].length > 0.0f) {
			return;
		}
		auto        pose = CardAt(a_place, i, false);
		const float tilt = a_amount * 0.85f, half = kCardLong * 0.5f;  // the far edge stays on the table, the near one comes up
		const auto  place = Places::Of(a_place);
		const float held = a_place == _front ? _heldAt * std::min(1.0f, a_amount * 3.0f) : 0.0f;  // all of it from the third of the lift at which the view cuts in: her hand is there from the beginning
		pose.at += RE::NiPoint3{ std::sin(place.heading), std::cos(place.heading), 0.0f } * (half * (1.0f - std::cos(tilt)) + held);
		pose.at.z += half * std::sin(tilt);
		pose.tilt = -tilt;
		if (a_place == _front && !Try::asLie) {
			const float to = Try::overlap ? (i ? -3.0f : -0.55f) : Try::apart[i].load();  // lifted they end where they always did: no finger covers a number there (look3)
			pose.at += RE::NiPoint3{ std::cos(place.heading), -std::sin(place.heading), 0.0f } * (to * a_amount);
		}
		Put(card, pose);
	}
	_peek[a_place] = a_amount;
}

namespace
{
	void LightPiece(RE::NiAVObject* a_piece, float a_amount)
	{
		if (const auto surface = a_piece ? Surface(a_piece) : nullptr) {
			surface->emitColorScale = a_amount;  // the picture it follows is in the material (Cards.BGSM)
			a_amount > 0.0f ? surface->flags.set(RE::BSShaderProperty::EShaderPropertyFlag::kOwnEmit) : surface->flags.reset(RE::BSShaderProperty::EShaderPropertyFlag::kOwnEmit);
		}
	}
}

void TableTop::Light(int a_place, float a_amount)
{
	for (const int card : _hole[a_place]) {
		if (card >= 0) {
			LightPiece(_pieces[card].node.get(), a_amount);
		}
	}
}

void TableTop::LightBoard(float a_amount)
{
	for (int card = 0; card < kCards; ++card) {  // off: all of them, those of the hand before may be back in the deck by now
		if (a_amount <= 0.0f || std::ranges::contains(_board, card)) {
			LightPiece(_pieces[card].node.get(), a_amount);
		}
	}
}

void TableTop::Chips(Pile a_pile, int a_place, int a_amount)
{
	const auto n = Count(a_amount, a_pile);
	for (int i = 0; i < kSlots; ++i) {
		Caps(First(a_pile, a_place) + i, n[i]);
		Put(First(a_pile, a_place) + i, PileAt(a_pile, a_place, i, n[i]), n[i] > 0);
	}
	(a_pile == Pile::kPot ? _pot : a_pile == Pile::kBank ? _bank[a_place] : _bet[a_place]) = a_amount;
}

void TableTop::Bet(int a_place, int a_bankAfter, int a_betAfter, bool a_byHand)
{
	EndPush(a_place);
	const int before = _bet[a_place], more = a_betAfter - before;
	if (more < 0) {  // what nobody called comes back
		auto       n = Count(-more, Pile::kBet);
		const auto stays = Count(a_betAfter, Pile::kBet);
		Chips(Pile::kBet, a_place, a_betAfter);
		if (Ones()) {
			std::swap(n[0], n[1]);
		}
		for (int i = 0; i < kSlots; ++i) {
			if (n[i] > 0 && stays[i] == 0) {
				const int piece = First(Pile::kBet, a_place) + i;
				Caps(piece, n[i]);
				Put(piece, PileAt(Pile::kBet, a_place, i, n[i]));
				Move(piece, PileAt(Pile::kBank, a_place, i, n[i]), 0.5f, 0.0f, 0.6f, true);
			}
		}
		Grow(Pile::kBank, a_place, a_bankAfter, 0.4f);
		_landings.push_back({ 0.5f, Pile::kBank, a_place, -more, PileAt(Pile::kBank, a_place, 0, 0).at });
		return;
	}
	if (a_byHand && ByHand()) {
		_bank[a_place] = a_bankAfter;
		_bet[a_place] = a_betAfter;
		_push[a_place] = { .on = true, .before = before };
		return;
	}
	_landings.push_back({ Try::push ? 1.2f : 0.45f, Pile::kBet, a_place, more, PileAt(Pile::kBet, a_place, 0, 0).at });
	Chips(Pile::kBank, a_place, a_bankAfter);
	if (Ones()) {  // only what he puts in is on its way, and lies with the rest when it is there
		const int  lies = First(Pile::kBet, a_place), count = Count(more, Pile::kBet)[0];
		const auto there = PileAt(Pile::kBet, a_place, 0, 0);
		Caps(lies + 1, count);
		Put(lies + 1, PileAt(Pile::kBank, a_place, 0, 0), count > 0);
		if (count > 0) {
			Move(lies + 1, there, 0.55f, 0.65f, 0.0f, true);
		}
		CapsLater(lies, there, Count(a_betAfter, Pile::kBet)[0], 1.18f);
		_bet[a_place] = a_betAfter;
		return;
	}
	const auto lay = Count(before, Pile::kBet);
	Chips(Pile::kBet, a_place, a_betAfter);
	const auto n = Count(a_betAfter, Pile::kBet);
	for (int i = 0; i < kSlots; ++i) {
		if (n[i] > 0) {
			const int piece = First(Pile::kBet, a_place) + i;
			Put(piece, PileAt(Pile::kBank, a_place, i, n[i]));
			Move(piece, PileAt(Pile::kBet, a_place, i, n[i]), Try::push ? 0.55f : 0.45f, Try::push ? 0.65f : 0.05f * static_cast<float>(i), Try::push ? 0.0f : 1.0f);  // with the hand
		} else if (_heaps && lay[i] > 0) {  // what lay there stays until the rest is with it
			const auto there = PileAt(Pile::kBet, a_place, i, lay[i]);
			Put(First(Pile::kBet, a_place) + i, there);
			Move(First(Pile::kBet, a_place) + i, there, 0.1f, Try::push ? 1.1f : 0.4f, 0.0f, true);
		}
	}
}

bool TableTop::ByHand() const { return Try::push && Try::rest; }

void TableTop::Pushes(int a_place, float a_takes)
{
	if (auto& p = _push[a_place]; p.on && !p.begun) {
		p.begun = true;
		p.time = -std::max(0.0f, a_takes - kPushTakes);  // a gesture is seen at once: measured in push1, build\reach.py
	}
}

TableTop::Pose TableTop::PushedAt(int a_place, int a_slot, int a_count, float a_time) const
{
	auto        pose = PileAt(Pile::kBet, a_place, a_slot, a_count);
	const float way = kWay + Further(a_slot), lead = Lead(a_slot, a_count), left = way - WayOf(a_time, lead, way).first, h = Places::Of(a_place).heading;
	const bool  one = Ones() ? a_count == 1 : _heaps && a_slot == 0;  // a single cap: the fingers take it where they land, not out of the far side of the heap (round 5: they lay 0.6 s on caps that stayed)
	const float still = one ? 0.0f : 1.0f - Ease(std::clamp((a_time - kTouches) / kDraws, 0.0f, 1.0f));
	const float lay = _heaps ? kHeapRight : kChipsRight, layAhead = _heaps ? kHeapAhead : kChipsAhead;
	float       right = -kWayRight * left + still * (lay - kGripRight - kWayRight * lead), ahead = -kWayAhead * left + still * (layAhead - kGripAhead - kWayAhead * lead);
	if (one) {  // nor does it lie in the middle of its heap: the cap itself goes with the fingertips, and comes to its own spot while it slides alone
		const auto [x, y] = Ones() ? std::pair{ 0.0f, 0.0f } : a_place % 2 ? std::pair{ 0.515f, -0.8413f } : std::pair{ -1.2674f, 0.5492f };  // tools\cards\cap_heaps, size 1: heap_m24 at odd places, heap_m34 at even ones (tools\nif\make_table.py)
		const float a = 1.3f * static_cast<float>(a_place), slides = kPushSpeed * (kSteady + 0.5f * kGathers) + lead;
		const float with = 1.0f - Ease(std::clamp((way - left - slides) / std::max(0.5f, way - slides), 0.0f, 1.0f));
		right -= with * (x * std::cos(a) + y * std::sin(a));
		ahead -= with * (-x * std::sin(a) + y * std::cos(a));
	}
	pose.at.x += std::cos(h) * right + std::sin(h) * ahead;
	pose.at.y += -std::sin(h) * right + std::cos(h) * ahead;
	return pose;
}

// one step of a bet that goes with a hand
void TableTop::MovePushed(int a_place, float a_seconds)
{
	auto& p = _push[a_place];
	if (!p.on) {
		return;
	}
	p.time += a_seconds;
	if (!p.begun) {
		if (p.time > kHandPatience) {
			REX::INFO("place {}: no hand came for the bet", a_place);
			p.begun = true;
			p.time = kTouches;
		}
		return;
	}
	if (p.time < kTouches) {
		return;
	}
	const int  first = First(Pile::kBet, a_place);
	const auto lay = Count(p.before, Pile::kBet);
	auto       n = Count(_heaps ? _bet[a_place] - p.before : _bet[a_place], Pile::kBet);
	if (Ones()) {
		std::swap(n[0], n[1]);  // what lies there already is the first, this one the second
	} else if (_heaps) {  // a heap of the size that lies there already: there is only one of each, so the next one
		const auto slot = static_cast<int>(std::ranges::find(n, 1) - n.begin());
		if (slot < kSlots && lay[slot] > 0) {
			n[slot] = 0;
			n[slot + 1 < kSlots && kHeaps[static_cast<int>(Pile::kBet)][slot + 1] > 0 ? slot + 1 : slot - 1] = 1;
		}
	}
	if (!p.lies) {
		p.lies = true;
		Chips(Pile::kBank, a_place, _bank[a_place]);
	}
	bool there = true;
	for (int i = 0; i < kSlots; ++i) {
		if (n[i] > 0) {
			p.slot = i;
			Caps(first + i, n[i]);
			Put(first + i, PushedAt(a_place, i, n[i], p.time));
			there = there && WayOf(p.time, Lead(i, n[i]), kWay + Further(i)).second;
		}
	}
	if (there) {
		_landings.push_back({ 0.0f, Pile::kBet, a_place, _bet[a_place] - p.before, PileAt(Pile::kBet, a_place, 0, 0).at });
		EndPush(a_place);
	}
}

void TableTop::EndPush(int a_place)
{
	if (_push[a_place].on) {
		_push[a_place] = {};
		Chips(Pile::kBank, a_place, _bank[a_place]);
		Chips(Pile::kBet, a_place, _bet[a_place]);
	}
}

std::optional<RE::NiPoint3> TableTop::Pushed(int a_place, int& a_size) const
{
	const auto& p = _push[a_place];
	a_size = p.slot < 0 ? 0 : Ones() ? std::max(1, _pieces[First(Pile::kBet, a_place) + p.slot].caps) : _heaps ? kHeaps[static_cast<int>(Pile::kBet)][p.slot] : 100 + p.slot;
	return p.on && p.lies && p.slot >= 0 ? std::optional{ _pieces[First(Pile::kBet, a_place) + p.slot].now.at } : std::nullopt;
}

// a pile comes up out of the wood: a pile of chips longer, or the next size of the heap, which has the old one in it
void TableTop::Grow(Pile a_pile, int a_place, int a_amount, float a_delay)
{
	const auto n = Count(a_amount, a_pile);
	if (Ones()) {  // the same heap, with more caps on it when they arrive
		CapsLater(First(a_pile, a_place), PileAt(a_pile, a_place, 0, 0), n[0], a_delay + 0.12f);
	}
	for (int i = 0; i < kSlots && !Ones(); ++i) {
		const int  piece = First(a_pile, a_place) + i;
		if (n[i] == 0 && !_pieces[piece].shown) {
			continue;  // a size that isn't there stays away. Until build 21 all twelve came up out of the wood together and were one huge heap for a moment (Arli, 2026-12-21: "the pile in the middle gets huge for a second before shrinking back down again"; pot1)
		}
		const auto to = PileAt(a_pile, a_place, i, n[i]);
		auto       from = to;
		if (n[i] > 0) {
			Caps(piece, n[i]);
		}
		from.at.z = _pieces[piece].shown ? _pieces[piece].now.at.z : _heaps ? kTop - kUnder : kTop;
		Put(piece, from);
		Move(piece, to, 0.3f, a_delay, 0.0f, n[i] == 0);
	}
	(a_pile == Pile::kPot ? _pot : a_pile == Pile::kBank ? _bank[a_place] : _bet[a_place]) = a_amount;
}

void TableTop::Collect(const std::array<int, 6>& a_bets, int a_potAfter)
{
	for (int place = 0; place < 6; ++place) {
		EndPush(place);
		const auto n = Count(a_bets[place], Pile::kBet);
		for (int i = 0; i < kSlots; ++i) {
			if (n[i] > 0) {
				Move(First(Pile::kBet, place) + i, PileAt(Pile::kPot, 0, i, n[i]), 0.55f, 0.0f, 0.6f, true);
			}
		}
		_bet[place] = 0;
	}
	Grow(Pile::kPot, 0, a_potAfter, 0.4f);  // as they arrive
	if (std::ranges::any_of(a_bets, [](int b) { return b > 0; })) {
		_landings.push_back({ 0.5f, Pile::kPot, 0, a_potAfter, PileAt(Pile::kPot, 0, 0, 0).at });
	}
}

void TableTop::Win(int a_place, int a_potAfter, int a_bankAfter, int a_amount)
{
	// what they win slides over as a bet in reverse, then lies with the rest
	const auto n = Count(a_amount, Ones() ? Pile::kPot : Pile::kBet);  // as many as there were in the middle
	for (int i = 0; i < kSlots; ++i) {
		if (n[i] > 0) {
			const int piece = First(Pile::kBet, a_place) + i;
			Caps(piece, n[i]);
			Put(piece, PileAt(Pile::kPot, 0, i, n[i]));
			Move(piece, PileAt(Pile::kBank, a_place, i, n[i]), 0.7f, 0.04f * static_cast<float>(i), 0.8f, true);
		}
	}
	Chips(Pile::kPot, 0, a_potAfter);
	Grow(Pile::kBank, a_place, a_bankAfter, 0.6f);
	_landings.push_back({ 0.7f, Pile::kBank, a_place, a_amount, PileAt(Pile::kBank, a_place, 0, 0).at });
}

void TableTop::BuysIn(int a_place, int a_amount, float a_in)
{
	Grow(Pile::kBank, a_place, a_amount, std::max(0.0f, a_in));
	_landings.push_back({ std::max(0.0f, a_in) + 0.1f, Pile::kBank, a_place, a_amount, PileAt(Pile::kBank, a_place, 0, 0).at });
}
