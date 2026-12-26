#include "Cuts.h"

#include "Engine.h"
#include "Guests.h"
#include "Places.h"
#include "Platform.h"
#include "Session.h"
#include "Try.h"

namespace Cuts
{
	namespace
	{
		struct State
		{
			bool                on{ false };
			RE::ObjectRefHandle who;
			RE::NiPoint3        from, to, at;  // the camera moves slowly from one point to the other, looking at the third
			float               time{ 0.0f }, length{ 0.0f };
			float               lower{ 9.0f };  // how far under the middle of his head
			bool                fits{ false };  // Winner: everything from his head down to the nearest card is to be in the picture
			RE::NiPoint3        head;           // the upper end of that
			std::array<RE::NiPoint3, 4> low;    // the corners of the row of cards in the middle: whichever is nearest is the lower one
			float               over{ 0.0f }, wide{ 0.0f };
		};
		State        g;
		Held         g_held{ Held::kNo };

		// how far she has turned the camera that stays, and where it is on its way there
		struct Turned
		{
			float round{ 0.0f }, up{ 0.0f };
			float roundNow{ 0.0f }, upNow{ 0.0f };
			float roundGoes{ 0.0f }, upGoes{ 0.0f };  // how fast, radians a second (Try::smooth)
		};

		// Something that is drawn to a point, the faster the farther, without swinging past it, and that has to get under way first. The same way whatever the frames take
		void Draw(float& a_at, float& a_goes, float a_to, float a_pull, float a_seconds)
		{
			const float off = a_at - a_to, push = a_goes + a_pull * off, fades = std::exp(-a_pull * a_seconds);
			a_at = a_to + (off + push * a_seconds) * fades;
			a_goes = (push - a_pull * (off + push * a_seconds)) * fades;
		}
		Turned          g_turned;
		float           g_roundBy{ 0.0f }, g_upBy{ 0.0f };  // Goes

		// The game says in whole milliseconds how long a picture took: at 165 a second 5, 6, 7 by turns where the screen shows one every 6.06. A step of the camera reckoned from that is a fifth too long
		// or too short, another one with every picture (Arli, 2026-12-22: "still very jittery when I move it using the analog stick"; build\\jitter_sim.py: 6.5 pixels of 22). Evened out over the last dozen it is 0.4
		float Even(float a_seconds)
		{
			static float is = 0.0f;
			if (a_seconds <= 0.0f) {
				return 0.0f;  // the game stands still
			}
			is = is <= 0.0f ? a_seconds : is + 0.08f * std::clamp(a_seconds - is, -0.5f * is, 0.5f * is);  // a single long one hardly counts
			return is;
		}
		constexpr float kLowest = 0.26f, kHighest = 1.35f;  // radians over the table: not through the heads, not over the top
		// where there is no room for the camera that stays
		float         g_room{ 1.0f }, g_roomGoes{ 0.0f }, g_seconds{ 0.0f };
		double        g_roomAt{ -1.0 };
		std::uint32_t g_inWay{ 0 };
		float         g_lowest{ 1.0f };  // the least room since the last question (tests)
		std::uint32_t g_lowestBy{ 0 };
		std::mt19937 g_random{ std::random_device{}() };
		float        Between(float a_low, float a_high) { return std::uniform_real_distribution<float>(a_low, a_high)(g_random); }

		RE::NiPoint3 Head(RE::Actor* a_who)
		{
			if (const float over = Guests::Over(a_who); over > 0.0f) {
				return Guests::Barrel(a_who, over);
			}
			const auto root = a_who->Get3D();
			const auto people = root ? root->GetObjectByName("HEAD") : nullptr;
			const auto head = people || !root ? people : root->GetObjectByName("HeadNod");  // people, robots
			return head ? head->world.translate : a_who->data.location + RE::NiPoint3(0.0f, 0.0f, 85.0f);
		}
	}

