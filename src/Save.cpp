#include "Save.h"

#include "Play.h"
#include "Evenings.h"
#include "Guests.h"
#include "Session.h"
#include "Settings.h"
#include "Try.h"

#include <ranges>

namespace Save
{
	namespace
	{
		constexpr std::uint32_t kID = 'WPKR', kGame = 'GAME', kShares = 'WINS', kBacks = 'BACK', kCash = 'CASH', kVersion = 1;

		struct Table  // Session::Kept as it was when this record was made; what came later has records of its own
		{
			Poker::Snapshot              state;
			std::array<std::uint32_t, 6> who{};
			std::uint32_t                table{ 0 };
			std::int32_t                 player{ -1 };
		};
		struct Record
		{
			Play::Kept    play;
			std::int32_t  playing{ 0 };
			Table         session;
			std::uint32_t settings{ 0 };
		};
		static_assert(sizeof(Poker::Backs) == 32);
		static_assert(std::is_trivially_copyable_v<Poker::Backs> && std::is_trivially_copyable_v<Record> && std::is_trivially_copyable_v<Play::Share>);
		static_assert(sizeof(Record) == 136);  // builds 4 to 12 wrote it like this: every save has it

		struct Cash  // build 23: whether the game is a cash game, who sat down when it began, who has left it
		{
			std::int32_t                  on{ 0 };
			std::int32_t                  first{ 0 };
			std::int32_t                  count{ 0 };
			std::array<std::uint32_t, 40> gone{};
		};
		static_assert(std::is_trivially_copyable_v<Cash>);

		Record                      g_read;
		std::optional<Cash>         g_cash;  // saves of build 22 and before don't have it
		std::optional<Poker::Backs> g_backs;  // who bought back in, who sits out; saves of build 18 and before don't have it
		std::vector<Play::Share> g_shares;

		void OnSave(const F4SE::SerializationInterface* a_file)
		{
			Record r;
			std::memset(static_cast<void*>(&r), 0, sizeof(r));
			r.play = Play::Keep();
			r.settings = Settings::Saved();
			r.playing = r.play.stake > 0 && Session::On() && Session::PlayerPlace() >= 0 ? 1 : 0;
			const auto kept = r.playing ? Session::Keep() : Session::Kept{};
			r.session = { kept.state, kept.who, kept.table, kept.player };
			const bool ok = a_file->WriteRecord(kGame, kVersion, &r, sizeof(r));
			REX::INFO("co-save: {} (stake {}, hand {}){}", r.playing ? "a game" : "no game", r.play.stake, r.session.state.hand, ok ? "" : " NOT WRITTEN");
			if (r.playing && !a_file->WriteRecord(kBacks, kVersion, &kept.backs, sizeof(kept.backs))) {
				REX::ERROR("co-save: who buys back in is NOT WRITTEN");
			}
			if (r.playing) {
				Cash c;
				c.on = kept.cash ? 1 : 0;
				c.first = kept.first;
				for (const auto id : kept.gone | std::views::reverse) {  // the last ones, if there were ever more
					if (c.count < static_cast<std::int32_t>(c.gone.size())) {
						c.gone[c.count++] = id;
					}
				}
				if (!a_file->WriteRecord(kCash, kVersion, &c, sizeof(c))) {
					REX::ERROR("co-save: the cash game is NOT WRITTEN");
				}
			}
			const auto shares = Play::Shares();
			if (!shares.empty() && !a_file->WriteRecord(kShares, kVersion, shares.data(), static_cast<std::uint32_t>(shares.size() * sizeof(Play::Share)))) {
				REX::ERROR("co-save: what she has won lately is NOT WRITTEN");
			}
		}

		void OnLoad(const F4SE::SerializationInterface* a_file)
		{
			std::uint32_t type = 0, version = 0, length = 0;
			while (a_file->GetNextRecordInfo(type, version, length)) {
				if (type == kShares && version == kVersion && length % sizeof(Play::Share) == 0 && length < 100000) {
					g_shares.resize(length / sizeof(Play::Share));
					if (a_file->ReadRecordData(g_shares.data(), length) != length) {
						g_shares.clear();
					}
				}
				if (type == kCash && version == kVersion && length == sizeof(Cash)) {
					Cash c;
					if (a_file->ReadRecordData(&c, sizeof(c)) == sizeof(c)) {
						for (std::int32_t i = 0; i < std::min(c.count, static_cast<std::int32_t>(c.gone.size())); ++i) {
							const auto id = c.gone[i] ? a_file->ResolveFormID(c.gone[i]) : std::optional<std::uint32_t>{};
							c.gone[i] = id ? *id : 0u;
						}
						g_cash = c;
					}
				}
				if (type == kBacks && version == kVersion && length == sizeof(Poker::Backs)) {
					Poker::Backs b;
					if (a_file->ReadRecordData(&b, sizeof(b)) == sizeof(b)) {
						g_backs = b;
					}
				}
				if (type == kGame && version == kVersion && length == sizeof(Record)) {
					Record r;
					if (a_file->ReadRecordData(&r, sizeof(r)) == sizeof(r)) {
						const auto now = [&](std::uint32_t a_id) {
							const auto id = a_id ? a_file->ResolveFormID(a_id) : std::optional<std::uint32_t>{};
							return id ? *id : 0u;
						};
						r.session.table = now(r.session.table);
						for (auto& who : r.session.who) {
							who = now(who);
						}
						g_read = r;
						Settings::Restore(r.settings);
						REX::INFO("co-save: {} read (stake {}, hand {})", r.playing ? "a game" : "no game", r.play.stake, r.session.state.hand);
					}
				}
			}
		}

		void OnRevert(const F4SE::SerializationInterface*)  // before every load and new game
		{
			g_read = {};
			g_backs.reset();
			g_cash.reset();
			g_shares.clear();
			Session::Forget();
			Play::Forget();
			Guests::Forget();
			Evenings::Forget();
			Settings::Restore(0);
		}
	}

	void Register()
	{
		if (const auto file = F4SE::GetSerializationInterface()) {
			file->SetUniqueID(kID);
			file->SetSaveCallback(OnSave);
			file->SetLoadCallback(OnLoad);
			file->SetRevertCallback(OnRevert);
		} else {
			REX::ERROR("F4SE can't keep anything with the saves; a game that is being played is lost by a load");
		}
	}

	void Ready()
	{
		Session::Kept kept{ g_read.session.state, g_read.session.who, g_read.session.table, g_read.session.player, g_backs.value_or(Poker::Backs{}) };
		if (g_cash) {
			kept.cash = g_cash->on != 0;
			kept.first = g_cash->first;
			for (std::int32_t i = 0; i < std::min(g_cash->count, static_cast<std::int32_t>(g_cash->gone.size())); ++i) {
				if (g_cash->gone[i]) {
					kept.gone.push_back(g_cash->gone[i]);
				}
			}
		}
		for (int i = 0; !g_backs && Try::buyBack && i < Poker::kSeats; ++i) {  // from before: whoever still has caps may buy back in as in a new game, whoever was out stays out
			kept.backs.left[i] = kept.state.in[i] && i != kept.player ? 1 : 0;
		}
		Play::Loaded(g_read.play, g_shares, g_read.playing ? &kept : nullptr);
	}
}
