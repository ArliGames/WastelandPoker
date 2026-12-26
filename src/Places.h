#pragma once

#include "poker/Game.h"

#include <array>

// The places at the table as data (docs\DESIGN.md, Strong and robots): where, which way, and what kind of body can use it. Nothing may assume that all six sit or
// that they are people. tools\esp\make_esp.py has the same numbers for the seats.
namespace Places
{
	inline std::atomic<float> seatRadius{ 70.0f };  // how far the seats are from the table's middle; another one only for the experiment with larger tables (Try.h)
	inline float              SeatRadius() { return seatRadius; }

	struct Place
	{
		RE::NiPoint3 at;       // from the table's middle, on the floor
		float        heading;  // which way its sitter looks, clockwise from +y, as the game counts
	};

	inline Place Of(int a_seat)
	{
		const float a = 1.04719755f * static_cast<float>(a_seat);
		return { { -std::sin(a) * SeatRadius(), -std::cos(a) * SeatRadius(), 0.0f }, a };
	}

	// seen from a seat: to the right of its sitter, ahead of him (SeatRadius() is the table's middle), up from the floor; in the table's own space
	inline RE::NiPoint3 FromSeat(int a_seat, float a_right, float a_ahead, float a_up)
	{
		const auto p = Of(a_seat);
		return { p.at.x + std::cos(p.heading) * a_right + std::sin(p.heading) * a_ahead, p.at.y - std::sin(p.heading) * a_right + std::cos(p.heading) * a_ahead, a_up };
	}

	// from the table's own space into the world's
	inline RE::NiPoint3 ToWorld(const RE::NiPoint3& a_tableAt, float a_tableHeading, const RE::NiPoint3& a_point)
	{
		const float s = std::sin(a_tableHeading), c = std::cos(a_tableHeading);
		return { a_tableAt.x + a_point.x * c + a_point.y * s, a_tableAt.y - a_point.x * s + a_point.y * c, a_tableAt.z + a_point.z };
	}
}