	namespace
	{
		// The view that has the winner under the message and the whole row of cards over the lower edge, as wide as that takes. Measured where they lie in the picture: beside its middle a card lies lower
		// than its height alone says (win3, 2026-12-22: the last one cut off). When the widest lens isn't enough, with Drinking Buddy as the winner, the cards stay in and he goes higher
		void Fit(const RE::NiPoint3& a_from)
		{
			constexpr float kOver = 0.44f, kUnder = 0.90f, kBeside = 0.94f, kDegree = 3.14159265f / 180.0f;  // from the picture's middle, of its half height and half width
			const auto  d = g.head - a_from;
			const float flat = std::max(1.0f, std::sqrt(d.x * d.x + d.y * d.y));
			const auto  window = RE::BSGraphics::GetRendererData();
			const float shape = window && window->renderWindow[0].windowHeight > 0 ? static_cast<float>(window->renderWindow[0].windowWidth) / static_cast<float>(window->renderWindow[0].windowHeight) : 16.0f / 9.0f;
			const float most = std::tan(50.0f * kDegree) / shape, least = std::tan(20.0f * kDegree) / shape;  // half the picture's height, for 100 and 40 degrees across
			struct Spot { float x, y; };
			const auto seen = [&](const RE::NiPoint3& a_p, float a_pitch) {  // for a half height of 1
				const auto  v = a_p - a_from;
				const float ahead = (v.x * d.x + v.y * d.y) / flat, right = (v.x * d.y - v.y * d.x) / flat;
				const float deep = std::max(1.0f, ahead * std::cos(a_pitch) + v.z * std::sin(a_pitch));
				return Spot{ right / deep, (v.z * std::cos(a_pitch) - ahead * std::sin(a_pitch)) / deep };
			};
			const auto over = [&](float a_pitch) { return seen(g.head + RE::NiPoint3(0.0f, 0.0f, g.over), a_pitch).y / kOver; };
			const auto under = [&](float a_pitch) {
				float is = 0.0f;
				for (const auto& p : g.low) {
					is = std::max(is, -seen(p, a_pitch).y / kUnder);
				}
				return is;
			};
			const auto find = [&](auto a_higher) {
				float low = -1.3f, top = 0.3f;
				for (int i = 0; i < 24; ++i) {
					const float mid = 0.5f * (low + top);
					(a_higher(mid) ? low : top) = mid;
				}
				return 0.5f * (low + top);
			};
			float pitch = find([&](float a_p) { return over(a_p) > under(a_p); });
			float half = std::max(over(pitch), under(pitch));
			for (const auto& p : g.low) {
				half = std::max(half, std::abs(seen(p, pitch).x) / (shape * kBeside));
			}
			if (half > most) {
				half = most;
				pitch = find([&](float a_p) { return under(a_p) < most; });
			}
			g.wide = 2.0f * std::atan(std::max(half, least) * shape) / kDegree;
			g.at = a_from + RE::NiPoint3(d.x, d.y, flat * std::tan(pitch));
		}
	}

	bool To(RE::TESObjectREFR* a_table, RE::Actor* a_who, int a_place, float a_seconds)
	{
		const auto camera = RE::PlayerCamera::GetSingleton();
		if (!enabled || g_held != Held::kNo || !a_table || !a_who || !a_who->Get3D() || !camera) {
			return false;
		}
		const auto now = camera->currentState.get();
		const bool hers = now == camera->cameraStates[RE::CameraState::kFirstPerson].get() || now == camera->cameraStates[RE::CameraState::k3rdPerson].get() || now == camera->cameraStates[RE::CameraState::kFurniture].get();
		const bool ours = Try::base.on && now == camera->cameraStates[RE::CameraState::kFree].get();  // the one that stays behind her seat. Left out since that one came (build 5): a look at others was refused unless the one at new cards in the middle was still going on, found when Arli asked how often they happen (2026-12-22)
		if (!g.on && !hers && !ours) {
			REX::INFO("no look at {}: the camera is the game's own, state {}", a_who->GetDisplayFullName(), now ? static_cast<int>(now->id.get()) : -1);  // 1: after two minutes without a key the game goes round her by itself (cuts1, 2026-12-20)
			return false;
		}
		// robots are bigger than people and have their heads elsewhere: from further back, the hands in the picture too
		const auto race = a_who->race ? a_who->race->GetFormID() : 0;
		const bool protectron = race == 0x000DFB33, robot = protectron || race == 0x000D8417;
		const float back = !Try::robotsSit || !robot ? 0.0f : protectron ? 26.0f : 10.0f, lower = !Try::robotsSit || !robot ? 9.0f : protectron ? 14.0f : 18.0f;
		// over the table, a little to one side, about as high as his eyes: the chips and cards before him are in the picture
		const float side = Between(0.0f, 1.0f) < 0.5f ? -1.0f : 1.0f, across = Between(16.0f, 30.0f) * side, out = Between(8.0f, 20.0f) + back, up = Between(86.0f, 98.0f);
		const auto  table = a_table->GetPosition();
		const float turn = a_table->data.angle.z;
		const auto  spot = [&](float a_across, float a_out, float a_up) { return Places::ToWorld(table, turn, Places::FromSeat(a_place, a_across, Places::SeatRadius() + a_out, a_up)); };  // out: beyond the table's middle, seen from him
		g.who = Engine::HandleOf(a_who);
		g.from = spot(across, out, up);
		g.to = spot(across * 0.8f, out - 9.0f, up - 2.0f);
		g.lower = lower;
		g.at = Head(a_who) + RE::NiPoint3(0.0f, 0.0f, -lower);
		g.time = 0.0f;
		g.length = a_seconds;
		g.on = true;
		g.fits = false;
		g.wide = 0.0f;
		Engine::CameraTo(g.from, g.at);
		return true;
	}

	namespace
	{
		float Height()  // of the camera that stays over the point it looks at, before she turns it
		{
			const auto d = Try::base.from - Try::base.at;
			return std::asin(d.z / std::max(1.0f, d.Length()));
		}
	}

	bool On() { return g.on; }

	void Turn(float a_round, float a_up)
	{
		if (Try::turns && Try::base.on && !g.on && g_held == Held::kNo) {
			g_turned.round += a_round;
			g_turned.up += a_up;
			if (Try::smooth) {  // here: pulled back only in Stay(), the camera had gone a little past the limit by then, with every frame again (Arli, 2026-12-21)
				g_turned.up = std::clamp(g_turned.up, kLowest - Height(), kHighest - Height());
			}
		}
	}

	void Goes(float a_round, float a_up)
	{
		g_roundBy = a_round;
		g_upBy = a_up;
	}

	void End()
	{
		if (g.on) {
			g = {};
			if (!Try::base.on) {  // the camera that stays goes on from here; by way of her own eyes her body would be gone for it (hand1)
				Engine::CameraBack();
			}
		}
	}

	void Hold(Held a_what)
	{
		if (a_what != g_held) {
			g_held = a_what;
			if (a_what != Held::kNo) {
				End();
			}
		}
	}

	Held Holds() { return g_held; }

	void Forget()
	{
		g_held = Held::kNo;
		End();
		if (Try::base.on) {
			Engine::CameraBack();
		}
	}

	void Update(float a_seconds)
	{
		const float even = Try::even ? Even(a_seconds) : a_seconds;
		g_seconds = even;
		Turn(std::exchange(g_roundBy, 0.0f) * even, std::exchange(g_upBy, 0.0f) * even);
		if (Try::smooth) {
			constexpr float kPull = 24.0f;
			Draw(g_turned.roundNow, g_turned.roundGoes, g_turned.round, kPull, even);
			Draw(g_turned.upNow, g_turned.upGoes, g_turned.up, kPull, even);
		} else {
			const float follow = std::min(1.0f, a_seconds * 14.0f);
			g_turned.roundNow += (g_turned.round - g_turned.roundNow) * follow;
			g_turned.upNow += (g_turned.up - g_turned.upNow) * follow;
		}
		if (!g.on) {
			return;
		}
		const auto camera = RE::PlayerCamera::GetSingleton();
		if (!camera || (camera->currentState.get() != camera->cameraStates[RE::CameraState::kFree].get() && !Engine::CameraComes())) {  // something else has taken the view
			g = {};
			return;
		}
		g.time += a_seconds;
		if (g.time >= g.length) {
			End();
			return;
		}
		const float part = g.time / g.length;
		if (const auto who = Engine::AsActor(g.who); who && who->Get3D()) {
			const float follow = std::min(1.0f, a_seconds * 2.5f);  // follows him lazily
			if (g.fits) {
				g.head += (Head(who) - g.head) * follow;
			} else {
				g.at += (Head(who) + RE::NiPoint3(0.0f, 0.0f, -g.lower) - g.at) * follow;
			}
		}
		const auto from = g.from + (g.to - g.from) * part;
		if (g.fits) {
			Fit(from);
		}
		Engine::CameraTo(from, g.at, g.wide);
	}

	void Board(RE::TESObjectREFR* a_table, int a_place, float a_seconds)
	{
		if (!Try::director || g_held != Held::kNo || !Try::base.on || !a_table || a_place < 0) {
			return;
		}
		const auto spot = [&](float a_ahead, float a_up) { return Places::ToWorld(a_table->GetPosition(), a_table->data.angle.z, Places::FromSeat(a_place, 0.0f, a_ahead, a_up)); };
		const float middle = Places::SeatRadius() - 8.0f;
		g = {};
		g.from = spot(middle - 12.0f, 122.0f);
		g.to = spot(middle - 9.0f, 112.0f);
		g.at = spot(middle, 56.5f);
		g.length = a_seconds;
		g.on = true;
		Engine::CameraTo(g.from, g.at);
	}

	void Own(RE::TESObjectREFR* a_table, RE::Actor* a_me, int a_place, float a_seconds)
	{
		if (!Try::ownCut || g_held != Held::kNo || !Try::base.on || !a_table || !a_me || a_place < 0) {
			return;
		}
		const auto spot = [&](float a_right, float a_ahead, float a_up) { return Places::ToWorld(a_table->GetPosition(), a_table->data.angle.z, Places::FromSeat(a_place, a_right, a_ahead, a_up)); };
		g = {};
		g.from = spot(40.0f, Places::SeatRadius() + 12.0f, 110.0f);
		g.to = spot(36.0f, Places::SeatRadius() + 5.0f, 107.0f);
		g.at = spot(4.0f, 24.0f, 66.0f);
		g.length = a_seconds;
		g.on = true;
		Engine::CameraTo(g.from, g.at);
	}

	namespace
	{
		// Something small, a lamp on the table or hanging over it, a bottle, a box: no wall. The camera only keeps out of it, it doesn't come in front of it (lamp1, 2026-12-21: a lantern on the table
		// drew the camera right down onto the table). Lamps and ceiling fans over the table are never walls; roofs, floors and walls of the workshop are statics of 128 and more
		bool Small(const RE::TESObjectREFR* a_table, RE::TESObjectREFR* a_ref, const RE::NiPoint3& a_camera)
		{
			const auto base = a_ref->GetObjectReference();
			if (!base) {
				return false;
			}
			const auto& b = base->boundData;
			const RE::NiPoint3 low(b.boundMin.x, b.boundMin.y, b.boundMin.z), high(b.boundMax.x, b.boundMax.y, b.boundMax.z);
			const float scale = static_cast<float>(a_ref->refScale) * 0.01f;
			std::array  size{ (high.x - low.x) * scale, (high.y - low.y) * scale, (high.z - low.z) * scale };
			std::ranges::sort(size);
			if (size[2] <= 0.0f) {
				return false;  // no size known: counts
			}
			const auto middle = Places::ToWorld(a_ref->GetPosition(), a_ref->data.angle.z, (low + high) * (0.5f * scale));
			const auto off = middle - a_table->GetPosition();
			const bool fixed = base->Is(RE::ENUM_FORM_ID::kSTAT) || base->Is(RE::ENUM_FORM_ID::kSCOL) || base->Is(RE::ENUM_FORM_ID::kDOOR);
			const bool over = !fixed && off.x * off.x + off.y * off.y < 60.0f * 60.0f && size[2] < 160.0f;
			return (over || (size[1] < 80.0f && size[2] < 135.0f)) && (a_camera - middle).Length() > size[2] * 0.5f + 20.0f;
		}

		// How far a camera can go from what it looks at before a wall, a roof or a post is in between, 0 to 1. Five rays: the one to the camera, and to the corners of a small window there,
		// or it would look through a wall right beside it. People and the table with its chairs don't count: it always looked over them
		float Room(RE::TESObjectREFR* a_table, const RE::NiPoint3& a_at, const RE::NiPoint3& a_from)
		{
			const auto  cell = a_table->GetParentCell();
			const auto  way = a_from - a_at;
			const float far = way.Length();
			if (!cell || far < 1.0f) {
				return 1.0f;
			}
			const auto  dir = way * (1.0f / far);
			const float flat = std::max(0.01f, std::sqrt(dir.x * dir.x + dir.y * dir.y));
			const RE::NiPoint3 right{ dir.y / flat, -dir.x / flat, 0.0f }, up{ -dir.x * dir.z / flat, -dir.y * dir.z / flat, flat };
			constexpr float    kWide = 14.0f, kHigh = 9.0f, kBefore = 6.0f;
			float              free = far;
			for (int i = 0; i < 5; ++i) {
				const auto end = a_from + (i ? right * (i & 1 ? kWide : -kWide) + up * (i > 2 ? kHigh : -kHigh) : RE::NiPoint3{});
				auto       start = a_at;
				for (int again = 0; again < 12; ++again) {
					RE::bhkPickData pick;
					pick.castQuery.m_filterData.m_collisionFilterInfo = static_cast<std::uint32_t>(RE::COL_LAYER::kCamera);
					pick.SetStartEnd(start, end);
					const auto obj = cell->Pick(pick);
					if (!pick.HasHit()) {
						break;
					}
					const auto hit = start + (end - start) * pick.GetHitFraction();
					const auto ref = obj ? RE::TESObjectREFR::FindReferenceFor3D(obj) : nullptr;
					if (ref && (ref == a_table || ref->Is(RE::ENUM_FORM_ID::kACHR) || Small(a_table, ref, a_from))) {
						const auto on = end - hit;
						if (on.Length() < 8.0f) {
							break;
						}
						start = hit + on * (6.0f / on.Length());
						continue;
					}
					if (const float d = (hit - a_at).Length() - kBefore; d < free) {
						free = d;
						g_inWay = ref ? ref->GetFormID() : 0;
					}
					break;
				}
			}
			return std::max(free / far, 0.2f);
		}
	}

	bool Winner(RE::TESObjectREFR* a_table, RE::Actor* a_who, int a_place, int a_front, float a_seconds)
	{
		if (g.on && g.fits && g.who.get().get() == a_who) {  // another pot for the same one
			g.length = g.time + a_seconds;
			return true;
		}
		if (!To(a_table, a_who, a_place, a_seconds)) {
			return false;
		}
		// over the far side of the table, between two of those who sit there, higher than their heads
		const auto  spot = [&](float a_right, float a_ahead, float a_up) { return Places::ToWorld(a_table->GetPosition(), a_table->data.angle.z, Places::FromSeat(a_place, a_right, a_ahead, a_up)); };
		const float middle = Places::SeatRadius();
		const auto  front = Places::ToWorld(a_table->GetPosition(), a_table->data.angle.z, Places::FromSeat(std::max(a_front, 0), 0.0f, 0.0f, 0.0f));
		const float more = (spot(-winner.right, middle + winner.back, 0.0f) - front).Length() - (spot(winner.right, middle + winner.back, 0.0f) - front).Length();
		float       side = std::abs(more) > 1.0f ? (more > 0.0f ? 1.0f : -1.0f) : Between(0.0f, 1.0f) < 0.5f ? -1.0f : 1.0f;
		for (int i = 0; i < Poker::kSeats; ++i) {  // Drinking Buddy's barrel fills half the picture when he sits right beside it (strong2, 2026-12-22)
			const auto big = Session::At(i);
			if (big && big != a_who && Guests::Over(big) > 0.0f) {
				const auto away = [&](float a_side) { return (spot(winner.right * a_side, middle + winner.back, big->GetPosition().z - a_table->GetPosition().z) - big->GetPosition()).Length(); };
				side = away(-side) > away(side) + 5.0f ? -side : side;
			}
		}
		g.from = spot(winner.right * side, middle + winner.back, winner.up);
		g.to = spot((winner.right - 5.0f) * side, middle + winner.back - 6.0f, winner.up - 3.0f);
		g.head = Head(a_who);
		g.over = std::max(Try::robotsSit && a_who->race && a_who->race->GetFormID() == 0x000DFB33 ? 20.0f : 13.0f, Guests::Over(a_who));
		for (int i = 0; i < 4; ++i) {  // TableTop::BoardAt, with the cards' own size
			g.low[i] = Places::ToWorld(a_table->GetPosition(), a_table->data.angle.z, Places::ToWorld({ 0.0f, 0.0f, 56.5f }, Places::Of(std::max(a_front, 0)).heading, { i & 1 ? 15.2f : -15.2f, i & 2 ? -3.6f : -12.4f, 0.0f }));
		}
		if (Try::room) {
			const float free = std::min(Room(a_table, g.head, g.from), Room(a_table, g.head, g.to));
			g.from = g.head + (g.from - g.head) * free;
			g.to = g.head + (g.to - g.head) * free;
		}
		g.fits = true;
		Fit(g.from);
		Engine::CameraTo(g.from, g.at, g.wide);
		return true;
	}

	bool Stays() { return Try::base.on && !g.on && !Engine::CameraComes(); }

	void Stay(RE::TESObjectREFR* a_table, int a_place)
	{
		if (!Try::base.on || g.on || !a_table || a_place < 0) {
			return;
		}
		const auto spot = [&](const RE::NiPoint3& a_p) { return Places::ToWorld(a_table->GetPosition(), a_table->data.angle.z, Places::FromSeat(a_place, a_p.x, a_p.y, a_p.z)); };
		if (g_held == Held::kCards) {  // straight before them; the hand that lies there is inside the 15 that are not drawn (close2, look3, 2026-12-20)
			const float side = Try::asLie ? 0.1f : -1.7f;  // before the middle of the pair
			const float with = Session::CardsHeldAt() - 0.14f;  // where the cards are held, there it goes: .14 is a man's body, for which 16.3 was found; a woman's is .75 further back, and her forefinger came inside the 15 (look12f, 2026-12-25)
			Engine::CameraTo(spot({ side, 16.3f + with, 59.5f }), spot({ side, 35.5f + with, 60.1f }), 44.0f);  // not lower: the table nearer than 15 isn't drawn either: 2.94 above the wood is the least, or the ground is seen along the lower edge (at 59.4 six pixels of it, wide1, 2026-12-21)
			return;
		}
		if (g_held == Held::kBoard) {
			const float middle = Places::SeatRadius() - 8.0f;  // as Board()
			const auto  what = spot({ 0.0f, middle, 56.5f });
			auto        there = spot({ 0.0f, middle - 9.0f, 112.0f });
			if (Try::room) {  // a lamp that hangs low over the table
				const float now = Room(a_table, what, there);
				if (now < g_lowest) {
					g_lowest = now;
					g_lowestBy = g_inWay;
				}
				there = what + (there - what) * std::max(now, 0.45f);
			}
			Engine::CameraTo(there, what);
			return;
		}
		auto from = Try::base.from;
		auto at = Try::base.at;
		auto goal = from, goalAt = at;  // where she has turned it to; it is on its way there
		if (Try::turns) {  // higher or lower round the point it looks at, as far away as before; then both round the table's middle (Arli, 2026-12-20: "with the center of the table being the axis")
			const auto  d = Try::base.from - Try::base.at;
			const float far = d.Length(), up = Height();
			g_turned.up = std::clamp(g_turned.up, kLowest - up, kHighest - up);
			const float round = std::atan2(d.x, -d.y);
			const auto  turned = [&](float a_round, float a_up, RE::NiPoint3& a_from, RE::NiPoint3& a_at) {
				const float high = up + a_up;
				const auto  back = Try::base.at + RE::NiPoint3(std::sin(round) * std::cos(high), -std::cos(round) * std::cos(high), std::sin(high)) * far;
				const RE::NiPoint3 middle{ 0.0f, Places::SeatRadius(), 0.0f };
				const float        s = std::sin(a_round), c = std::cos(a_round);
				const auto         turn = [&](const RE::NiPoint3& a_p) { const auto r = a_p - middle; return middle + RE::NiPoint3(r.x * c - r.y * s, r.x * s + r.y * c, r.z); };
				a_from = turn(back);
				a_at = turn(Try::base.at);
			};
			turned(g_turned.roundNow, g_turned.upNow, from, at);
			turned(g_turned.round, g_turned.up, goal, goalAt);
		}
		auto       there = spot(from);
		const auto what = spot(at);
		float      wide = Try::base.fov;
		if (Try::room) {  // nearer when something is in the way, as the game's own view from outside does; and it sees wider then, or half the table would be gone
			const double began = Platform::NowSeconds();
			const float  now = Try::smooth && Try::turns ? Room(a_table, spot(goalAt), spot(goal)) : Room(a_table, what, there);  // where it will be: it draws nearer on the way there, not when it is behind the beam
			if (now < g_lowest) {
				g_lowest = now;
				g_lowestBy = g_inWay;
			}
			Try::roomCost = static_cast<float>((Platform::NowSeconds() - began) * 1000.0);
			const bool  fresh = Platform::NowSeconds() - g_roomAt > 0.5;
			g_roomAt = Platform::NowSeconds();
			if (fresh) {
				g_room = now;
				g_roomGoes = 0.0f;
				REX::INFO("room for the camera: {:.2f} of the way{}", now, now < 1.0f ? std::format(", {:08X} is in the way", g_inWay) : "");
			}
			if (Try::smooth) {
				Draw(g_room, g_roomGoes, now, now < g_room ? 14.0f : 4.0f, g_seconds);
				g_room = std::clamp(g_room, 0.2f, 1.0f);
			} else {
				g_room += (now - g_room) * std::min(1.0f, g_seconds * (now < g_room ? 20.0f : 3.0f));
			}
			if (g_room < 0.99f) {
				there = what + (there - what) * g_room;
				const float own = Try::base.fov > 0.0f ? Try::base.fov : Engine::CameraWidth();
				constexpr float kRad = 3.14159265f / 180.0f;
				wide = std::min(100.0f, 2.0f * std::atan(std::tan(own * 0.5f * kRad) * std::pow(1.0f / g_room, Try::widens)) / kRad);
			}
		}
		Engine::CameraTo(there, what, wide);
		if (Try::trace) {
			const auto camera = RE::PlayerCamera::GetSingleton();
			const auto root = camera ? camera->cameraRoot.get() : nullptr;
			const auto seen = root ? root->world.translate - a_table->GetPosition() : RE::NiPoint3{};  // of the last frame
			const auto set = there - a_table->GetPosition();
			const auto pictures = RE::BSGraphics::State::GetSingleton();
			const auto controls = RE::PlayerControls::GetSingleton();
			REX::INFO("TURN {:.5f} {:.5f} {:.5f} {:.5f} {:.5f} {:.4f} {:.3f} {:.3f} {:.3f} {:.3f} {:.3f} {:.3f} {:.2f} {} {:.3f} {:.3f} {:.3f} {:.5f} {:.5f} {:.3f} {:.3f}", g_seconds, g_turned.round, g_turned.up, g_turned.roundNow, g_turned.upNow, g_room, set.x, set.y, set.z, seen.x, seen.y, seen.z, wide,
				pictures ? pictures->frameCount : 0, Platform::NowSeconds() * 1000.0, Try::cost.load(), Try::roomCost.load(), Try::besides.load(), Try::besidesUp.load(), controls ? controls->data.lookInputVec.x : 0.0f, controls ? controls->data.lookInputVec.y : 0.0f);  // the cost: of the picture before
		}
	}

	std::pair<float, std::uint32_t> Lowest()
	{
		return { std::exchange(g_lowest, 1.0f), std::exchange(g_lowestBy, 0u) };
	}
}
