#include "HandTrace.h"
#include "TestMode.h"
#include "People.h"
#include "Try.h"

#include "Cuts.h"
#include "Voices.h"
#include "Engine.h"
#include "Evenings.h"
#include "Forms.h"
#include "Glow.h"
#include "Guests.h"
#include "Mutants.h"
#include "Places.h"
#include "Platform.h"
#include "Play.h"
#include "Session.h"
#include "Settings.h"
#include "Sounds.h"
#include "Strip.h"
#include "Texts.h"
#include "Workshop.h"

#include <atomic>
#include <condition_variable>
#include <filesystem>
#include <fstream>
#include <mutex>
#include <sstream>
#include <thread>

namespace TestMode
{
	namespace
	{
		std::string       g_dir;  // where pictures go
		std::atomic<bool> g_data{ false };

		// runs something in the game's own time (F4SE's task queue) and waits for it; false if the game didn't get to it
		template <class F>
		bool InGame(F a_what, double a_seconds = 30.0)
		{
			struct Shared
			{
				std::mutex              lock;
				std::condition_variable done;
				bool                    ran{ false };
			};
			const auto shared = std::make_shared<Shared>();
			const auto task = F4SE::GetTaskInterface();
			if (!task) {
				return false;
			}
			task->AddTask([shared, a_what]() {
				a_what();
				{
					const std::scoped_lock l{ shared->lock };
					shared->ran = true;
				}
				shared->done.notify_all();
			});
			std::unique_lock l{ shared->lock };
			return shared->done.wait_for(l, std::chrono::duration<double>(a_seconds), [&] { return shared->ran; });
		}

		bool MenuOpen(const char* a_name)
		{
			const auto ui = RE::UI::GetSingleton();
			return ui && ui->GetMenuOpen(a_name);
		}

		// does this game write its saves into a folder of the tests now, as the game itself says it
		bool SavesApart(const std::string& a_folder)
		{
			auto where = std::make_shared<std::array<char, 1024>>();
			const bool asked = InGame([where]() { RE::BGSSaveLoadManager::GetSingleton()->GetSaveDirectoryPath(where->data()); });
			const std::string path = where->data();
			REX::INFO("TEST saves go to \"{}\"", path);
			return asked && a_folder.contains("testsaves") && path.contains("testsaves");
		}

		bool Ready()
		{
			const auto player = RE::PlayerCharacter::GetSingleton();
			return player && player->GetParentCell() && player->Get3D() && !MenuOpen("LoadingMenu") && !MenuOpen("MainMenu");
		}

		void LogState()
		{
			const auto player = RE::PlayerCharacter::GetSingleton();
			const auto cell = player ? player->GetParentCell() : nullptr;
			const auto calendar = RE::Calendar::GetSingleton();
			const auto p = player ? player->GetPosition() : RE::NiPoint3{};
			std::string open;
			for (const auto name : { "MainMenu", "LoadingMenu", "HUDMenu", "Console", "PauseMenu", "PipboyMenu", "DialogueMenu", "MessageBoxMenu", "WorkshopMenu", "FaderMenu" }) {
				if (MenuOpen(name)) {
					open += std::string(open.empty() ? "" : ", ") + name;
				}
			}
			const auto data = RE::TESDataHandler::GetSingleton();
			const auto esp = data ? data->LookupForm(0x800, "WastelandPoker.esp") : nullptr;
			REX::INFO("TEST the ESP is {}", esp ? std::format("loaded, WP_Version is {:08X}", esp->GetFormID()) : "NOT loaded"s);
			const auto main = RE::Main::GetSingleton();
			const auto camera = RE::PlayerCamera::GetSingleton();
			REX::INFO("TEST time: freeze {}, in menu mode {}, game paused {}, camera state {}", main && main->freezeTime, main && main->inMenuMode, RE::UI::GetSingleton()->menuMode, camera && camera->currentState ? static_cast<int>(camera->currentState->id.underlying()) : -1);
			REX::INFO("TEST state: cell {:08X} {}, at {:.0f} {:.0f} {:.0f}, hour {:.2f}, 3D {}, in front {}, open: {}", cell ? cell->GetFormID() : 0, cell ? cell->GetFormEditorID() : "none", p.x, p.y, p.z,
				calendar && calendar->gameHour ? calendar->gameHour->value : -1.0f, player && player->Get3D() ? "yes" : "no", Platform::GameHasFocus() ? "yes" : "no", open.empty() ? "none" : open);
		}

		RE::ObjectRefHandle              g_placed;  // steps use, place
		RE::ObjectRefHandle              g_table, g_other;  // and the table before the last one placed (step tables)

		// state drawn: every card of the table that is not switched off, where it is, and what the camera takes in
		void LogDrawn()
		{
		const auto table = g_table.get();
		const auto root = table ? table->Get3D() : nullptr;
		const auto camera = RE::Main::WorldRootCamera();
		if (!root || !camera) {
			return;
		}
		const auto& f = camera->viewFrustum;
		REX::INFO("TEST camera at {:.2f} {:.2f} {:.2f}, near {:.2f} (least {:.2f}) far {:.0f}; table at {:.2f} {:.2f} {:.2f}", camera->world.translate.x, camera->world.translate.y, camera->world.translate.z, (&f.left)[4], camera->minNearPlaneDist, (&f.left)[5],
			root->world.translate.x, root->world.translate.y, root->world.translate.z);
		for (int i = 0; i < 52; ++i) {
			const auto card = root->GetObjectByName(std::format("WP_Card{:02}", i).c_str());
			if (!card || card->GetAppCulled()) {
				continue;
			}
			float      x = 0, y = 0, z = 0;
			const bool on = camera->WorldPtToScreenPt3(card->world.translate, x, y, z, 1e-5f);
			const auto by = card->world.translate - camera->world.translate;
			const auto shader = card->IsGeometry() ? static_cast<RE::BSShaderProperty*>(card->IsGeometry()->properties[1].get()) : nullptr;
			REX::INFO("TEST card {} at {:.2f} {:.2f} {:.2f}, bound {:.2f} {:.2f} {:.2f} r {:.2f}, {:.2f} from the camera, on the screen {} {:.3f} {:.3f} {:.3f}, in its view {}, flags {:X}, fade {:.2f}, shader {:X} alpha {:.2f}", i,
				card->world.translate.x, card->world.translate.y, card->world.translate.z, card->worldBound.center.x, card->worldBound.center.y, card->worldBound.center.z, card->worldBound.fRadius, by.Length(), on, x, y, z,
				RE::NiCamera::BoundInFrustum(card->worldBound, camera), card->GetFlags(), card->fadeAmount, shader ? shader->flags.underlying() : 0, shader ? shader->alpha : -1.0f);
		}
		}

		RE::ObjectRefHandle g_ours;  // what the step ours placed
		std::array<RE::ObjectRefHandle, 6> g_chairs;  // and the step chairs
		std::vector<RE::ObjectRefHandle> g_people;
		std::vector<std::uint32_t> g_ids;  // of the table and the people, over a load

		RE::Actor* Person(std::size_t a_index)
		{
			const auto ref = a_index < g_people.size() ? g_people[a_index].get() : nullptr;
			return ref ? ref->As<RE::Actor>() : nullptr;
		}

		// the ground at a point, seen from 150 above a_from's height; false if there is none
		bool Ground(RE::TESObjectCELL* a_cell, RE::NiPoint3& a_point)
		{
			RE::bhkPickData pick;
			pick.castQuery.m_filterData.m_collisionFilterInfo = 30;  // what a walking person bumps into
			const auto from = a_point + RE::NiPoint3{ 0.0f, 0.0f, 150.0f };
			const auto to = a_point - RE::NiPoint3{ 0.0f, 0.0f, 300.0f };
			pick.SetStartEnd(from, to);
			a_cell->Pick(pick);
			if (!pick.HasHit()) {
				return false;
			}
			a_point.z = from.z + (to.z - from.z) * pick.GetHitFraction();
			return true;
		}

		// how uneven the ground is under a table there, and the height it should stand at (the highest point); 1000 = no place for one
		float Uneven(RE::TESObjectCELL* a_cell, RE::NiPoint3& a_at)
		{
			float low = 1e9f, high = -1e9f;
			for (int i = 0; i < 17; ++i) {
				const float a = 0.785398f * static_cast<float>(i), r = i == 16 ? 0.0f : i < 8 ? 95.0f : 190.0f;
				auto        p = a_at + RE::NiPoint3{ std::sin(a) * r, std::cos(a) * r, 0.0f };
				if (!Ground(a_cell, p)) {
					return 1000.0f;
				}
				low = std::min(low, p.z);
				high = std::max(high, p.z);
			}
			a_at.z = high;
			RE::bhkPickData up;  // not under a roof: it is dark there and the camera has no room
			up.castQuery.m_filterData.m_collisionFilterInfo = 30;
			up.SetStartEnd(a_at + RE::NiPoint3{ 0.0f, 0.0f, 150.0f }, a_at + RE::NiPoint3{ 0.0f, 0.0f, 1500.0f });
			a_cell->Pick(up);
			return up.HasHit() ? 1000.0f : high - low;
		}

		// a_flat: the flattest spot between 300 and 1500 units from her; else a_right and a_ahead of her, on the ground
		void PlaceTable(bool a_flat, float a_right, float a_ahead, float a_turn)
		{
			const auto player = RE::PlayerCharacter::GetSingleton();
			const auto cell = player->GetParentCell();
			const int  size = Try::table;
			const auto base = Forms::Find<RE::TESBoundObject>(size == 4 ? Forms::kCasinoTable : size == 3 ? Forms::kVaultTable : size == 2 ? Forms::kLargerTable : size == 1 ? Forms::kLargeTable : Forms::kTable);
			Places::seatRadius = size == 2 ? 94.0f : size == 1 ? 82.0f : 70.0f;
			const auto me = player->GetPosition();
			auto       at = me;
			float      h = player->data.angle.z, uneven = 1000.0f;
			if (a_flat) {
				h = 0.0f;
				for (int i = 0; i < 600; ++i) {
					const float r = 300.0f + 2.0f * static_cast<float>(i), a = 2.39996f * static_cast<float>(i);
					auto        p = me + RE::NiPoint3{ std::sin(a) * r, std::cos(a) * r, 0.0f };
					if (const float u = Uneven(cell, p) + r * 0.002f; u < uneven) {
						uneven = u;
						at = p;
					}
				}
			} else {
				at.x += std::sin(h) * a_ahead + std::cos(h) * a_right;
				at.y += std::cos(h) * a_ahead - std::sin(h) * a_right;
				uneven = Uneven(cell, at);
			}
			const auto ref = Engine::Place(base, at, h + a_turn * 0.0174533f);
			g_other = g_table;
			g_table = Engine::HandleOf(ref);
			REX::INFO("TEST table {:08X} (base {}) at {:.0f} {:.0f} {:.0f}, from her {:.0f} {:.0f} {:.0f}, ground uneven by {:.0f}", ref ? ref->GetFormID() : 0, base ? "found" : "NOT FOUND", at.x, at.y, at.z,
				at.x - me.x, at.y - me.y, at.z - me.z, uneven);
		}

		// a_sex: 0 men only, 1 women only, -1 as they come; 10, 11: ghouls only
		void PlacePeople(int a_count, std::uint32_t a_form, int a_sex)
		{
			const auto table = g_table.get();
			const auto base = RE::TESForm::GetFormByID(a_form);
			const auto what = base ? base->As<RE::TESBoundObject>() : nullptr;
			if (!table || !what) {
				REX::WARN("TEST no people: table {}, base {:08X} {}", table ? "there" : "missing", a_form, what ? "found" : "missing");
				return;
			}
			const int first = static_cast<int>(g_people.size());
			for (int i = 0; i < a_count; ++i) {
				const float a = 6.2831853f * (static_cast<float>(i + first) + 0.5f) / static_cast<float>(std::max(6, a_count));
				const auto  at = table->GetPosition() + RE::NiPoint3{ std::sin(a) * 230.0f, std::cos(a) * 230.0f, 20.0f };
				auto        ref = Engine::Place(what, at, a + 3.14159f);
				for (int tries = 0; a_sex >= 0 && ref && tries < (a_sex >= 10 ? 400 : 40); ++tries) {
					const auto npc = ref->GetObjectReference() ? ref->GetObjectReference()->As<RE::TESNPC>() : nullptr;
					if (const auto who = ref->As<RE::Actor>(); !npc || (static_cast<int>(npc->GetSex()) == a_sex % 10 && (a_sex < 10 || (who && who->race && who->race->GetFormID() == 0x000EAFB6)))) {
						break;
					}
					ref->Disable();
					ref->SetDelete(true);
					ref = Engine::Place(what, at, a + 3.14159f);
				}
				g_people.push_back(Engine::HandleOf(ref));
			}
			REX::INFO("TEST people: {}", g_people.size());
		}

		int LogPeople(bool a_log)
		{
			int        sitting = 0;
			const auto table = g_table.get();
			for (std::size_t i = 0; i < g_people.size(); ++i) {
				const auto actor = Person(i);
				if (!actor) {
					continue;
				}
				const auto in = Engine::FurnitureOf(actor);
				const auto state = Engine::Sitting(actor);
				sitting += table && in == table.get() && state == RE::SIT_SLEEP_STATE::kIsSitting;
				if (a_log) {
					const auto p = table ? actor->GetPosition() - table->GetPosition() : RE::NiPoint3{};
					const auto high = actor->currentProcess ? actor->currentProcess->middleHigh : nullptr;
					const auto package = actor->currentProcess ? actor->currentProcess->currentPackage.package : nullptr;
					REX::INFO("TEST person {} {:08X} {}: sit state {}, {} place {}, from the table {:.0f} {:.0f} {:.0f}, package {:08X}, idle {:08X}", i, actor->GetFormID(), actor->GetDisplayFullName(), static_cast<int>(state),
						in ? in == table.get() ? "our table" : "something else" : "nothing", Engine::MarkerOf(actor), p.x, p.y, p.z, package ? package->GetFormID() : 0, high && high->currentIdle ? high->currentIdle->GetFormID() : 0);
				}
			}
			return sitting;
		}

		// what the quest slots have given a person: the orders that come with them
		void LogOrders(RE::Actor* a_actor)
		{
			const auto extra = a_actor && a_actor->extraList ? a_actor->extraList->GetByType<RE::ExtraAliasInstanceArray>() : nullptr;
			if (!extra) {
				REX::INFO("TEST orders: none");
				return;
			}
			for (const auto& in : extra->aliasArray) {
				std::string list;
				if (in.instancedPackages) {
					for (const auto package : *in.instancedPackages) {
						list += package ? std::format(" {:08X} (procedure {}, data {}, owner {:08X}, flags {:X})", package->GetFormID(), static_cast<int>(package->procedureType.underlying()), package->packData ? "yes" : "no",
							package->ownerQuest ? package->ownerQuest->GetFormID() : 0, static_cast<std::uint32_t>(package->data.packFlags)) : " null";
					}
				}
				REX::INFO("TEST orders from quest {:08X}: {}", in.quest ? in.quest->GetFormID() : 0, in.instancedPackages ? list : "no list");
			}
		}

		// why an order isn't taken: the game's own two questions, asked of each order by itself
		void WhyNot(RE::Actor* a_actor)
		{
			using Valid = bool (*)(RE::TESPackage*, RE::Actor*);
			static const REL::Relocation<Valid> valid{ REL::ID(2211747) };
			const auto extra = a_actor && a_actor->extraList ? a_actor->extraList->GetByType<RE::ExtraAliasInstanceArray>() : nullptr;
			const auto chosen = a_actor ? a_actor->CheckForCurrentAliasPackage() : nullptr;
			const auto now = a_actor && a_actor->currentProcess ? a_actor->currentProcess->currentPackage.package : nullptr;
			std::string list;
			if (extra) {
				for (const auto& in : extra->aliasArray) {
					if (in.instancedPackages) {
						for (const auto package : *in.instancedPackages) {
							if (package) {
								const auto b = reinterpret_cast<const std::uint8_t*>(&package->packSched);
								list += std::format(" {:08X} valid {} schedule", package->GetFormID(), valid(package, a_actor));
								for (int i = 0; i < 12; ++i) {
									list += std::format(" {:02X}", b[i]);
								}
								list += std::format(" conditions {}", package->packConditions.head ? "yes" : "no");
							}
						}
					}
				}
			}
			REX::INFO("TEST why {:08X}: would take {:08X}, has {:08X}, life {}, orders{}", a_actor ? a_actor->GetFormID() : 0, chosen ? chosen->GetFormID() : 0, now ? now->GetFormID() : 0,
				a_actor ? static_cast<int>(a_actor->lifeState) : -1, list);
		}

		// is the table solid? Rays straight down onto it, 18 units apart, and the height each one stops at (from the floor the table stands on; "." = not on the table)
		void LogSolid()
		{
			const auto table = g_table.get();
			const auto cell = table ? table->GetParentCell() : nullptr;
			if (!cell) {
				return;
			}
			for (int y = 5; y >= -5; --y) {
				std::string line;
				for (int x = -5; x <= 5; ++x) {
					const auto      at = Places::ToWorld(table->GetPosition(), table->data.angle.z, { x * 18.0f, y * 18.0f, 0.0f });
					RE::bhkPickData pick;
					pick.castQuery.m_filterData.m_collisionFilterInfo = 30;  // what a walking person bumps into
					pick.SetStartEnd(at + RE::NiPoint3{ 0.0f, 0.0f, 120.0f }, at - RE::NiPoint3{ 0.0f, 0.0f, 40.0f });
					const auto obj = cell->Pick(pick);
					const auto ref = obj ? RE::TESObjectREFR::FindReferenceFor3D(obj) : nullptr;
					line += !pick.HasHit() ? "    -" : ref == table.get() ? std::format("{:5.0f}", 120.0f - 160.0f * pick.GetHitFraction()) : "    .";
				}
				REX::INFO("TEST solid{}", line);
			}
		}

		RE::NiPoint3 g_viewFrom, g_viewAt;

		void Look(const RE::NiPoint3& a_from, const RE::NiPoint3& a_at)
		{
			g_viewFrom = a_from;
			g_viewAt = a_at;
			Engine::CameraTo(a_from, a_at);
		}

		// once isn't enough: from her own eyes the camera goes by way of the game's view from outside for some frames, and stayed there (hands1, 2026-12-20)
		void LookSettles()
		{
			for (int i = 0; i < 20 && Engine::CameraComes(); ++i) {
				InGame([]() { Engine::CameraTo(g_viewFrom, g_viewAt); });
				std::this_thread::sleep_for(50ms);
			}
		}

		template <class F>
		bool Until(double a_seconds, F a_test)
		{
			for (const double end = Platform::NowSeconds() + a_seconds; Platform::NowSeconds() < end; std::this_thread::sleep_for(250ms)) {
				if (a_test()) {
					return true;
				}
			}
			return false;
		}

		std::vector<float> Numbers(const std::string& a_text, std::size_t a_count)
		{
			std::istringstream in(a_text);
			std::vector<float> out;
			for (float f; in >> f;) {
				out.push_back(f);
			}
			out.resize(std::max(a_count, out.size()));
			return out;
		}

		bool More(const std::string& what, const std::string& rest, bool& ok)
		{
			const auto number = [](const std::string& a_text) { return std::atof(a_text.c_str()); };
			if (what == "smooth") {  // smooth 0: the camera turned by hand as it was up to build 25
				Try::smooth = number(rest) != 0.0;
			} else if (what == "doors") {  // doors <0|1> [trace] [ahead] [gauge]: Doors.cpp
				double v[4]{ 1.0, 0.0, Try::doorAhead, Try::doorGauge };
				std::istringstream(rest) >> v[0] >> v[1] >> v[2] >> v[3];
				Try::doorSounds = v[0] != 0.0;
				Try::doorTrace = v[1] != 0.0;
				Try::doorAhead = static_cast<float>(v[2]);
				Try::doorGauge = static_cast<float>(v[3]);
			} else if (what == "even" || what == "uses" || what == "blurred") {  // even 0: the camera reckons with the game's whole milliseconds, as up to build 29
				(what == "uses" ? Try::uses : what == "blurred" ? Try::blurred : Try::even) = number(rest) != 0.0;
			} else if (what == "rises") {  // rises 0: her cards are up with the view, as in builds 30 to 41
				Try::risesInView = number(rest) != 0.0;
			} else if (what == "seesnear") {  // seesnear 0: things near our camera are left out in places with previs, as up to build 43
				Try::seesNear = number(rest) != 0.0;
			} else if (what == "handtrace") {  // handtrace <seconds>: HandTrace.h
				ok = InGame([t = static_cast<float>(number(rest))]() { HandTrace::For(t); });
			} else if (what == "handlight") {  // handlight <0 to 1>: how much her cards shine while she looks at them (.45)
				Try::handLight = static_cast<float>(number(rest));
			} else if (what == "cardflag") {  // cardflag <bit> <0|1>: a bit in the flags of all 52 cards (NiAVObject)
				const auto v = Numbers(rest, 2);
				ok = InGame([v]() {
					const auto table = g_table.get();
					const auto root = table ? table->Get3D() : nullptr;
					for (int i = 0; root && i < 52; ++i) {
						if (const auto card = root->GetObjectByName(std::format("WP_Card{:02}", i).c_str())) {
							const auto bit = 1ull << static_cast<int>(v[0]);
							card->flags.flags = v[1] != 0.0f ? card->flags.flags | bit : card->flags.flags & ~bit;
						}
					}
				});
			} else if (what == "jumps") {  // jumps 0: her hand comes to her cards after the view has changed, as in builds 26 to 29
				Try::jumps = number(rest) != 0.0;
			} else if (what == "glow") {  // glow <0|1>; glow <n> <number>: the n-th value of the shader's data (make_esp.py, glow: 12 how narrow, 13 the colour as 0xBBGGRR, 14 to 19 its times, 20 the body, 21 the edge)
				const auto v = Numbers(rest, 2);
				std::istringstream in(rest);
				std::string        first, second;
				in >> first >> second;
				if (second.empty()) {
					Try::glow = v[0] != 0.0f;
				} else {
					ok = InGame([n = std::atoi(first.c_str()), second]() {
						const auto form = reinterpret_cast<std::byte*>(Forms::Find<RE::TESForm>(Forms::kGlow));
						for (std::size_t at = 0x20; form && at < 0x100; at += 4) {
							const auto data = reinterpret_cast<std::uint32_t*>(form + at);
							if (data[0] == 5 && data[1] == 1 && data[2] == 7) {
								if (second.starts_with("0x")) {
									data[n] = static_cast<std::uint32_t>(std::strtoul(second.c_str(), nullptr, 16));
								} else {
									reinterpret_cast<float*>(data)[n] = static_cast<float>(std::atof(second.c_str()));
								}
								REX::INFO("TEST the shader's data lie at {:X}; value {} is now {}", at, n, second);
								break;
							}
						}
						Glow::Off();
					});
				}
			} else if (what == "winner" || what == "shared") {  // winner <place> [right back up]: the view of a winner on him, his cards turned up; where that camera is. shared <place> <places as bits>: a pot shared by these
				const auto v = Numbers(rest, 4);
				ok = InGame([v, shared = what == "shared"]() {
					if (v[3] > 0.0f) {
						Cuts::winner = { v[1], v[2], v[3] };
					}
					Session::TryWinner(static_cast<int>(v[0]), shared ? static_cast<int>(v[1]) : 0);
				});
			} else if (what == "lookoff") {  // lookoff 0: the game's own look control goes on under our camera, as up to build 30
				Try::lookOff = number(rest) != 0.0;
			} else if (what == "trace") {
				Try::trace = number(rest) != 0.0;
				const auto v = Numbers(rest, 3);  // trace <0|1> [ms] [ms]: every picture takes so much longer, between the two, so that they are as uneven as in a full settlement
				if (const auto screen = RE::BSGraphics::GetRendererData()) {
					const auto lines = Platform::WatchFrames(screen->renderWindow[0].swapChain, v[0] != 0.0f, [] { const auto state = RE::BSGraphics::State::GetSingleton(); return state ? static_cast<unsigned>(state->frameCount) : 0u; }, v[1], v[2]);
					for (const auto& line : lines) {
						REX::INFO("{}", line);
					}
				}
			} else if (what == "handthere") {  // handthere <s>: her body is drawn in the view of her cards so long after the hand set out; below 0: always
				Try::handThere = static_cast<float>(number(rest));
				Try::bodyWaits = number(rest) >= 0.0;
			} else if (what == "nodes") {  // nodes <who>: every bone and part of a body, with its place in its parent's space, its turn and where it is, counted from the person's own place
				ok = InGame([who = static_cast<std::size_t>(number(rest))]() {
					const auto actor = Person(who);
					const auto root = actor ? actor->Get3D(false) : nullptr;
					if (!root) {
						return;
					}
					REX::INFO("NODES of {} race {:08X}", actor->GetDisplayFullName(), actor->race ? actor->race->GetFormID() : 0);
					const auto& w = root->world;
					const auto  tell = [&](auto&& a_self, RE::NiAVObject* a_what, const std::string& a_under, int a_deep) -> void {
						if (!a_what || a_deep > 30) {
							return;
						}
						const auto name = std::string(a_what->name.c_str() ? a_what->name.c_str() : "");
						const auto d = a_what->world.translate - w.translate;
						const auto& m = a_what->local.rotate.entry;
						const auto& r = w.rotate.entry;
						const auto on = [&](int a_row) { return (d.x * r[a_row].x + d.y * r[a_row].y + d.z * r[a_row].z) / w.scale; };
						REX::INFO("NODE {}|{}|{}|{:.3f} {:.3f} {:.3f}|{:.4f} {:.4f} {:.4f} {:.4f} {:.4f} {:.4f} {:.4f} {:.4f} {:.4f}|{:.2f} {:.2f} {:.2f}|{:.3f}", a_deep, name, a_under, a_what->local.translate.x, a_what->local.translate.y, a_what->local.translate.z,
							m[0].x, m[0].y, m[0].z, m[1].x, m[1].y, m[1].z, m[2].x, m[2].y, m[2].z, on(0), on(1), on(2), a_what->local.scale);
						if (const auto node = a_what->IsNode()) {
							for (const auto& child : node->children) {
								a_self(a_self, child.get(), name, a_deep + 1);
							}
						}
					};
					tell(tell, root, "", 0);
				});
			} else if (what == "swing") {  // swing <s>: how far the leaves of the doors put down last are open, ten times a second, while the next steps go on
				static std::jthread beside;
				beside = std::jthread([s = number(rest)]() {
					for (int k = 0; k < static_cast<int>(s * 10.0); ++k) {
						InGame([]() {
							const auto ref = g_ours.get();
							const auto root = ref ? ref->Get3D() : nullptr;
							const auto open = [&](const char* a_name) {
								const auto leaf = root ? root->GetObjectByName(a_name) : nullptr;
								if (!leaf || !leaf->parent) {
									return 999.0f;
								}
								const auto &p = leaf->parent->world.rotate.entry, &l = leaf->world.rotate.entry;
								return std::atan2(p[0].x * l[0].y + p[1].x * l[1].y + p[2].x * l[2].y, p[0].x * l[0].x + p[1].x * l[1].x + p[2].x * l[2].x) * 57.29578f;
							};
							const auto me = RE::PlayerCharacter::GetSingleton()->GetPosition();
							const auto at = ref ? Places::ToWorld({}, -ref->data.angle.z, me - ref->GetPosition()) : RE::NiPoint3{};
							REX::INFO("SWING {:.0f} {:.0f} she {:.0f} {:.0f}", open("LeafL"), open("LeafR"), at.x, at.y);
						});
						std::this_thread::sleep_for(std::chrono::milliseconds(100));
					}
				});
			} else if (what == "whose") {  // who has each chair of the table, as the game sees it
				ok = InGame([]() {
					for (int i = 0; i < Poker::kSeats; ++i) {
						const auto who = Engine::ReservedFor(Session::Table(), i);
						REX::INFO("TEST chair {}: {}", i, who ? who->GetDisplayFullName() : "-");
					}
				});
			} else if (what == "tables") {  // the other of two tables is the test's own from here on
				std::swap(g_table, g_other);
			} else if (what == "use" || what == "place") {  // use <base form> <right> <ahead>: something is placed by the player, and she uses it; place: only placed, %u in a "con" is it
				const auto gap = rest.find(' ');
				const auto v = Numbers(gap == std::string::npos ? std::string{} : rest.substr(gap + 1), 2);
				auto       it = std::make_shared<RE::ObjectRefHandle>();
				ok = InGame([=]() {
					const auto me = RE::PlayerCharacter::GetSingleton();
					const auto form = RE::TESForm::GetFormByID(static_cast<std::uint32_t>(std::strtoul(rest.c_str(), nullptr, 16)));
					const auto base = form ? form->As<RE::TESBoundObject>() : nullptr;
					if (base) {
						auto at = Places::ToWorld(me->GetPosition(), me->data.angle.z, { v[0], v[1], 0.0f });
						Ground(me->GetParentCell(), at);
						*it = Engine::HandleOf(Engine::Place(base, at, me->data.angle.z));
					}
				}) && Until(20.0, [=] { const auto r = it->get(); return r && r->Get3D(); });
				std::this_thread::sleep_for(1500ms);
				g_placed = *it;
				ok = ok && InGame([=]() {
					if (const auto r = it->get(); r && what == "place") {
						REX::INFO("TEST placed: {:08X}", r->GetFormID());
					} else if (r) {
						REX::INFO("TEST {:08X} is used: {}", r->GetFormID(), r->ActivateRef(RE::PlayerCharacter::GetSingleton(), nullptr, 1, false, false, false));
					}
				});
			} else if (what == "nearby") {  // nearby <units>: the test's people are those now who are that near, whoever they are
				ok = InGame([far = static_cast<float>(number(rest))]() {
					const auto me = RE::PlayerCharacter::GetSingleton();
					g_people.clear();
					for (const auto& handle : RE::ProcessLists::GetSingleton()->highActorHandles) {
						if (const auto a = handle.get(); a && a.get() != me && a->GetPosition().GetDistance(me->GetPosition()) < far) {
							g_people.push_back(handle);
							const auto low = a->Get3D();
							const auto at = a->GetPosition() - me->GetPosition();
							REX::INFO("TEST nearby {}: {:08X} {}, sit state {}, in {:08X}, from her {:.0f} {:.0f} {:.0f}, package {:08X}, 3D {}, dead {}", g_people.size() - 1, a->GetFormID(), a->GetDisplayFullName(), static_cast<int>(Engine::Sitting(a.get())),
								Engine::FurnitureOf(a.get()) ? Engine::FurnitureOf(a.get())->GetFormID() : 0, at.x, at.y, at.z, a->currentProcess && a->currentProcess->currentPackage.package ? a->currentProcess->currentPackage.package->GetFormID() : 0,
								low ? "yes" : "no", a->IsDead(true));
						}
					}
				});
			} else if (what == "scenes") {  // who of the test's people is in a scene, whose settlement each belongs to, and what they are at
				ok = InGame([]() {
					const auto settlement = RE::TESForm::GetFormByID<RE::BGSKeyword>(0x00054BA6);
					for (std::size_t i = 0; i < g_people.size(); ++i) {
						if (const auto a = Person(i)) {
							const auto scene = a->GetCurrentScene();
							const auto home = a->GetLinkedRef(settlement);
							REX::INFO("TEST person {} {:08X}: scene {:08X}, workshop {:08X}, package {:08X}", i, a->GetFormID(), scene ? scene->GetFormID() : 0, home ? home->GetFormID() : 0,
								a->currentProcess && a->currentProcess->currentPackage.package ? a->currentProcess->currentPackage.package->GetFormID() : 0);
						}
					}
				});
			} else if (what == "memory") {
				REX::INFO("TEST memory: {} MB", Platform::Memory());
			} else if (what == "foldto") {  // foldto <hand> <s>: somebody checks or folds for her until that hand; every tenth is written
				const auto v = Numbers(rest, 2);
				const auto until = std::chrono::steady_clock::now() + std::chrono::seconds(static_cast<int>(v[1]));
				int        said = 0;
				while (Play::Now() == Play::Phase::kPlay && std::chrono::steady_clock::now() < until && Session::Rules().Hand() < static_cast<int>(v[0])) {
					if (const int hand = Session::Rules().Hand(); hand / 10 > said) {
						said = hand / 10;
						InGame([]() {
							const auto  k = Session::Keep();
							std::string chips;
							for (int i = 0; i < Poker::kSeats; ++i) {
								chips += k.state.in[i] ? std::format(" {}", k.state.chips[i]) : std::string(" -");
							}
							REX::INFO("TEST hand {}: chips{}, memory {} MB", k.state.hand, chips, Platform::Memory());
						});
					}
					if (Session::PlayersTurn()) {
						InGame([]() {
							if (Session::PlayersTurn()) {
								Session::Choose(Session::Rules().Choices().canCheck ? Poker::Move::kCheck : Poker::Move::kFold);
							}
						});
					}
					std::this_thread::sleep_for(60ms);
				}
				ok = Play::Now() == Play::Phase::kPlay && Session::Rules().Hand() >= static_cast<int>(v[0]);
			} else if (what == "bare" || what == "window" || what == "controller") {  // read at the start already (Start)
				if (what == "window") {
					const auto w = RE::GetINISetting("iSize W:Display"), h = RE::GetINISetting("iSize H:Display");
					REX::INFO("TEST window: {}; the game has {} x {}", Platform::GameWindowSays(), w ? w->GetInt() : 0, h ? h->GetInt() : 0);
				}
			} else {
				return false;
			}
			return true;
		}

		// she has this one as her companion now (Followers, alias 0), or no more
		bool Travels(const std::string& rest)
		{
		const auto v = Numbers(rest, 2);
		const bool on = rest.find(' ') == std::string::npos || v[1] != 0.0f;
		return InGame([v, on]() {
			const auto quest = RE::TESForm::GetFormByID<RE::TESQuest>(0x000289E4);  // Followers
			if (const auto actor = Person(static_cast<std::size_t>(v[0])); actor && quest) {
				if (on) {
					Engine::ForceRefTo(quest, 0, actor);
				} else {
					Engine::ClearSlot(quest, 0);
				}
				Engine::EvaluatePackage(actor);
				REX::INFO("TEST {} {:08X} travels with the player: {} (the quest's rank {}, ours {})", actor->GetDisplayFullName(), actor->GetFormID(), Guests::Travels(actor), static_cast<int>(quest->data.priority),
					static_cast<int>(Forms::Find<RE::TESQuest>(Forms::kQuest)->data.priority));
			}
		});
		}

		// every command the game or we give to a super mutant's body, and when his fingers go into the wood or come out of it
		void Commands(float a_seconds)
		{
			using Fn = bool (*)(RE::IAnimationGraphManagerHolder*, const RE::BSFixedString&);
			static std::uintptr_t mutant = 0;  // his part that takes commands
			static Fn             before = nullptr;
			static std::jthread   beside;
			beside = std::jthread([s = a_seconds]() {
				bool in = false, known = false;
				for (int k = 0; k < static_cast<int>(s * 20.0f); ++k) {
					InGame([&]() {
						const auto t = g_table.get();
						for (int i = 0; t && i < static_cast<int>(g_people.size()); ++i) {
							const auto actor = Person(static_cast<std::size_t>(i));
							if (!actor || !actor->race || actor->race->GetFormID() != 0x0001A009) {
								continue;
							}
							if (const auto holder = static_cast<RE::IAnimationGraphManagerHolder*>(actor); !before) {
								mutant = reinterpret_cast<std::uintptr_t>(holder);
								REL::Relocation<std::uintptr_t> table{ *reinterpret_cast<std::uintptr_t*>(holder) };
								const Fn mine = [](RE::IAnimationGraphManagerHolder* a_this, const RE::BSFixedString& a_event) {
									const bool taken = before(a_this, a_event);
									if (reinterpret_cast<std::uintptr_t>(a_this) == mutant) {
										REX::INFO("COMMAND {}{}", a_event.c_str(), taken ? "" : " (not taken)");
									}
									return taken;
								};
								before = reinterpret_cast<Fn>(table.write_vfunc(1, reinterpret_cast<std::uintptr_t>(mine)));
							}
							const auto root = actor->Get3D();
							const auto tip = root ? root->GetObjectByName("LArm_Finger23") : nullptr;
							if (const bool now = tip && tip->world.translate.z - t->GetPosition().z < 56.5f - 3.0f; tip && (now != in || !known)) {
								in = now;
								known = true;
								REX::INFO("FINGERS {} the wood, sit state {}", in ? "IN" : "on", static_cast<int>(actor->DoGetSitSleepState()));
							}
						}
					});
					std::this_thread::sleep_for(std::chrono::milliseconds(50));
				}
			});
		}

		bool Step(const std::string& a_line)
		{
			const auto  space = a_line.find(' ');
			const auto  what = a_line.substr(0, space);
			const auto  rest = space == std::string::npos ? std::string{} : a_line.substr(space + 1);
			const auto  number = [](const std::string& a_text) { return std::strtod(a_text.c_str(), nullptr); };
			const double start = Platform::NowSeconds();
			bool         ok = true;
			// two chains: the compiler has a limit for how long one may be
			bool here = true;
			if (what == "lowest") {  // the least room the camera had since the last question
				ok = InGame([]() {
					const auto [least, by] = Cuts::Lowest();
					const auto ref = RE::TESForm::GetFormByID<RE::TESObjectREFR>(by);
					const auto base = ref ? ref->GetObjectReference() : nullptr;
					REX::INFO("TEST the least room: {:.2f}, by {:08X} ({:08X})", least, by, base ? base->GetFormID() : 0);
				});
			} else if (what == "put") {  // put <something of the game's own, hex> <right> <ahead> <up>: there, from the table's middle
				const auto v = Numbers(rest.substr(rest.find(' ') + 1), 3);
				ok = InGame([v, id = static_cast<std::uint32_t>(std::strtoul(rest.c_str(), nullptr, 16))]() {
					const auto t = g_table.get();
					const auto base = RE::TESForm::GetFormByID<RE::TESBoundObject>(id);
					const auto ref = t && base ? Engine::Place(base, Places::ToWorld(t->GetPosition(), t->data.angle.z, { v[0], v[1], v[2] }), t->data.angle.z) : nullptr;
					REX::INFO("TEST put {:08X}: {:08X}", id, ref ? ref->GetFormID() : 0);
				});
			} else if (what == "chairs") {  // chairs <a chair of the game's own, hex>: six of them where ours has its places, looking at the middle, and our table away: what the game does by itself in the same room
				ok = InGame([id = static_cast<std::uint32_t>(std::strtoul(rest.c_str(), nullptr, 16))]() {
					const auto t = g_table.get();
					const auto base = RE::TESForm::GetFormByID<RE::TESBoundObject>(id);
					for (int i = 0; t && base && i < 6; ++i) {
						const auto at = Places::ToWorld(t->GetPosition(), t->data.angle.z, Places::FromSeat(i, 0.0f, 0.0f, 0.0f));
						const auto to = t->GetPosition() - at;
						const auto ref = Engine::Place(base, at, std::atan2(to.x, to.y));
						g_chairs[static_cast<std::size_t>(i)] = Engine::HandleOf(ref);
						REX::INFO("TEST chair {}: {:08X}", i, ref ? ref->GetFormID() : 0);
					}
					if (t) {
						t->Disable();
					}
				});
			} else if (what == "trysit") {  // trysit <-1 our table, or a chair of the step chairs> <seconds>: she uses it; how she fares, twice a second; then she is taken off it
				const auto v = Numbers(rest, 2);
				const int  which = static_cast<int>(v[0]);
				ok = InGame([=]() {
					const auto me = RE::PlayerCharacter::GetSingleton();
					const auto ref = which < 0 ? g_table.get() : g_chairs[static_cast<std::size_t>(which)].get();
					REX::INFO("TEST {}: used {}", which < 0 ? "our table"s : std::format("chair {}", which), me && ref ? ref->ActivateRef(me, nullptr, 1, false, false, false) : false);
				});
				std::string told;
				for (int i = 0; ok && i < static_cast<int>(v[1] * 2.0f); ++i) {
					InGame([&]() {
						const auto me = RE::PlayerCharacter::GetSingleton();
						const auto t = g_table.get();
						told += std::format(" {}@{:.0f}", static_cast<int>(me->DoGetSitSleepState()), t ? (me->GetPosition() - t->GetPosition()).Length() : 0.0f);
					});
					std::this_thread::sleep_for(500ms);
				}
				REX::INFO("TEST sits (0 no, 1 wants to, 2 on the way, 3 sits) and how far from the middle:{}", told);
			} else if (what == "getup") {
				ok = InGame([]() { Engine::GetUp(RE::PlayerCharacter::GetSingleton()); });
			} else if (what == "holds") {  // holds <chips>: she has that many, the others the rest as evenly as it goes; the hand begins anew
				ok = InGame([rest, n = static_cast<int>(number(rest))]() {
					auto       k = Session::Keep();
					const auto table = Session::Table();
					if (k.player < 0 || !table) {
						return;
					}
					int all = 0, others = 0;
					for (int i = 0; i < Poker::kSeats; ++i) {
						all += k.state.in[i] ? k.state.chips[i] : 0;
						others += i != k.player && k.state.in[i];
					}
					int left = all - n;
					for (int i = 0; i < Poker::kSeats; ++i) {
						if (i == k.player) {
							k.state.chips[i] = n;
						} else if (k.state.in[i]) {
							k.state.chips[i] = others == 1 ? left : left / others / 10 * 10;
							left -= k.state.chips[i];
							--others;
						}
					}
					Session::Setup setup;
					setup.buyIn = Play::Stake();
					if (rest.find(" 1") != std::string::npos) {  // against one alone, the others are out already: so that the end is near
						int last = -1, place = Poker::kSeats;
						for (int i = 0; i < Poker::kSeats; ++i) {
							if (i != k.player && k.state.in[i]) {
								if (last >= 0) {
									k.state.chips[i] += k.state.chips[last];
									k.state.chips[last] = 0;
									k.state.in[last] = false;
									k.state.place[last] = static_cast<std::int8_t>(place--);  // as somebody who has gone out
								}
								last = i;
							}
						}
					}
					Session::Stop("the test shares the chips out anew");
					Session::Start(table, setup, &k);
				});
			} else if (what == "hear") {  // hear <SNDR id> <dB quieter> [pitch], from the middle of the table; hear <name of a menu's sound>
				if (rest.starts_with("UI")) {
					ok = InGame([rest]() {
						REX::INFO("sound {}, as in a menu", rest);
						RE::UIUtils::PlayMenuSound(rest.c_str());
					});
				} else {
					std::istringstream in(rest);
					std::uint32_t      id = 0;
					float              quieter = 0.0f, pitch = 1.0f;
					in >> std::hex >> id >> std::dec >> quieter >> pitch;
					ok = InGame([=]() {
						if (const auto table = Session::Table()) {
							auto where = table->GetPosition();
							where.z += 45.0f;
							Sounds::Hear(id, where, static_cast<int>(quieter * 100.0f), pitch);
						}
					});
				}
			} else if (what == "won") {  // won <share> [days ago]: as if she had won that much of a full win
				const auto v = Numbers(rest, 2);
				ok = InGame([=]() { Play::Won(v[0], v[1]); });
			} else if (what == "blinds") {  // blinds <big>: is the big blind that high
				ok = InGame([]() {}) && Session::Rules().Now().big == static_cast<int>(number(rest));
				REX::INFO("TEST blinds {} and {} in hand {}, up every {} hands", Session::Rules().Now().small, Session::Rules().Now().big, Session::Rules().Hand(), Session::Rules().RulesNow().handsPerLevel);
			} else if (what == "down" || what == "up") {  // down <Windows' number>, up <the same>: a real key or button of the mouse (1 left, 2 right), held over the next steps
				const auto n = static_cast<unsigned>(number(rest));
				ok = Until(20.0f, [] { return Platform::GameHasFocus(); });
				if (!ok) {
					REX::INFO("TEST nothing pressed, in front is {}", Platform::InFront());
				}
				n < 3 ? Platform::Button(n == 2, what == "down") : Platform::Key(n, what == "down");
			} else if (what == "armed") {  // is a weapon in her hands, does she aim: neither may be at the table
				ok = InGame([]() {
					const auto me = RE::PlayerCharacter::GetSingleton();
					const auto pc = RE::PlayerControls::GetSingleton();
					REX::INFO("TEST armed: weapon state {}, gun state {}, attack handler {}, VATS {}, Pip-Boy {}", static_cast<int>(me->weaponState), static_cast<int>(me->gunState), pc && pc->attackHandler ? "there" : "none",
						RE::UI::GetSingleton()->GetMenuOpen("VATSMenu"), RE::UI::GetSingleton()->GetMenuOpen("PipboyMenu"));
				});
			} else if (what == "mustpay") {  // mustpay <seconds>: until it is her turn and staying in costs something; what is free is checked for her
				const auto until = std::chrono::steady_clock::now() + std::chrono::seconds(static_cast<int>(number(rest)));
				ok = false;
				while (!ok && Play::Now() == Play::Phase::kPlay && std::chrono::steady_clock::now() < until) {
					if (Session::PlayersTurn()) {
						ok = InGame([&ok]() { Session::Rules().Choices().canCheck ? static_cast<void>(Session::Choose(Poker::Move::kCheck)) : static_cast<void>(0); }) && Session::PlayersTurn();
					}
					std::this_thread::sleep_for(100ms);
				}
			} else if (what == "folded") {  // is she out of this hand
				ok = InGame([]() {}) && Session::PlayerPlace() >= 0 && Session::Rules().At(Session::PlayerPlace()).folded;
				REX::INFO("TEST folded: {}, the game is in front: {}", ok, Platform::GameHasFocus());
			} else if (what == "sounds") {  // Try::sounds
				Try::sounds = static_cast<int>(number(rest));
			} else {
				here = false;
			}
			if (here) {
			} else if (what == "dir") {
				g_dir = rest;
			} else if (what == "ready") {
				ok = Until(number(rest), [] { return g_data.load() && MenuOpen("MainMenu"); });
				std::this_thread::sleep_for(1s);
			} else if (what == "menu") {
				const auto gap = rest.find(' ');
				const auto name = rest.substr(0, gap);
				ok = Until(gap == std::string::npos ? 60.0 : number(rest.substr(gap + 1)), [&] { return MenuOpen(name.c_str()); });
			} else if (what == "ingame") {
				ok = Until(number(rest), [] { return Ready(); });
			} else if (what == "wait") {
				std::this_thread::sleep_for(std::chrono::duration<double>(number(rest)));
			} else if (what == "con") {
				ok = InGame([rest]() {  // %0, %1...: that one of the test's people
					std::string line = rest;
					if (const auto at = line.find("wp:"); at != std::string::npos) {  // one of our own forms, wp:819
						const auto form = Forms::Find<RE::TESForm>(static_cast<std::uint32_t>(std::stoul(line.substr(at + 3, 3), nullptr, 16)));
						line.replace(at, 6, std::format("{:08X}", form ? form->GetFormID() : 0));
					}
					for (std::size_t at = line.find('%'); at != std::string::npos && at + 1 < line.size(); at = line.find('%', at + 1)) {
						if (const auto placed = g_placed.get(); placed && line[at + 1] == 'u') {
							line.replace(at, 2, std::format("{:08X}", placed->GetFormID()));
						} else if (const auto mine = g_ours.get(); mine && line[at + 1] == 'o') {
							line.replace(at, 2, std::format("{:08X}", mine->GetFormID()));
						} else if (const auto who = Person(static_cast<std::size_t>(line[at + 1] - '0'))) {
							line.replace(at, 2, std::format("{:08X}", who->GetFormID()));
						}
					}
					if (line != rest) {
						REX::INFO("TEST console: {}", line);
					}
					RE::Console::ExecuteCommand(line.c_str());
				});
			} else if (what == "shot") {
				const auto screen = RE::BSGraphics::GetRendererData();
				ok = screen && Platform::SaveFramePicture(screen->renderWindow[0].swapChain, g_dir + "WastelandPoker_" + rest + ".bmp");
				REX::INFO("TEST picture {}: {}", rest, ok ? "taken" : "NOT taken");
				ok = true;  // a missing picture doesn't end the run
			} else if (what == "film" || what == "filmbeside") {  // film <name> <s> [pictures a second]: half-size pictures in a folder of their own, tools\game\film.py makes a film of them. filmbeside: while the next steps go on
				static std::jthread beside;
				const auto          take = [rest, dir = g_dir]() {
					std::istringstream in(rest);
					std::string        name;
					float              seconds = 5.0f, rate = 12.0f;
					int                shrink = 2;
					in >> name >> seconds >> rate >> shrink;
					const auto folder = dir + "film_" + name + "\\";
					std::filesystem::create_directories(folder);
					const auto screen = RE::BSGraphics::GetRendererData();
					const auto began = std::chrono::steady_clock::now();
					const int  all = static_cast<int>(seconds * rate);
					int        taken = 0;
					for (int i = 0; i < all; ++i) {
						std::this_thread::sleep_until(began + std::chrono::milliseconds(static_cast<int>(1000.0f * static_cast<float>(i) / rate)));
						taken += screen && Platform::SaveFramePicture(screen->renderWindow[0].swapChain, folder + std::format("{:04}.bmp", i), std::max(1, shrink));
					}
					REX::INFO("TEST film {}: {} of {} pictures in {:.1f} s", name, taken, all, std::chrono::duration<float>(std::chrono::steady_clock::now() - began).count());
				};
				if (beside.joinable()) {
					beside.join();  // one at a time
				}
				if (what == "film") {
					take();
				} else {
					beside = std::jthread(take);
				}
			} else if (what == "state") {
				ok = InGame([rest]() { rest == "drawn" ? LogDrawn() : LogState(); });
			} else if (what == "pad") {  // pad <0|1>: the strip with a controller's buttons
				Strip::asPad = number(rest) > 0;
			} else if (what == "built") {  // built: the table the player has built by hand becomes the test's table
				ok = InGame([]() {
					const auto me = RE::PlayerCharacter::GetSingleton();
					const auto kinds = Forms::Tables();
					if (const auto world = RE::TES::GetSingleton(); world && me) {
						world->ForEachReferenceInRange(me, 3000.0f, [&](RE::TESObjectREFR* a_ref) {
							if (a_ref && Forms::IsTable(a_ref->GetObjectReference(), kinds) && !a_ref->IsDeleted() && !a_ref->IsDisabled()) {
								g_table = Engine::HandleOf(a_ref);
							}
							return RE::BSContainer::ForEachResult::kContinue;
						});
					}
					const auto t = g_table.get();
					REX::INFO("TEST a table built by hand: {}", t ? std::format("{:08X}, {:.0f} away", t->GetFormID(), t->GetPosition().GetDistance(me->GetPosition())) : "none");
				});
				ok = ok && g_table.get();
			} else if (what == "table") {
				const bool flat = rest.starts_with("flat");
				const auto v = Numbers(flat ? rest.substr(4) : rest, 3);
				ok = InGame([v, flat]() { flat ? PlaceTable(true, 0, 0, v[0]) : PlaceTable(false, v[0], v[1], v[2]); });
				ok = ok && Until(20.0, [] { const auto t = g_table.get(); return t && t->Get3D(); });
			} else if (what == "people") {
				const auto  gap = rest.find(' ');
				const auto  kind = gap == std::string::npos ? std::string{} : rest.substr(gap + 1);
				const int   sex = kind == "m" ? 0 : kind == "f" ? 1 : kind == "gm" ? 10 : kind == "gf" ? 11 : -1;
				const auto  form = kind.empty() || sex >= 0 ? 0x00020593u : static_cast<std::uint32_t>(std::strtoul(kind.c_str(), nullptr, 16));
				const int   count = static_cast<int>(number(rest));
				ok = InGame([=]() { PlacePeople(count, form, sex); });
				ok = ok && Until(20.0, [] { return std::ranges::all_of(g_people, [](const auto& h) { const auto p = h.get(); return p && p->Get3D(); }); });
			} else if (what == "call") {
				const auto v = Numbers(rest, 2);
				ok = InGame([v]() {
					const auto quest = Forms::Find<RE::TESQuest>(Forms::kQuest);
					const auto table = g_table.get();
					REX::INFO("TEST quest {}, flags {:X}", quest ? "found" : "NOT FOUND", quest ? static_cast<std::uint32_t>(quest->data.flags) : 0);
					Engine::ForceRefTo(quest, 0, table.get());
					for (std::size_t i = 0; i < g_people.size() && i < Poker::kSeats; ++i) {
						Engine::ForceRefTo(quest, static_cast<std::uint32_t>(i + 1), Person(i));
						Engine::EvaluatePackage(Person(i), v[0] > 0, v[1] > 0);
						LogOrders(Person(i));
					}
					for (std::uint32_t i = 0; i <= Poker::kSeats && quest; ++i) {
						const auto ref = quest->GetAliasedRef(i).get();
						REX::INFO("TEST slot {}: {:08X}", i, ref ? ref->GetFormID() : 0);
					}
					const auto any = RE::TESDataHandler::GetSingleton()->LookupForm(Forms::kSitPackage, Forms::kPlugin);
					REX::INFO("TEST package {}", any ? std::format("{:08X} type {}", any->GetFormID(), static_cast<int>(any->GetFormType())) : std::string("NOT FOUND"));
				});
			} else if (what == "solid") {
				ok = InGame([]() { LogSolid(); });
			} else if (what == "why") {
				ok = InGame([]() {
					for (std::size_t i = 0; i < g_people.size(); ++i) {
						WhyNot(Person(i));
					}
				});
			} else if (what == "snap") {
				ok = InGame([]() {
					const auto table = g_table.get();
					for (std::size_t i = 0; i < g_people.size(); ++i) {
						REX::INFO("TEST person {} put in place: {}", i, Engine::SnapInto(Person(i), table.get()));
					}
				});
			} else if (what == "seated") {
				const auto v = Numbers(rest, 2);
				const double end = start + v[1];
				double       told = 0.0;
				int          now = 0;
				while (now < static_cast<int>(v[0]) && Platform::NowSeconds() < end) {
					const bool log = Platform::NowSeconds() - told > 5.0;
					if (log) {
						told = Platform::NowSeconds();
					}
					InGame([&now, log]() { now = LogPeople(log); });
					std::this_thread::sleep_for(250ms);
				}
				InGame([]() { LogPeople(true); });
				REX::INFO("TEST sitting: {} of {} wanted, after {:.1f} s", now, v[0], Platform::NowSeconds() - start);
			} else if (what == "who") {
				ok = InGame([]() { LogPeople(true); });
			} else if (what == "view") {
				const auto v = Numbers(rest, 6);
				ok = InGame([v]() {
					if (const auto t = g_table.get()) {
						const auto h = t->data.angle.z;
						Look(Places::ToWorld(t->GetPosition(), h, { v[0], v[1], v[2] }), Places::ToWorld(t->GetPosition(), h, { v[3], v[4], v[5] }));
					}
				});
				LookSettles();
				std::this_thread::sleep_for(400ms);
			} else if (what == "rich" || what == "broke") {  // the player gets nearly all the chips; or: so many of the others have lost everything and sit out, the first one buys back in with the next hand, the second one hand later and so on. The hand begins anew
				ok = InGame([broke = what == "broke" ? static_cast<int>(number(rest)) : -1, noBacks = what == "rich" && number(rest) > 0]() {  // rich 1: and nobody may buy back in any more
					auto       k = Session::Keep();
					const auto table = Session::Table();
					if (k.player < 0 || !table) {
						return;
					}
					for (int i = 0, n = 0; i < Poker::kSeats && n < broke; ++i) {
						if (i != k.player && k.state.in[i] && k.backs.left[i] > 0) {
							k.state.chips[k.player] += k.state.chips[i];
							k.state.chips[i] = 0;
							k.state.in[i] = false;
							k.backs.hand[i] = k.state.hand + 2 + n++;
						}
					}
					if (noBacks) {
						k.backs.left.fill(0);
					}
					for (int i = 0; i < Poker::kSeats && broke < 0; ++i) {
						if (const int few = std::max(3, k.state.startChips / 30); i != k.player && k.state.in[i] && k.state.chips[i] > few) {  // 50 of 1,500
							k.state.chips[k.player] += k.state.chips[i] - few;
							k.state.chips[i] = few;
						}
					}
					Session::Setup setup;
					setup.buyIn = Play::Stake();
					Session::Stop("the test makes her rich");
					Session::Start(table, setup, &k);
				});
			} else if (what == "size") {  // the next table
				Try::table = static_cast<int>(number(rest));
			} else if (what == "director" || what == "settles" || what == "bigheaps" || what == "leaves" || what == "backatonce" || what == "shovers" || what == "oldcash" || what == "robotpush" || what == "robotsstay" || what == "boardlight") {  // settles <0|1>: TableTop::Settle; bigheaps, leaves, backatonce <0|1>: Try
				(what == "settles" ? Try::settles : what == "bigheaps" ? Try::bigHeaps : what == "leaves" ? Try::leaves : what == "backatonce" ? Try::backAtOnce : what == "shovers" ? Try::shovers : what == "oldcash" ? Try::oldCash : what == "robotpush" ? Try::robotPush : what == "robotsstay" ? Try::robotsStay : what == "boardlight" ? Try::boardLight : Try::director) = number(rest) > 0;
			} else if (what == "nostrip") {
				Try::noStrip = number(rest) > 0;
				ok = InGame([]() { Strip::Show(!Try::noStrip); });
				std::this_thread::sleep_for(200ms);
			} else if (what == "looksat") {  // looksat <0|1>: the buttons to hold for a look at her own cards and at the board
				const bool on = number(rest) > 0;
				Try::looksAt = on;
				Try::apart[0] = on ? -2.6f : 0.0f;
				Try::apart[1] = on ? -1.0f : 0.0f;
			} else if (what == "fan") {
				const auto v = Numbers(rest, 2);
				Try::apart[0] = v[0];
				Try::apart[1] = v[1];
			} else if (what == "cardlight") {
				ok = InGame([v = static_cast<float>(number(rest))]() { Session::LightCards(v); });
			} else if (what == "body") {
				Try::body = number(rest) > 0;
			} else if (what == "realmouse") {  // realmouse <right> <down> <seconds>: the mouse itself, through Windows
				const auto v = Numbers(rest, 3);
				const int  steps = std::max(1, static_cast<int>(v[2] * 100.0f));
				REX::INFO("TEST the game is in front: {}", Platform::GameHasFocus());
				for (int i = 0; i < steps; ++i) {
					const auto part = [&](float a_all) { return static_cast<int>(a_all * static_cast<float>(i + 1) / static_cast<float>(steps)) - static_cast<int>(a_all * static_cast<float>(i) / static_cast<float>(steps)); };
					Platform::Mouse(part(v[0]), part(v[1]));
					std::this_thread::sleep_for(10ms);
				}
			} else if (what == "heading") {  // which way she faces: what the game keeps, her body, the view; and her seat
				ok = InGame([]() {
					const auto me = RE::PlayerCharacter::GetSingleton();
					const auto camera = RE::PlayerCamera::GetSingleton();
					const auto body = me->Get3D(false);
					const auto table = g_table.get();
					const auto deg = [](float a_x, float a_y) { return std::fmod(std::atan2(a_x, a_y) * 57.29578f + 360.0f, 360.0f); };
					const auto way = [&](RE::NiAVObject* a_node) { return a_node ? deg(a_node->world.rotate.entry[1].x, a_node->world.rotate.entry[1].y) : -1.0f; };
					const auto to = table ? table->GetPosition() - me->GetPosition() : RE::NiPoint3{};
					REX::INFO("TEST heading {:.0f} (looks down {:.2f}), body {:.0f}, camera {:.0f} in state {}, the table lies at {:.0f}, {:.0f} away", me->data.angle.z * 57.29578f, me->data.angle.x, way(body),
						camera && camera->cameraRoot ? way(camera->cameraRoot.get()) : -1.0f, camera && camera->currentState ? static_cast<int>(camera->currentState->id.get()) : -1, deg(to.x, to.y), to.Length());
				});
			} else if (what == "me") {
				ok = InGame([]() {
					const auto me = RE::PlayerCharacter::GetSingleton();
					const auto camera = RE::PlayerCamera::GetSingleton();
					int        state = -1;
					for (int i = 0; i < 13; ++i) {
						state = camera->cameraStates[i].get() == camera->currentState.get() ? i : state;
					}
					const auto third = me->Get3D(false), first = me->Get3D(true);
					REX::INFO("TEST the player: camera state {}, body {} hidden {}, first person {} hidden {}", state, static_cast<void*>(third), third ? third->GetAppCulled() : false, static_cast<void*>(first), first ? first->GetAppCulled() : false);
					const auto fades = third ? third->IsFadeNode() : nullptr;
					const auto process = me->currentProcess;
					const auto tps = static_cast<RE::ThirdPersonState*>(camera->cameraStates[RE::CameraState::k3rdPerson].get());
					REX::INFO("TEST her body: fade {:.2f}, alpha {:.2f}, fading {} {:.2f}, flags {:X}, zoom {:.1f} {:.1f}, model shown {}", fades ? fades->currentFade : -1.0f, process && process->middleHigh ? process->middleHigh->alphaMult : -1.0f,
						process && process->high ? static_cast<int>(process->high->fadeState.get()) : -1, process && process->high ? process->high->fadeAlpha : -1.0f, third ? third->flags.flags : 0, tps->currentZoomOffset, tps->targetZoomOffset, tps->show3rdPersonModel);
				});
			} else if (what == "mypose") {  // a pose of the people's (Poses.inc, counted from 0) for the player's own body
				ok = InGame([n = static_cast<std::uint32_t>(number(rest))]() {
					const auto me = RE::PlayerCharacter::GetSingleton();
					const auto npc = me->GetNPC();
					const auto idle = Forms::Find<RE::TESIdleForm>(Forms::kFirstPose + 2 * n + (npc && npc->GetSex() == RE::SEX::kFemale ? 1 : 0));
					REX::INFO("TEST the player's pose {}: {}", n, Engine::PlayIdle(me, idle) ? "started" : "REFUSED");
				});
			} else if (what == "mytap") {  // mytap <1|2> [pose after it]
				const auto v = Numbers(rest, 2);
				const auto now = [](std::uint32_t a_form) {
					return InGame([a_form]() {
						const auto me = RE::PlayerCharacter::GetSingleton();
						REX::INFO("TEST the player's idle {:X}: {}", a_form, Engine::PlayIdle(me, Forms::Find<RE::TESIdleForm>(a_form)) ? "started" : "REFUSED");
					});
				};
				const auto stop = [] { return InGame([]() { Engine::Event(RE::PlayerCharacter::GetSingleton(), "idleStop"); }); };
				stop();
				std::this_thread::sleep_for(120ms);
				now(Forms::kFirstRobotPose + (v[0] > 1 ? 5 : 4));
				std::this_thread::sleep_for(1400ms);
				stop();
				std::this_thread::sleep_for(120ms);
				ok = now(Forms::kFirstPose + 2 * static_cast<std::uint32_t>(v[1]));
			} else if (what == "myevent") {
				ok = InGame([rest]() { REX::INFO("TEST event {} for the player: {}", rest, Engine::Event(RE::PlayerCharacter::GetSingleton(), rest.c_str()) ? "taken" : "NOT taken"); });
				std::this_thread::sleep_for(150ms);
			} else if (what == "build5") {  // the switches as a game without a test has them (Try::Build5)
				Try::Build5();
			} else if (what == "robotsit") {
				Try::robotsSit = number(rest) > 0;
			} else if (what == "caps" || what == "handon" || what == "cash" || what == "fast" || what == "cuts" || what == "glowstrong" || what == "noglow" || what == "deck") {  // the settings' bits: chips instead of caps; her hand on the screen; a cash game; fast blinds (one branch: the chain of steps is as long as the compiler takes)
				const std::uint32_t bit = what == "handon" ? 256u : what == "cash" ? 1024u : what == "fast" ? 1u : what == "cuts" ? 4u : what == "glowstrong" ? 2048u : what == "noglow" ? 4096u : 64u;
				const std::uint32_t decks = 31u << 16;  // deck <n>: the cards on the tables (tools\\cards\\decks.py)
				Settings::Restore(what == "deck" ? (Settings::Saved() & ~decks) | static_cast<std::uint32_t>(number(rest)) << 16 : (number(rest) > 0) != (what == "caps" || what == "cash" || what == "cuts") ? Settings::Saved() | bit : Settings::Saved() & ~bit);
				REX::INFO("TEST settings {:X}: cash game {}", Settings::Saved(), Settings::Cash() ? "on" : "off");
			} else if (what == "owncut") {
				Try::ownCut = number(rest) > 0;
			} else if (what == "hush") {
				Try::hush = number(rest) > 0;
			} else if (what == "turns") {
				Try::turns = number(rest) > 0;
			} else if (what == "rest") {
				Try::rest = number(rest) > 0;
			} else if (what == "ours") {  // ours <our record's number, hex> <how far ahead>: one of our records placed in front of her, turned to her (the settings terminal); activate uses it
				const auto        gap = rest.find(' ');
				const bool        theirs = rest.starts_with('x');  // x<number>: one of the game's own, only put there
				const std::uint32_t id = static_cast<std::uint32_t>(std::strtoul(rest.c_str() + (theirs ? 1 : 0), nullptr, 16));
				const float       ahead = gap == std::string::npos ? 150.0f : static_cast<float>(number(rest.substr(gap + 1)));
				ok = InGame([=]() {
					const auto me = RE::PlayerCharacter::GetSingleton();
					const auto any = theirs ? RE::TESForm::GetFormByID(id) : nullptr;
					const auto base = theirs ? (any ? any->As<RE::TESBoundObject>() : nullptr) : Forms::Find<RE::TESBoundObject>(id);
					const float h = me->data.angle.z;
					const auto at = me->GetPosition() + RE::NiPoint3{ std::sin(h) * ahead, std::cos(h) * ahead, 0.0f };
					const auto ref = base ? Engine::Place(base, at, h + 3.14159f) : nullptr;
					if (!theirs) {
						g_ours = Engine::HandleOf(ref);
					}
					REX::INFO("TEST ours {:X}: {:08X}", id, ref ? ref->GetFormID() : 0);
				});
			} else if (what == "house") {  // house <number of the game's own, hex, or wp:<ours>> [turn, degrees] [right] [ahead] [up]: a house or a wall, its middle over the table's
				const auto gap = rest.find(' ');
				const bool ours = rest.starts_with("wp:");
				const auto id = static_cast<std::uint32_t>(std::strtoul(rest.c_str() + (ours ? 3 : 0), nullptr, 16));
				const auto v = Numbers(gap == std::string::npos ? "" : rest.substr(gap + 1), 4);
				ok = InGame([=]() {
					const auto t = g_table.get();
					const auto any = ours ? Forms::Find<RE::TESForm>(id) : RE::TESForm::GetFormByID(id);
					const auto base = any ? any->As<RE::TESBoundObject>() : nullptr;
					if (!t || !base) {
						return;
					}
					const float h = t->data.angle.z + v[0] * 3.14159f / 180.0f;  // counted as view counts: from the table's own heading
					const RE::NiPoint3 middle{ (base->boundData.boundMin.x + base->boundData.boundMax.x) * 0.5f, (base->boundData.boundMin.y + base->boundData.boundMax.y) * 0.5f, 0.0f };
					const auto at = Places::ToWorld(t->GetPosition(), h, { v[1] - middle.x, v[2] - middle.y, v[3] });
					const auto ref = Engine::Place(base, at, h);
					REX::INFO("TEST house {:X}: {:08X}", id, ref ? ref->GetFormID() : 0);
				});
			} else if (what == "talks") {  // talks <0|1>: Try::talks
				Try::talks = Numbers(rest, 1)[0] > 0;
				ok = true;
			} else if (what == "notices") {  // notices <0|1>: Try::notices (takes effect when the strip is made)
				Try::notices = Numbers(rest, 1)[0] > 0;
				ok = true;
			} else if (what == "room") {  // room <0|1> [widens]: Try::room, Try::widens
				const auto v = Numbers(rest, 1);
				Try::room = v[0] > 0;
				if (v.size() > 1) {
					Try::widens = v[1];
				}
			} else if (what == "activate") {  // she uses what ours placed, as with the key for using things
				ok = InGame([]() {
					if (const auto ref = g_ours.get()) {
						RE::Console::ExecuteCommand(std::format("{:08X}.activate player", ref->GetFormID()).c_str());
					}
				});
			} else if (what == "fadein") {  // fadein <0|1>: Try::fadeIn
				Try::fadeIn = number(rest) > 0;
			} else if (what == "looks" || what == "slots") {  // slots <0|1> [seconds]: Try::slots, Try::fades
				const auto v = Numbers(rest, 2);
				(what == "looks" ? Try::looks : Try::slots) = v[0] > 0;
				if (v[1] > 0.0f) {
					Try::fades = v[1];
				}
			} else if (what == "hands") {
				Try::hands = number(rest) > 0;
			} else if (what == "push") {
				Try::push = number(rest) > 0;
			} else if (what == "taps") {
				Try::tap = static_cast<int>(number(rest));
			} else if (what == "third") {  // as a player who likes the view from outside: the game's own camera, nothing of ours
				ok = InGame([]() {
					const auto camera = RE::PlayerCamera::GetSingleton();
					camera->SetState(camera->cameraStates[RE::CameraState::k3rdPerson].get());
				});
			} else if (what == "outside") {  // her body's view, some frames before the first camera of ours
				ok = InGame([]() { Engine::SeenFromOutside(true); });
				std::this_thread::sleep_for(400ms);
			} else if (what == "seatview" || what == "base") {  // from and at, counted from the player's place; base: for as long as she plays
				const auto v = Numbers(rest, 7);
				const bool stays = what == "base";
				const auto set = [&] { return InGame([v, stays, off = rest.starts_with("off")]() {
					if (stays) {
						Try::base = { !off, { v[0], v[1], v[2] }, { v[3], v[4], v[5] }, v[6] };
						if (off) {
							Engine::CameraBack();
						}
						return;
					}
					const auto t = g_table.get();
					const int  seat = Engine::MarkerOf(RE::PlayerCharacter::GetSingleton());
					if (t && seat >= 0) {
						const auto there = [&](float a_right, float a_ahead, float a_up) { return Places::ToWorld(t->GetPosition(), t->data.angle.z, Places::FromSeat(seat, a_right, a_ahead, a_up)); };
						const auto  from = there(v[0], v[1], v[2]), at = there(v[3], v[4], v[5]);
						const float fov = v[6];
						Engine::CameraTo(from, at, fov);
					}
				}); };
				ok = set();
				for (int i = 0; i < 20 && !stays && Engine::CameraComes(); ++i) {  // the view had to change first
					std::this_thread::sleep_for(30ms);
					set();
				}
				std::this_thread::sleep_for(500ms);
			} else if (what == "onturn") {  // a button, only when it is her turn and no cut is on
				if (Session::PlayersTurn() && !Cuts::On()) {
					Play::Press(rest.c_str());
				}
			} else if (what == "bet" || what == "lay") {  // bet <place> <amount>: he pushes that much ahead now; lay <0 own|1 bet|2 pot> <place> <amount>: that much lies there at once. The rules know nothing of either
				const auto v = Numbers(rest, what == "lay" ? 3 : 2);
				ok = InGame([v, lay = what == "lay"]() { lay ? Session::ShowPile(static_cast<int>(v[0]), static_cast<int>(v[1]), static_cast<int>(v[2])) : Session::ShowBet(static_cast<int>(v[0]), static_cast<int>(v[1])); });
			} else if (what == "reach") {  // reach <s>: for so many seconds, beside the next steps: where the fingertips (index and middle) of whoever bets are, and what he pushes; seen from his seat: right, ahead, over the wood
				static std::jthread beside;
				beside = std::jthread([v = Numbers(rest + (rest.find(' ') == std::string::npos ? " -1" : ""), 2)]() {  // reach <s> <place>: this one's, also without a bet
					for (int k = 0; k < static_cast<int>(v[0] * 40.0f); ++k) {
						InGame([one = static_cast<int>(v[1])]() {
							const auto t = g_table.get();
							for (int i = 0; t && i < Poker::kSeats; ++i) {
								RE::NiPoint3 at;
								int          size = 0;
								const auto   actor = Session::Pushed(i, at, size) || i == one ? Session::At(i) : nullptr;
								const auto   root = actor ? actor->Get3D() : nullptr;
								const auto   bone = [&](const char* a_name) { return root ? root->GetObjectByName(a_name) : nullptr; };
								const std::array parts{ bone("RArm_Finger22"), bone("RArm_Finger23"), bone("RArm_Finger32"), bone("RArm_Finger33") };
								if (std::ranges::find(parts, nullptr) != parts.end()) {
									continue;
								}
								RE::NiPoint3 tip;
								for (int f = 0; f < 2; ++f) {
									const auto a = parts[2 * f]->world.translate, b = parts[2 * f + 1]->world.translate, d = b - a;
									tip += (b + d * (1.1f / std::max(0.1f, d.Length()))) * 0.5f;
								}
								const auto seat = [&](RE::NiPoint3 a_point) {  // from the table's own space
									const auto p = Places::Of(i);
									a_point -= p.at;
									return std::format("{:.2f} {:.2f} {:.2f}", a_point.x * std::cos(p.heading) - a_point.y * std::sin(p.heading), a_point.x * std::sin(p.heading) + a_point.y * std::cos(p.heading), a_point.z - 56.5f);
								};
								const auto  d = tip - t->GetPosition();
								const float h = t->data.angle.z;
								REX::INFO("REACH {} tip {} caps {} {}", i, seat({ d.x * std::cos(h) - d.y * std::sin(h), d.x * std::sin(h) + d.y * std::cos(h), d.z }), size, size ? seat(at) : "-");
							}
						});
						std::this_thread::sleep_for(std::chrono::milliseconds(20));
					}
				});
			} else if (what == "gesture") {  // gesture <place, -1 all> <1 fingers, 2 knuckles>: the tap for a check, now
				const auto v = Numbers(rest, 2);
				ok = InGame([v]() {
					for (int i = 0; i < Poker::kSeats; ++i) {
						if (static_cast<int>(v[0]) == i || v[0] < 0) {
							People::Tap(i, static_cast<int>(v[1]));
						}
					}
				});
			} else if (what == "copies") {  // copies: only reads. Every look-at part that hangs on the running graph of the first three people, by way of one or two pointers
				ok = InGame([]() {
					const auto readable = [](std::uintptr_t a_at, std::size_t a_size) { return a_at % 8 == 0 && Platform::Readable(a_at, a_size); };
					const auto word = [](std::uintptr_t a_at) { return *reinterpret_cast<std::uintptr_t*>(a_at); };
					const auto look = RE::VTABLE::BSLookAtModifier[0].address(), graphs = RE::VTABLE::hkbBehaviorGraph[0].address();
					for (int i = 0, done = 0; i < Poker::kSeats && done < 3; ++i) {
						const auto actor = Session::At(i);
						RE::BSTSmartPointer<RE::BSAnimationGraphManager> m;
						if (!actor || actor->IsPlayerRef()) {
							continue;
						}
						actor->GetAnimationGraphManagerImpl(m);
						if (!m || m->activeGraph >= m->graph.size()) {
							continue;
						}
						const auto graph = reinterpret_cast<std::uintptr_t>(m->graph[m->activeGraph].get()), behavior = word(graph + 0x248);
						if (!readable(behavior, 0x300) || word(behavior) != graphs) {
							REX::INFO("COPIES {:X}: no behaviour at +248", actor->GetFormID());
							continue;
						}
						++done;
						std::string fields;
						for (std::size_t off = 0x40; off < 0x300; off += 8) {
							fields += std::format(" {:X}:{:X}", off, word(behavior + off));
						}
						REX::INFO("COPIES {:X}: behaviour {:X}{}", actor->GetFormID(), behavior, fields);
						const auto tell = [&](const std::string& a_way, std::uintptr_t a_look) {
							const auto bones = word(a_look + 0x270);
							const auto f = readable(bones, 0x840) ? reinterpret_cast<const float*>(bones + 0x630) : nullptr;
							REX::INFO("COPIES {:X}:   {} -> look {:X} on {} bones {:X}, the head: limit {:.0f}, on {:.3f}", actor->GetFormID(), a_way, a_look, *reinterpret_cast<const std::uint8_t*>(a_look + 0x50), bones, f ? f[13] : -1.0f, f ? f[18] : -1.0f);
						};
						int told = 0;
						for (std::size_t off = 0x40; off < 0x300; off += 8) {
							const auto a = word(behavior + off);
							if (a == graph || !readable(a, 0x40)) {
								continue;
							}
							for (std::size_t x = 0; x < 0x4000 && readable(a + x, 8) && told < 40; x += 8) {
								const auto b = word(a + x);
								if (!readable(b, 0x288)) {
									continue;
								}
								if (word(b) == look) {
									++told;
									tell(std::format("+{:X} [{:X}]", off, x), b);
									continue;
								}
								for (std::size_t y = 0; y < 0xC0; y += 8) {
									const auto c = word(b + y);
									if (readable(c, 0x288) && word(c) == look) {
										++told;
										tell(std::format("+{:X} [{:X}] [{:X}]", off, x, y), c);
									}
								}
							}
						}
					}
					return true;
				});
			} else if (what == "necks") {  // necks: only reads. Where each body's look-at part lies in memory, and its limits: has everybody their own?
				ok = InGame([]() {
					const auto readable = [](std::uintptr_t a_at) { return a_at % 8 == 0 && Platform::Readable(a_at, 0x300); };
					const auto at = [&](std::uintptr_t a_from, std::size_t a_off) { return readable(a_from) ? *reinterpret_cast<std::uintptr_t*>(a_from + a_off) : 0; };
					const auto is = [&](std::uintptr_t a_at, const std::array<REL::ID, 1>& a_id) { return readable(a_at) && *reinterpret_cast<std::uintptr_t*>(a_at) == a_id[0].address(); };
					std::vector<RE::Actor*> all;
					for (int i = 0; i < Poker::kSeats; ++i) {
						if (const auto a = Session::At(i)) {
							all.push_back(a);
						}
					}
					for (std::size_t i = 0; i < g_people.size(); ++i) {
						if (const auto a = Person(i); a && std::ranges::find(all, a) == all.end()) {
							all.push_back(a);
						}
					}
					for (const auto actor : all) {
						RE::BSTSmartPointer<RE::BSAnimationGraphManager> m;
						actor->GetAnimationGraphManagerImpl(m);
						if (!m || m->activeGraph >= m->graph.size()) {
							REX::INFO("NECKS {:X}: no graph", actor->GetFormID());
							continue;
						}
						const auto graph = reinterpret_cast<std::uintptr_t>(m->graph[m->activeGraph].get());
						bool       found = false;
						for (std::size_t off = 0; off < 0x800 && !found; off += 8) {
							const auto behavior = at(graph, off);
							if (!is(behavior, RE::VTABLE::hkbBehaviorGraph)) {
								continue;
							}
							found = true;
							// +C0 is the file's own root, which all share; the one in use is a copy, further on
							for (std::size_t root = 0xC0; root < 0x200; root += 8) {
								const auto machine = at(behavior, root);
								if (!is(machine, RE::VTABLE::hkbStateMachine)) {
									continue;
								}
								const auto states = at(machine, 0xD0), info = at(states, 0), gen = at(info, 0x58), list = at(gen, 0x88), mods = at(list, 0x58);
								REX::INFO("NECKS {:X}: behaviour {:X} +{:X} machine {:X}, info {:X}, generator {:X} {}, list {:X} {}", actor->GetFormID(), behavior, root, machine, info, gen, is(gen, RE::VTABLE::hkbModifierGenerator), list, is(list, RE::VTABLE::hkbModifierList));
								for (std::size_t k = 0; k < 4; ++k) {
									auto driven = at(mods, 8 * k), look = at(driven, 0x58);
									if (is(look, RE::VTABLE::hkbModifierList)) {
										const auto inner = at(look, 0x58);
										driven = at(inner, 8);
										look = at(driven, 0x58);
									}
									if (is(look, RE::VTABLE::BSLookAtModifier)) {
										const auto bones = at(look, 0x270);
										const auto f = readable(bones + 0x630) ? reinterpret_cast<const float*>(bones + 0x630) : nullptr;
										REX::INFO("NECKS    {} look {:X} enabled {} bones {:X}, the head: limit {:.0f}, on {:.3f}", k, look, *reinterpret_cast<const std::uint8_t*>(look + 0x50), bones, f ? f[13] : -1.0f, f ? f[18] : -1.0f);
									}
								}
							}
						}
						if (!found) {
							REX::INFO("NECKS {:X}: graph {:X} without a behaviour", actor->GetFormID(), graph);
						}
					}
				});
			} else if (what == "heads") {  // heads: what the game thinks of everybody's head: allowed to turn, and at whom
				ok = InGame([]() {
					std::vector<RE::Actor*> all;  // who sits at the table, then the test's people who don't (any more)
					for (int i = 0; i < Poker::kSeats + static_cast<int>(g_people.size()); ++i) {
						const auto actor = i < Poker::kSeats ? Session::At(i) : Person(static_cast<std::size_t>(i - Poker::kSeats));
						if (!actor || std::ranges::find(all, actor) != all.end()) {
							continue;
						}
						all.push_back(actor);
						bool allow = false, out = false, on = false;
						const bool known = actor->GetGraphVariableImplBool("bAllowHeadTracking", allow);
						actor->GetGraphVariableImplBool("LookAtOutOfRange", out);
						actor->GetGraphVariableImplBool("bHeadTrackingOn", on);
						std::string at;
						if (const auto high = actor->currentProcess ? actor->currentProcess->high : nullptr) {
							for (int k = 0; k < 6; ++k) {
								const auto ref = high->headTrackingTargets[k].get();
								at += std::format(" {}{}", ref ? std::format("{:X}", ref->GetFormID()) : "-", high->headTrackingTargetFlags[k] ? "*" : "");
							}
						}
						REX::INFO("HEADS {} {:X}: the body's bit {}, the graph allows {}{}, out of range {}, on {}; targets{}; limits{}", i, actor->GetFormID(), static_cast<int>(actor->headTracking), known ? "" : "(unknown) ", allow, out, on, at, Engine::HeadSays(actor));
					}
				});
			} else if (what == "setbool") {  // setbool <variable> <0|1>: everybody's graph
				std::istringstream in(rest);
				std::string        name;
				int                on = 0;
				in >> name >> on;
				ok = InGame([name, on]() {
					for (int i = 0; i < Poker::kSeats; ++i) {
						if (const auto actor = Session::At(i)) {
							REX::INFO("TEST {} of {} set to {}: {}", name, i, on, actor->SetGraphVariableBool(name.c_str(), on > 0));
						}
					}
				});
			} else if (what == "hears") {  // hears <s>: who says what, ten times a second, while the next steps go on; only reads
				static std::jthread beside;
				beside = std::jthread([s = number(rest)]() {
					std::map<std::uint32_t, std::uint32_t> last;  // who, and the line that was heard last
					for (int k = 0; k < static_cast<int>(s * 10.0f); ++k) {
						InGame([&last]() {
							const auto player = RE::PlayerCharacter::GetSingleton();
							const auto lists = RE::ProcessLists::GetSingleton();
							if (!player || !lists) {
								return;
							}
							for (const auto& handle : lists->highActorHandles) {
								const auto actor = handle.get();
								const auto high = actor && actor->currentProcess ? actor->currentProcess->high : nullptr;
								const auto item = high ? high->greetTopic : nullptr;
								const auto line = item && item->info ? item->info->GetFormID() : 0u;
								auto&      was = last[handle.get() ? handle.get()->GetFormID() : 0u];
								if (!actor || line == was) {
									continue;
								}
								was = line;
								if (!line) {
									continue;
								}
								bool at = false;
								for (int i = 0; i < Poker::kSeats; ++i) {
									at = at || Session::At(i) == actor.get();
								}
								const auto r = item->responses.empty() ? nullptr : item->responses[0];
								const auto order = actor->currentProcess->currentPackage.package;
								REX::INFO("HEARD {:08X} {}: \"{}\" kind {} of type {}, line {:08X}, quest {:08X}, {:.0f} away, {}, order {:08X} with {:04X}", actor->GetFormID(), actor->GetDisplayFullName(), r && r->text.c_str() ? r->text.c_str() : "",
									item->topic ? item->topic->data.subtype : 0, item->topic ? static_cast<int>(item->topic->data.type) : 0, line, item->quest ? item->quest->GetFormID() : 0, actor->GetPosition().GetDistance(player->GetPosition()),
									at ? "AT THE TABLE" : "beside", order ? order->GetFormID() : 0, order ? order->data.foBehaviorFlags : 0);
							}
						});
						std::this_thread::sleep_for(std::chrono::milliseconds(100));
					}
				});
			} else if (what == "gaze") {  // gaze <s>: where everybody's head points, ten times a second, while the next steps go on: degrees to the right of straight ahead, and up
				static std::jthread beside;
				beside = std::jthread([s = number(rest)]() {
					for (int k = 0; k < static_cast<int>(s * 10.0f); ++k) {
						InGame([k]() {
							const auto  t = g_table.get();
							std::string all;
							for (int i = 0; t && i < Poker::kSeats; ++i) {
								const auto actor = Session::At(i);
								const auto root = actor ? actor->Get3D() : nullptr;
								const auto head = root ? root->GetObjectByName("Head") : nullptr;
								if (head) {
									const auto& m = head->world.rotate.entry;
									const auto  points = [&](float a_x, float a_y, float a_z) {
										return std::format("{:.1f}/{:.1f}", std::remainder(std::atan2(a_x, a_y) - t->data.angle.z - Places::Of(i).heading, 6.2831853f) * 57.29578f, std::asin(std::clamp(a_z, -1.0f, 1.0f)) * 57.29578f);
									};
									all += std::format(" {}:{}", i, points(m[0].x * 0.065f + m[1].x * 0.998f, m[0].y * 0.065f + m[1].y * 0.998f, m[0].z * 0.065f + m[1].z * 0.998f));  // its y is ahead, its x up
									for (int o = 1; Mutants::Is(actor) && o < Poker::kSeats; ++o) {  // Strong: how many degrees to the left of his gaze everybody's face is (8 ahead of the bone in the head), the next on his left first
										const auto other = Session::At((i + o) % Poker::kSeats);
										const auto at = other && other->Get3D() ? other->Get3D()->GetObjectByName("HEAD") : nullptr;
										if (at) {
											const auto& n = at->world.rotate.entry;
											const auto  d = at->world.translate + RE::NiPoint3(n[1].x, n[1].y, n[1].z) * 8.0f - head->world.translate;
											all += std::format(" f{}={:.1f}", o, std::remainder(std::atan2(m[0].x * 0.065f + m[1].x * 0.998f, m[0].y * 0.065f + m[1].y * 0.998f) - std::atan2(d.x, d.y), 6.2831853f) * 57.29578f);
										}
									}
								}
							}
							REX::INFO("GAZE {}{}", k, all);
						});
						std::this_thread::sleep_for(std::chrono::milliseconds(100));
					}
				});
			} else if (what == "sizes") {  // sizes: only reads. How tall everybody at the table is, and how far their fingers are over the wood
				ok = InGame([]() {
					const auto t = g_table.get();
					for (int i = 0; t && i < Poker::kSeats; ++i) {
						const auto actor = Session::At(i);
						const auto root = actor ? actor->Get3D() : nullptr;
						if (!root) {
							continue;
						}
						std::string all;
						for (const char side : { 'L', 'R' }) {
							all += std::format(" {}", side);
							for (int f = 1; f <= 5; ++f) {
								const auto a = root->GetObjectByName(std::format("{}Arm_Finger{}2", side, f)), b = root->GetObjectByName(std::format("{}Arm_Finger{}3", side, f));
								if (a && b) {
									all += std::format(" {:.2f}", b->world.translate.z + 0.8f * (b->world.translate.z - a->world.translate.z) - t->GetPosition().z - 56.5f);
								}
							}
						}
						const auto npc = actor->GetNPC();
						REX::INFO("SIZE {} race {:08X} {} scale {:.3f} own height {:.3f} to {:.3f}, fingertips over the wood{}", i, actor->race ? actor->race->GetFormID() : 0, npc && npc->GetSex() == RE::SEX::kFemale ? "woman" : "man", root->world.scale, npc ? npc->height : 0.0f, npc ? npc->heightMax : 0.0f, all);
					}
				});
			} else if (what == "small") {  // small <place, -1 all> <pose>: a movement, now (120 drum, 121 shift, 122 neck, 123 jaw, or a number of Poses.inc)
				const auto v = Numbers(rest, 2);
				ok = InGame([v]() {
					for (int i = 0; i < Poker::kSeats; ++i) {
						if (static_cast<int>(v[0]) == i || v[0] < 0) {
							People::Do(i, static_cast<People::Pose>(static_cast<int>(v[1])));
						}
					}
				});
			} else if (what == "glance") {  // glance <place, -1 all> <whom, a place> <0 glance, 1 turn, 2 turn, and Strong stares every time>; whom -1: it is his turn; 10 to 15: whoever sits in place 0 to 5, the player too
				const auto v = Numbers(rest, 3);
				ok = InGame([v]() {
					Try::staresNow = v[2] > 1;
					if (v[1] < 0) {  // his turn: a look he is at ends
						People::HisTurn(static_cast<int>(v[0]));
						return;
					}
					for (int i = 0; i < Poker::kSeats; ++i) {
						if ((static_cast<int>(v[0]) == i || v[0] < 0) && i != static_cast<int>(v[1])) {
							People::Look(i, v[1] >= 10.0f ? Session::At(static_cast<int>(v[1]) - 10) : Person(static_cast<std::size_t>(v[1])), v[2] > 0 ? People::How::kTurn : People::How::kGlance);
						}
					}
				});
			} else if (what == "way") {  // way <place> <pose>: a way of sitting, now (101 to 106: our own, Rests.inc)
				const auto v = Numbers(rest, 2);
				ok = InGame([v]() {
					for (int i = 0; i < Poker::kSeats; ++i) {
						if (static_cast<int>(v[0]) == i || v[0] < 0) {
							People::Settle(i, static_cast<People::Pose>(static_cast<int>(v[1])), true);
						}
					}
				});
			} else if (what == "viewback") {
				ok = InGame([]() { Engine::CameraBack(); });
			} else if (what == "evening") {  // people were called for a game of their own
				ok = Until(number(rest), [] { return Evenings::On(); });
			} else if (what == "session") {  // session <s> <0|1>: until a game is on, or none
				const auto v = Numbers(rest, 2);
				ok = Until(v[0], [v] { return Session::On() == (v[1] > 0); });
			} else if (what == "idle") {
				std::istringstream in(rest);
				int                who = 0;
				std::string        form;
				in >> who >> form;
				ok = InGame([who, form]() {
					const bool ours = form.starts_with("wp:");
					const auto id = static_cast<std::uint32_t>(std::strtoul(form.c_str() + (ours ? 3 : 0), nullptr, 16));
					const auto any = ours ? Forms::Find<RE::TESForm>(id) : RE::TESForm::GetFormByID(id);
					const auto idle = any ? any->As<RE::TESIdleForm>() : nullptr;
					for (int i = 0; i < static_cast<int>(g_people.size()); ++i) {
						if (who == i || who < 0) {
							REX::INFO("TEST idle {} for person {}: {}", form, i, idle ? Engine::PlayIdle(Person(i), idle) ? "started" : "refused" : "NOT FOUND");
						}
					}
				});
			} else if (what == "pose") {
				const auto v = Numbers(rest, 3);
				ok = InGame([v]() {
					const auto actor = Person(static_cast<std::size_t>(v[0]));
					const auto npc = actor ? actor->GetNPC() : nullptr;
					const auto idle = Forms::Find<RE::TESIdleForm>((npc && npc->GetSex() == RE::SEX::kFemale ? 0xB00 : 0xA00) + static_cast<std::uint32_t>(v[1]) + (v[2] > 0 ? 0x80 : 0));
					REX::INFO("TEST pose {} for person {} in place {}: {}", idle ? idle->GetFormEditorID() : "?", v[0], Engine::MarkerOf(actor), Engine::PlayIdle(actor, idle) ? "started" : "REFUSED");
				});
			} else if (what == "event" || what == "commands") {
				if (what == "commands") {
					Commands(static_cast<float>(number(rest)));
				}
				std::istringstream in(what == "event" ? rest : "-9 none");
				int                who = 0;
				std::string        name;
				in >> who >> name;
				ok = InGame([who, name]() {
					for (int i = 0; i < static_cast<int>(g_people.size()); ++i) {
						if (who == i || who == -1) {
							REX::INFO("TEST event {} for person {}: {}", name, i, Engine::Event(Person(i), name.c_str()) ? "taken" : "NOT taken");
						}
					}
				});
			} else if (what == "face" || what == "faceplace" || what == "handsplace") {  // faceplace: whoever sits at this place, as gesture, way and small count (face counts the test's people)
				const auto v = Numbers(rest, 1);
				ok = InGame([v, place = what != "face", hands = what == "handsplace"]() {
					const auto t = g_table.get();
					const auto actor = v[0] < 0 ? nullptr : Person(static_cast<std::size_t>(v[0]));
					const int  seat = v[0] < 0 ? Session::PlaceOf(RE::PlayerCharacter::GetSingleton()) : place ? static_cast<int>(v[0]) : Session::PlaceOf(actor) >= 0 ? Session::PlaceOf(actor) : Engine::MarkerOf(actor);  // a robot sits without the game knowing; -1 the player
					if (t && seat >= 0 && seat < 6) {
						const auto p = Places::Of(seat);
						const auto there = [&](float a_right, float a_ahead, float a_up) {
							return Places::ToWorld(t->GetPosition(), t->data.angle.z, { p.at.x + std::cos(p.heading) * a_right + std::sin(p.heading) * a_ahead, p.at.y - std::sin(p.heading) * a_right + std::cos(p.heading) * a_ahead, a_up });
						};
						const float far = v.size() > 1 ? v[1] : 1.0f;  // so many times as far off
						hands ? Look(there(34.0f, 78.0f, 96.0f), there(8.0f, 33.0f, 50.0f)) : Look(there(45.0f * far, 8.0f + 67.0f * far, 66.0f + 26.0f * far), there(0.0f, 8.0f, 66.0f));
					}
				});
				LookSettles();
				std::this_thread::sleep_for(250ms);
			} else if (what == "bones") {  // bones <who> <name> [name ...]: where they are, counted from the person's place: right, ahead, up
				ok = InGame([rest]() {
					std::istringstream in(rest);
					int                who = 0;  // -1: the player
					in >> who;
					const auto t = g_table.get();
					const auto actor = who < 0 ? static_cast<RE::Actor*>(RE::PlayerCharacter::GetSingleton()) : Person(static_cast<std::size_t>(who));
					const auto root = actor ? actor->Get3D(false) : nullptr;
					const int  seat = !actor ? -1 : Session::PlaceOf(actor) >= 0 ? Session::PlaceOf(actor) : Engine::MarkerOf(actor);
					if (!t || !root || seat < 0 || seat > 5) {
						REX::INFO("TEST bones: nobody at a place");
						return;
					}
					const auto p = Places::Of(seat);
					const auto there = [&](float a_right, float a_ahead) {
						return Places::ToWorld(t->GetPosition(), t->data.angle.z, { p.at.x + std::cos(p.heading) * a_right + std::sin(p.heading) * a_ahead, p.at.y - std::sin(p.heading) * a_right + std::cos(p.heading) * a_ahead, 0.0f });
					};
					const auto o = there(0.0f, 0.0f), x = there(1.0f, 0.0f) - o, y = there(0.0f, 1.0f) - o, at = actor->GetPosition() - o;
					REX::INFO("TEST bones of {}: body at {:.1f} {:.1f} {:.1f}, scale {:.2f}", actor->GetDisplayFullName(), at.x * x.x + at.y * x.y, at.x * y.x + at.y * y.y, at.z, root->world.scale);
					for (std::string name; in >> name;) {
						if (const auto bone = root->GetObjectByName(name.c_str())) {
							const auto d = bone->world.translate - o;
							REX::INFO("TEST   {} {:.2f} {:.2f} {:.2f}", name, d.x * x.x + d.y * x.y, d.x * y.x + d.y * y.y, d.z);
						}
					}
				});
			} else if (what == "look") {
				const auto v = Numbers(rest, 2);
				ok = InGame([v]() {
					const auto actor = Person(static_cast<std::size_t>(v[0]));
					v[1] < 0 ? Engine::StopLooking(actor) : Engine::LookAt(actor, Person(static_cast<std::size_t>(v[1])));
				});
			} else if (what == "peek") {  // waits for somebody to lift his cards and looks at his hands
				const auto v = Numbers(rest, 4);
				ok = Until(v[0], [side = v[1]] {
					if (side != 0.0f && Session::PlayersTurn()) {  // she plays along, or nobody else's turn comes
						InGame([]() {
							if (Session::PlayersTurn()) {
								Session::Choose(Session::Rules().Choices().canCheck ? Poker::Move::kCheck : Poker::Move::kFold);
							}
						});
					}
					return Session::Peeking() >= 0;
				}) && InGame([side = v[1], ahead = v[2], up = v[3]]() {
					const auto t = g_table.get();
					const int  seat = Session::Peeking();
					if (t && seat >= 0) {
						const auto p = Places::Of(seat);
						const auto there = [&](float a_right, float a_ahead, float a_up) {
							return Places::ToWorld(t->GetPosition(), t->data.angle.z, { p.at.x + std::cos(p.heading) * a_right + std::sin(p.heading) * a_ahead, p.at.y - std::sin(p.heading) * a_right + std::cos(p.heading) * a_ahead, a_up });
						};
						if (side != 0.0f) {  // past his shoulder, as the camera swung round sees them: a lifted card shows its face only to somebody low enough behind it
							Look(there(side, ahead, up), there(0.0f, 26.0f, 60.0f));
						} else {
							Look(there(-38.0f, 66.0f, 84.0f), there(0.0f, 22.0f, 62.0f));
						}
					}
				});
				LookSettles();
			} else if (what == "shove") {  // somebody who sits, aside: is he put right when a game begins?
				const auto v = Numbers(rest, 3);
				ok = InGame([v]() {
					if (const auto actor = Person(static_cast<std::size_t>(v[0]))) {
						Engine::PutAt(actor, actor->GetPosition() + RE::NiPoint3{ v[1], v[2], 0.0f }, actor->data.angle.z);
					}
				});
			} else if (what == "sit") {  // the player uses the table, as with her own button
				ok = InGame([]() {
					const auto player = RE::PlayerCharacter::GetSingleton();
					const auto table = g_table.get();
					if (player && table) {
						REX::INFO("TEST the table was used: {}", table->ActivateRef(player, nullptr, 1, false, false, false));
					}
				});
			} else if (what == "key" || what == "bind") {  // key <Windows' number> [seconds]: the real way in, through Windows and the game's own input
				if (what == "bind") {
					std::istringstream in(rest);
					std::string        event;
					int                key = 0;
					in >> event >> key;
					ok = InGame([event, key]() {
						const auto map = RE::ControlMap::GetSingleton();
						const auto all = map ? map->controlMaps[0] : nullptr;
						if (!all) {
							return;
						}
						auto&      keys = all->deviceMappings[0];
						const auto by = [](const auto& a, const auto& b) { return a.inputKey < b.inputKey; };
						const bool sorted = std::is_sorted(keys.begin(), keys.end(), by);
						const auto was = static_cast<int>(map->GetMappedKey(event, RE::INPUT_DEVICE::kKeyboard));
						for (auto& k : keys) {
							k.inputKey = k.inputKey == key ? was : k.inputKey == was ? key : k.inputKey;
						}
						if (sorted) {
							std::sort(keys.begin(), keys.end(), by);
						}
						REX::INFO("TEST {} lay on {} and lies on {} now; {} keys, sorted {}", event, was, map->GetMappedKey(event, RE::INPUT_DEVICE::kKeyboard), keys.size(), sorted);
					});
				} else {
					const auto v = Numbers(rest, 2);
					ok = Until(20.0f, [] { return Platform::GameHasFocus(); });  // a key pressed behind another window proves nothing (sound4, 2026-12-21, 04:49)
					if (!ok) {
						REX::INFO("TEST no key pressed, in front is {}", Platform::InFront());
					}
					Platform::Key(static_cast<unsigned>(v[0]), true);
					std::this_thread::sleep_for(std::chrono::duration<double>(std::max(0.08f, v[1])));
					Platform::Key(static_cast<unsigned>(v[0]), false);
				}
			} else if (what == "mouse" || what == "stick" || what == "grip") {  // mouse <right> <down> <seconds>; stick <x> <y> <seconds>: events like the game's own, through the game's own list of handlers. Windows isn't asked: the game may be behind a screen saver
				const auto v = Numbers(rest, 6);
				const bool stick = what == "stick", pad = what == "grip";
				const int  steps = pad ? 0 : std::max(1, static_cast<int>(v[2] * 60.0f));
				if (pad) {  // grip <x> <y> <s> [left trigger] [right trigger] [buttons]: a controller the game itself asks how it is held, by its own way in
					Platform::PadIs(v[0], v[1], v[3], v[4], static_cast<unsigned>(v[5]));
					std::this_thread::sleep_for(std::chrono::duration<double>(v[2]));
					Platform::PadIs(0.0f, 0.0f, 0.0f, 0.0f, 0);
					REX::INFO("TEST the game has asked our controller {} times", Platform::PadAsked());
				}
				for (int i = 0; ok && i < steps; ++i) {
					ok = InGame([=]() {
						alignas(16) std::byte room[sizeof(RE::ThumbstickEvent)]{};
						const auto            event = reinterpret_cast<RE::IDEvent*>(room);
						*reinterpret_cast<std::uintptr_t*>(room) = stick ? REL::Relocation<std::uintptr_t>(RE::VTABLE::ThumbstickEvent[0]).address() : REL::Relocation<std::uintptr_t>(RE::VTABLE::MouseMoveEvent[0]).address();
						event->device = stick ? RE::INPUT_DEVICE::kGamepad : RE::INPUT_DEVICE::kMouse;
						event->eventType = stick ? RE::INPUT_EVENT_TYPE::kThumbstick : RE::INPUT_EVENT_TYPE::kMouseMove;
						if (stick) {
							const auto e = reinterpret_cast<RE::ThumbstickEvent*>(room);
							e->idCode = RE::ThumbstickEvent::kRight;
							e->xValue = v[0];
							e->yValue = v[1];
						} else {
							const auto e = reinterpret_cast<RE::MouseMoveEvent*>(room);
							const auto part = [&](float a_all) { return static_cast<int>(a_all * static_cast<float>(i + 1) / static_cast<float>(steps)) - static_cast<int>(a_all * static_cast<float>(i) / static_cast<float>(steps)); };
							e->mouseInputX = part(v[0]);
							e->mouseInputY = part(v[1]);
						}
						event->timeCode = 1;
						std::construct_at(&event->strUserEvent, "Look");
						RE::MenuControls::GetSingleton()->PerformInputProcessing(event);
						if (const auto pc = RE::PlayerControls::GetSingleton(); pc && RE::UI::GetSingleton()->GetMenuOpen("DialogueMenu")) {  // her own view turns with it
							const auto look = reinterpret_cast<RE::PlayerInputHandler*>(pc->lookHandler);
							const bool ours = event->handled == RE::InputEvent::HANDLED_RESULT::kStop, takes = look && !ours && look->ShouldHandleEvent(event);
							if (i == 0) {
								REX::INFO("TEST the look round: {}", ours ? "kept by the table" : takes ? "the game's own" : "nobody takes it");
							}
							if (takes) {
								stick ? look->OnThumbstickEvent(reinterpret_cast<RE::ThumbstickEvent*>(room)) : look->OnMouseMoveEvent(reinterpret_cast<RE::MouseMoveEvent*>(room));
							}
						}
						std::destroy_at(&event->strUserEvent);
					});
				}
			} else if (what == "savesto" || what == "texts") {  // savesto <folder>: from here on this game writes and reads its saves there and nowhere else; only in memory, no ini file is touched. For saves whose names the game chooses (exit saves)
				ok = InGame([rest, texts = what == "texts"]() {
					if (texts) {  // texts <file>: a translators' file, whatever the game's language
						Strip::tellsSmall = true;
						Texts::LoadFile(rest, "a test");
						return;
					}
					std::error_code no;
					const auto setting = RE::GetINISetting("SLocalSavePath:General");  // GetSaveDirectoryPath reads it anew each time (decompiled 2026-12-21): the documents' folder and this behind it
					std::array<char, 1024> now{};
					RE::BGSSaveLoadManager::GetSingleton()->GetSaveDirectoryPath(now.data());
					const std::string old = now.data(), last{ setting ? setting->GetString() : "" };
					if (last.empty() || !old.ends_with(last)) {
						REX::INFO("TEST the saves' folder is not understood: \"{}\", \"{}\"", old, last);
						return;
					}
					std::filesystem::create_directories(rest, no);
					const auto way = std::filesystem::proximate(rest, old.substr(0, old.size() - last.size()), no).string() + "\\";
					REX::INFO("TEST saves were in \"{}\"", old);
					const auto text = static_cast<char*>(RE::malloc(way.size() + 1));
					std::memcpy(text, way.c_str(), way.size() + 1);
					setting->SetString(text);
				}) && (what == "texts" || SavesApart(rest));
			} else if (what == "leave") {  // leave <desktop|menu>: the game's own "save and quit", what the pause menu does; only while the saves go to a folder of the test's own
				ok = SavesApart("testsaves") && InGame([rest]() {
					RE::BGSSaveLoadManager::GetSingleton()->QueueSaveLoadTask(rest == "menu" ? RE::BGSSaveLoadManager::QUEUED_TASK::kSaveAndQuit : RE::BGSSaveLoadManager::QUEUED_TASK::kSaveAndQuitToDesktop);
				});
			} else if (what == "ends") {  // ends <s>: the game closes by itself within that time, and that is the end of the test
				REX::INFO("TEST finished");
				std::this_thread::sleep_for(std::chrono::duration<double>(number(rest)));
				REX::INFO("TEST the game is still there");
				ok = false;
			} else if (what == "loadexit") {  // loadexit <folder>: the newest exit save there, by its name
				std::error_code                 no;
				std::filesystem::path           newest;
				std::filesystem::file_time_type when{};
				for (const auto& f : std::filesystem::directory_iterator(rest, no)) {
					if (f.path().extension() == ".fos" && f.path().filename().string().starts_with("Exitsave") && (newest.empty() || f.last_write_time() > when)) {
						newest = f.path();
						when = f.last_write_time();
					}
				}
				const auto name = newest.stem().string();
				const auto ours = std::filesystem::path(newest).replace_extension(".f4se");
				REX::INFO("TEST the exit save: {}, {} bytes; ours beside it: {}", name, newest.empty() ? 0 : std::filesystem::file_size(newest, no), std::filesystem::exists(ours, no));
				ok = !newest.empty() && SavesApart("testsaves") && InGame([name]() { RE::Console::ExecuteCommand(("load " + name).c_str()); });
			} else if (what == "menus") {  // which of the game's menus are open, and whose view it is
				ok = InGame([]() {
					const auto  ui = RE::UI::GetSingleton();
					std::string open;
					for (const auto name : { "PipboyMenu", "FavoritesMenu", "WorkshopMenu", "SitWaitMenu", "SleepWaitMenu", "DialogueMenu", "PauseMenu", "ContainerMenu", "HUDMenu" }) {
						open += ui && ui->GetMenuOpen(name) ? std::format(" {}", name) : "";
					}
					const auto camera = RE::PlayerCamera::GetSingleton();
					const auto now = camera ? camera->currentState.get() : nullptr;
					REX::INFO("TEST menus{}, camera {}, it sees {:.1f} wide", open, now ? static_cast<int>(now->id.get()) : -1, camera ? camera->worldFOV : 0.0f);
				});
			} else if (what == "hudmodes") {  // which part of the game's display is shown in which of its modes; only reads
				ok = InGame([]() {
					const auto ui = RE::UI::GetSingleton();
					const auto hud = ui ? static_cast<RE::HUDMenu*>(ui->GetMenu("HUDMenu").get()) : nullptr;
					const auto base = REL::Relocation<std::uintptr_t>{ REL::Offset(0) }.address();
					for (std::uint32_t k = 0; hud && k < hud->hudObjects.size(); ++k) {
						const auto  part = hud->hudObjects[k].get();
						std::string modes;
						for (const auto& m : part->hudModes.validHUDModes) {
							modes += std::format(" {}", m.modeString.c_str());
						}
						REX::INFO("TEST display part {} (class at {:X}):{}", k, *reinterpret_cast<std::uintptr_t*>(part) - base, modes);
					}
				});
			} else if (what == "workshopmenu") {  // the menu the game built when the workshop was opened (Workshop.h)
				ok = InGame([]() { Workshop::LogMenu(); });
			} else if (what == "button") {  // button <the game's name for a control, as Accept, Left, Right, Up> [seconds]: pressed and let go as a key of the keyboard, through the game's own list of handlers
				// like mouse and stick: Windows isn't asked, so it works without the game's window in front (key needs that, and Arli may be using the computer)
				const auto        gap = rest.find(' ');
				const std::string name = rest.substr(0, gap);
				const float       hold = gap == std::string::npos ? 0.1f : std::max(0.05f, static_cast<float>(number(rest.substr(gap + 1))));
				const int   steps = std::max(1, static_cast<int>(hold / 0.1f));  // held, a key is an event of every frame, with how long it has been down
				for (int step = 0; step <= steps; ++step) {
					const bool  down = step < steps;
					const float held = hold * static_cast<float>(step) / static_cast<float>(steps);
					if (step) {
						std::this_thread::sleep_for(std::chrono::duration<double>(hold / static_cast<float>(steps)));
					}
					ok = ok && InGame([=]() {
						const RE::BSFixedString control{ name.c_str() };
						std::int32_t            key = -1;  // the keyboard's key the game's list of controls gives it, in the first set that has it
						if (const auto map = RE::ControlMap::GetSingleton()) {
							for (const auto set : map->controlMaps) {
								for (const auto& m : set ? set->deviceMappings[0] : RE::BSTArray<RE::ControlMap::UserEventMapping>{}) {
									if (key < 0 && m.eventID == control) {
										key = m.inputKey;
									}
								}
							}
						}
						alignas(16) std::byte room[sizeof(RE::ButtonEvent)]{};
						*reinterpret_cast<std::uintptr_t*>(room) = REL::Relocation<std::uintptr_t>(RE::VTABLE::ButtonEvent[0]).address();
						const auto e = reinterpret_cast<RE::ButtonEvent*>(room);
						e->device = RE::INPUT_DEVICE::kKeyboard;
						e->eventType = RE::INPUT_EVENT_TYPE::kButton;
						std::construct_at(&e->strUserEvent, control);
						e->idCode = key;
						e->value = down ? 1.0f : 0.0f;
						e->heldDownSecs = held;
						e->timeCode = 1;
						RE::MenuControls::GetSingleton()->PerformInputProcessing(e);
						if (const auto pc = RE::PlayerControls::GetSingleton()) {  // the change of view and the favourites are the player's own controls, not a menu's
							pc->PerformInputProcessing(e);
							if (const auto view = reinterpret_cast<RE::PlayerInputHandler*>(pc->togglePOVHandler); view && name == "TogglePOV") {  // a key that is held, through the list, did nothing even standing (menus2): asked directly, as the game does it
								const bool takes = view->inputEventHandlingEnabled && view->ShouldHandleEvent(e);
								if (!step || !down) {
									REX::INFO("TEST the change of view {} it (held {:.1f})", takes ? "takes" : "doesn't take", held);
								}
								if (takes) {
									view->OnButtonEvent(e);
								}
							}
						}
						std::destroy_at(&e->strUserEvent);
						if (!step) {
							REX::INFO("TEST button {} (key 0x{:02X})", name, key);
						}
					});
				}
			} else if (what == "answer") {  // answer <0 to 3> [seconds]: waits until the game takes an answer, then gives that one, as the menu does for its keys (2227150). Goes on when the conversation is over
				static bool over = false;
				const auto  state = [] {
					const auto topics = RE::MenuTopicManager::GetSingleton();
					return !topics || !topics->menuOpen ? 0 : topics->allowInput ? 2 : 1;
				};
				const auto gap = rest.find(' ');
				ok = Until(gap == std::string::npos ? 30.0 : number(rest.substr(gap + 1)), [&] { return state() != 1; });
				InGame([&, ok, which = static_cast<int>(number(rest))]() {
					over = state() == 0;
					const auto t = RE::MenuTopicManager::GetSingleton();
					REX::INFO("TEST {} (open {}, takes one {}, can be skipped {}, shuts {} {}, slow {}, an action first {}, looks at him {})", over ? "nobody asks anything any more"s : ok ? std::format("answer {}", which) : "no answer is taken"s,
						t->menuOpen, t->allowInput, t->canSkip, t->shutMenu, t->shuttingDown, t->menuSlow, t->needEnterDialogueAction, t->overSceneActor);
					if (!over) {  // also when it says that it takes none: the menu's keys do the same
						static REL::Relocation<void(RE::MenuTopicManager*, int)> choose{ REL::ID(2227150) };
						choose(RE::MenuTopicManager::GetSingleton(), which);
					}
				});
				ok = true;
			} else if (what == "giveup") {  // folds, also where checking would be free
				ok = InGame([]() { Session::Choose(Poker::Move::kFold); });
			} else if (what == "showcards") {  // showcards <place, -1 the player>: two cards are turned over as at the end of a hand
				ok = InGame([place = static_cast<int>(number(rest))]() { Session::ShowCards(place); });
			} else if (what == "press") {
				ok = Play::Press(rest.c_str());
			} else if (what == "phase") {  // phase <n> <s>: wait until the player is that far (Play.h)
				ok = Until(number(rest.substr(rest.find(' ') + 1)), [&] { return static_cast<int>(Play::Now()) == static_cast<int>(number(rest)); });
			} else if (what == "myturn" || what == "players") {  // players <n> <s>: wait until so many play in the game, with chips or sitting out for a moment (a cash game: who has come to an empty chair)
				if (what == "players") {
					const auto v = Numbers(rest, 2);
					ok = Until(v[1], [&] { return Session::On() && Session::Rules().Playing() + Session::Rules().Waiting() >= static_cast<int>(v[0]); });
					InGame([]() { REX::INFO("TEST in the game: {}, sat down since it began {}", Session::Rules().Playing() + Session::Rules().Waiting(), Session::Rules().Entrants() - Session::FirstEntrants()); });
				} else {
					ok = Until(number(rest), [] { return Session::PlayersTurn() || Play::Now() != Play::Phase::kPlay; });
				}
			} else if (what == "finish") {  // finish <seconds> <call|shove|river>: somebody plays for her until it is over for her, or until five cards lie there and it is her turn
				const auto shove = rest.find("shove") != std::string::npos, river = rest.find("river") != std::string::npos;
				const auto there = [&] { return river && Session::PlayersTurn() && Session::Rules().BoardCount() == 5; };
				const auto until = std::chrono::steady_clock::now() + std::chrono::seconds(static_cast<int>(number(rest)));
				while (Play::Now() == Play::Phase::kPlay && std::chrono::steady_clock::now() < until && !there()) {
					if (Session::PlayersTurn()) {
						InGame([shove]() {
							if (Session::PlayersTurn()) {
								const auto can = Session::Rules().Choices();
								if (shove && can.maxTo > 0) {
									Session::Choose(Poker::Move::kRaise, can.maxTo);
								} else {
									Session::Choose(can.canCheck ? Poker::Move::kCheck : Poker::Move::kCall);
								}
							}
						});
					}
					std::this_thread::sleep_for(100ms);
				}
				ok = river ? there() : Play::Now() == Play::Phase::kResult;
			} else if (what == "screen") {  // screen <name> <0|1>: a menu of the game is closed or opened
				const auto gap = rest.find(' ');
				const auto name = rest.substr(0, gap);
				const bool show = gap != std::string::npos && rest.substr(gap + 1) == "1";
				ok = InGame([name, show]() {
					if (const auto queue = RE::UIMessageQueue::GetSingleton()) {
						queue->AddMessage(RE::BSFixedString(name.c_str()), show ? RE::UI_MESSAGE_TYPE::kShow : RE::UI_MESSAGE_TYPE::kHide);
					}
				});
				ok = ok && Until(5.0, [&] { return MenuOpen(name.c_str()) == show; });
			} else if (what == "cutto") {  // cutto <who>: the camera cuts to this person of the test
				const auto v = Numbers(rest, 1);
				ok = InGame([v]() {
					const auto who = Person(static_cast<std::size_t>(v[0]));
					const auto place = Guests::PlaceOf(who, g_table.get().get());
					REX::INFO("TEST the camera cuts to {} in place {}: {}", who ? who->GetDisplayFullName() : "nobody", place, place >= 0 && Cuts::To(g_table.get().get(), who, place, 4.0f));
				});
				ok = ok && Cuts::On();
			} else if (what == "cut") {  // cut <seconds>: somebody calls for her until the camera looks at somebody
				const auto until = std::chrono::steady_clock::now() + std::chrono::seconds(static_cast<int>(number(rest)));
				while (!Cuts::On() && std::chrono::steady_clock::now() < until) {
					if (Session::PlayersTurn()) {
						InGame([]() {
							if (Session::PlayersTurn()) {
								Session::Choose(Session::Rules().Choices().canCheck ? Poker::Move::kCheck : Poker::Move::kCall);
							}
						});
					}
					std::this_thread::sleep_for(50ms);
				}
				ok = Cuts::On();
			} else if (what == "say") {  // say <who> <topic> <line or 0> <1: to the player>, numbers as the game writes them
				std::istringstream in(rest);
				std::size_t        who{ 0 };
				std::uint32_t      topic{ 0 }, line{ 0 }, to{ 0 };
				in >> who >> std::hex >> topic >> line >> to;
				ok = InGame([=]() { Voices::Try(Person(who), topic, line, to ? RE::PlayerCharacter::GetSingleton() : nullptr); });
				std::this_thread::sleep_for(3s);
			} else if (what == "voices") {  // everybody says one line of every moment, one after the other; voices <who> <moment>: that one says one for that moment (one branch: the compiler's nesting limit)
				if (!rest.empty()) {
					ok = InGame([v = Numbers(rest, 2)]() {
						REX::INFO("TEST a line for {:.0f}, moment {:.0f}", v[0], v[1]);
						Voices::Say(Person(static_cast<std::size_t>(v[0])), static_cast<Voices::Moment>(static_cast<int>(v[1])));
					});
				}
				for (int m = 0; rest.empty() && ok && m < static_cast<int>(Voices::Moment::kTotal); ++m) {
					for (std::size_t i = 0; i < g_people.size(); ++i) {
						InGame([i, m]() { Voices::Say(Person(i), static_cast<Voices::Moment>(m)); });
						std::this_thread::sleep_for(2000ms);
					}
				}
				std::this_thread::sleep_for(rest.empty() ? 4s : 0s);
				REX::INFO("TEST lines heard: {}", Voices::Spoken());
				ok = ok && (!rest.empty() || Voices::Spoken() > 20);
			} else if (what == "remember") {  // before a load: the table and the people by their numbers, "again" finds them by those
				ok = InGame([]() {
					const auto t = g_table.get();
					g_ids = { t ? t->GetFormID() : 0 };
					for (std::size_t i = 0; i < g_people.size(); ++i) {
						const auto p = Person(i);
						g_ids.push_back(p ? p->GetFormID() : 0);
					}
				});
			} else if (what == "again") {
				ok = InGame([]() {
					if (g_ids.empty()) {  // the game was started anew and a save loaded: those of the game that goes on
						const auto t = Session::Table();
						g_ids = { t ? t->GetFormID() : 0 };
						g_people.clear();
						for (int i = 0; i < Poker::kSeats; ++i) {
							if (const auto p = Session::At(i); p && p != RE::PlayerCharacter::GetSingleton()) {
								g_ids.push_back(p->GetFormID());
								g_people.push_back({});
							}
						}
					}
					for (std::size_t i = 0; i < g_ids.size(); ++i) {
						const auto ref = RE::TESForm::GetFormByID<RE::TESObjectREFR>(g_ids[i]);
						if (i == 0) {
							g_table = Engine::HandleOf(ref);
						} else if (i - 1 < g_people.size()) {
							g_people[i - 1] = Engine::HandleOf(ref);
						}
						REX::INFO("TEST {:08X} {}", g_ids[i], ref ? "is there" : "is GONE");
					}
				});
			} else if (More(what, rest, ok)) {  // the compiler takes no longer chain than this one
			} else if (what == "speed") {
				Session::Speed(static_cast<float>(number(rest)));
			} else if (what == "kill") {
				const auto v = Numbers(rest, 1);
				ok = InGame([v]() {
					if (const auto actor = Person(static_cast<std::size_t>(v[0]))) {
						if (const auto base = actor->GetNPC()) {  // settlers are protected: without this they only go down on one knee
							base->actorData.actorBaseFlags.reset(RE::ACTOR_BASE_DATA::Flag::kEssential, RE::ACTOR_BASE_DATA::Flag::kProtected);
						}
						actor->boolFlags.reset(RE::Actor::BOOL_FLAGS::kEssential, RE::Actor::BOOL_FLAGS::kProtected);
						actor->KillImpl(nullptr, 10000.0f, true, false);
					}
				});
				std::this_thread::sleep_for(1500ms);
				InGame([v]() {
					if (const auto actor = Person(static_cast<std::size_t>(v[0]))) {
						const auto base = actor->GetNPC();
						REX::INFO("TEST {:08X} dead: {}, life state {}, flags {:X}, the person's own {:X}, health {:.0f}", actor->GetFormID(), actor->IsDead(true), static_cast<int>(actor->lifeState),
							static_cast<std::uint32_t>(actor->boolFlags.underlying()), base ? static_cast<std::uint32_t>(base->actorData.actorBaseFlags.underlying()) : 0, actor->GetActorValue(*RE::ActorValue::GetSingleton()->health));
					}
				});
			} else if (what == "near") {  // near <who, -1 the player> <units> <degrees>: stands there, so far from the table's middle, looking at it
				const auto v = Numbers(rest, 3);
				ok = InGame([v]() {
					RE::Actor* const who = v[0] < 0 ? RE::PlayerCharacter::GetSingleton() : Person(static_cast<std::size_t>(v[0]));
					if (const auto t = g_table.get(); t && who) {
						const float round = t->data.angle.z + v[2] * 0.0174533f;
						Engine::PutAt(who, t->GetPosition() + RE::NiPoint3(std::sin(round) * v[1], std::cos(round) * v[1], 0.0f), round + 3.1415927f);
					}
				});
			} else if (what == "friend" || what == "travels") {  // friend <who>: has travelled with the player before, as the game remembers it; travels <who> [0]: is her companion now, or no more
				const auto v = Numbers(rest, 1);
				ok = what == "travels" ? Travels(rest) : InGame([v]() {
					if (const auto actor = Person(static_cast<std::size_t>(v[0]))) {
						const auto been = RE::TESForm::GetFormByID<RE::TESFaction>(0x000A1B85);  // HasBeenCompanionFaction; they have it at rank -1 until then
						if (const auto base = actor->GetNPC()) {
							bool known = false;
							for (auto& f : base->factions) {
								if (f.faction == been) {
									f.rank = 0;
									known = true;
								}
							}
							if (!known && been) {  // one who never could travel with her
								base->factions.push_back({ been, 0 });
							}
						}
						REX::INFO("TEST {} {:08X} has been a companion: {}", actor->GetDisplayFullName(), actor->GetFormID(), been && actor->IsInFaction(been));
					}
				});
			} else if (what == "away") {  // away <who>: somebody isn't there any more
				const auto v = Numbers(rest, 1);
				ok = InGame([v]() {
					if (const auto actor = Person(static_cast<std::size_t>(v[0]))) {
						actor->Disable();
					}
				});
			} else if (what == "talk") {  // talk <who>: the player speaks to him, as with her own button
				const auto v = Numbers(rest, 1);
				ok = InGame([v]() {
					if (const auto actor = Person(static_cast<std::size_t>(v[0]))) {
						if (Play::Now() == Play::Phase::kAway) {  // she goes up to him first
							Engine::PutAt(RE::PlayerCharacter::GetSingleton(), actor->GetPosition() + RE::NiPoint3(0.0f, -90.0f, 0.0f), 0.0f);
						}
						REX::INFO("TEST spoken to: {}", actor->ActivateRef(RE::PlayerCharacter::GetSingleton(), nullptr, 1, false, false, false));
					}
				});
			} else if (what == "fight") {  // fight <who> <whom>: two of the test's people, with each other
				const auto v = Numbers(rest, 2);
				ok = InGame([v]() {
					const auto a = Person(static_cast<std::size_t>(v[0])), b = Person(static_cast<std::size_t>(v[1]));
					if (a && b) {
						RE::Console::ExecuteCommand(std::format("{:08X}.startcombat {:08X}", a->GetFormID(), b->GetFormID()).c_str());
					}
				});
			} else if (what == "pcon") {  // pcon <who> <command>: the console's command on one of the test's people
				const auto who = static_cast<std::size_t>(number(rest));
				const auto command = rest.substr(std::min(rest.size(), rest.find(' ') + 1));
				ok = InGame([=]() {
					if (const auto a = Person(who)) {
						RE::Console::ExecuteCommand(std::format("{:08X}.{}", a->GetFormID(), command).c_str());
					}
				});
			} else if (what == "movetable") {  // movetable <right> <ahead> [turn, degrees]: as in the workshop
				const auto v = Numbers(rest, 3);
				ok = InGame([v]() {
					if (const auto table = g_table.get()) {
						const auto at = Places::ToWorld(table->GetPosition(), table->data.angle.z, { v[0], v[1], 0.0f });
						for (const auto& line : { std::format("setpos x {}", at.x), std::format("setpos y {}", at.y), std::format("setangle z {}", (table->data.angle.z * 57.29578f) + v[2]) }) {
							RE::Console::ExecuteCommand(std::format("{:08X}.{}", table->GetFormID(), line).c_str());
						}
					}
				});
			} else if (what == "scrap") {  // the table goes, as when it is scrapped
				ok = InGame([]() {
					if (const auto table = g_table.get()) {
						table->Disable();
						table->SetDelete(true);
					}
				});
			} else if (what == "stake") {  // stake <n> [caps]: is that what she has in the game, and that what she has left?
				const auto v = Numbers(rest, 2);
				const int  stake = Play::Stake(), caps = Engine::Caps();
				REX::INFO("TEST stake {}, caps {}", stake, caps);
				ok = stake == static_cast<int>(v[0]) && (v[1] <= 0 || caps == static_cast<int>(v[1]));
			} else if (what == "play") {
				const auto v = Numbers(rest, 2);
				bool       started = false;
				ok = InGame([&started, v]() {
					Session::Setup setup;
					if (v[1] > 0) {
						setup.startChips = static_cast<int>(v[1]);
					}
					Session::Speed(v[0] > 0 ? v[0] : 1.0f);
					started = Session::Start(g_table.get().get(), setup);
				});
				ok = ok && started;
			} else if (what == "hand") {
				ok = Until(number(rest.substr(rest.find(' ') + 1)), [&] { return !Session::On() || Session::Rules().Hand() >= static_cast<int>(number(rest)); });
			} else if (what == "over") {
				ok = Until(number(rest), [] { return !Session::On(); });
			} else if (what == "quit") {
				REX::INFO("TEST finished");
				InGame([]() { RE::Console::ExecuteCommand("qqq"); });
				return false;
			} else {
				REX::WARN("TEST unknown step: {}", a_line);
				return true;
			}
			REX::INFO("TEST {} \"{}\" ({:.1f} s)", ok ? "done" : "FAILED", a_line, Platform::NowSeconds() - start);
			if (!ok) {
				LogState();
				InGame([]() { RE::Console::ExecuteCommand("qqq"); });
			}
			return ok;
		}

		void Run(std::vector<std::string> a_steps)
		{
			for (const auto& line : a_steps) {
				if (!Step(line)) {
					return;
				}
			}
		}
	}

	void DataReady() { g_data = true; }

	namespace
	{
		bool g_running = false;  // a test file was found at the start
		bool g_bare = false;     // nothing of the mod but these steps: as if it had been taken out
	}

	bool Running() { return g_running; }
	bool Bare() { return g_bare; }

	void Start()
	{
		std::ifstream file(Platform::PluginDirectory() + "WastelandPoker.test");
		if (!file) {
			return;
		}
		g_running = true;
		std::vector<std::string> steps;
		for (std::string line; std::getline(file, line);) {
			while (!line.empty() && (line.back() == '\r' || line.back() == ' ')) {
				line.pop_back();
			}
			if (!line.empty() && line[0] != '#') {
				steps.push_back(line);
			}
			g_bare = g_bare || line == "bare";
			if (line == "controller") {  // the first line of a test with pad steps: before the game looks for controllers
				REX::INFO("TEST a controller of our own: {}", Platform::PretendPad() ? "yes" : "NO WAY FOUND");
			}
			if (line.starts_with("window ")) {  // window <width> <height>: before the game reads its settings; only for this run
				int w = 0, h = 0;
				std::istringstream(line.substr(7)) >> w >> h;
				REX::INFO("TEST the game's window will be {} x {}: {}", w, h, Platform::GameWindow(w, h) ? "yes" : "NO WAY FOUND");
				// however the game reads them: as soon as its files' own numbers are in, ours take their place (the window is made a second or two later)
				std::thread([w, h]() {
					const std::pair<const char*, int> wanted[]{ { "iSize W:Display", w }, { "iSize H:Display", h }, { "bFull Screen:Display", 0 }, { "bBorderless:Display", 1 } };
					const auto until = std::chrono::steady_clock::now() + 2500ms;
					int        times = 0;
					while (std::chrono::steady_clock::now() < until) {  // without a pause: what the game does with "full screen" follows within a millisecond of reading it
						for (const auto& [name, to] : wanted) {
							const auto one = RE::GetINISetting(name);
							const bool yes = one && one->GetType() == RE::Setting::SETTING_TYPE::kBinary;
							if (one && (yes ? one->GetBinary() != (to != 0) : one->GetInt() != to)) {
								yes ? one->SetBinary(to != 0) : one->SetInt(to);
								++times;
							}
						}
						std::this_thread::yield();
					}
					// another mod (High FPS Physics Fix) asks for the whole screen all the same; at a size the monitor doesn't have the game never got to its main menu
					const auto data = RE::BSGraphics::GetRendererData();
					while (data && !data->renderWindow[0].swapChain && std::chrono::steady_clock::now() < until + 15s) {
						std::this_thread::sleep_for(20ms);
					}
					REX::INFO("TEST the picture: {}", Platform::SwapChainSays(data ? data->renderWindow[0].swapChain : nullptr));
					if (data && data->renderWindow[0].swapChain && w * 10 > h * 18) {  // wider than any mode of this monitor's; it can block the game (07:34), so only then
						Platform::InAWindow(data->renderWindow[0].swapChain);
					}
					std::string is;
					for (const auto& [name, to] : wanted) {
						const auto one = RE::GetINISetting(name);
						is += std::format(" {} {}", name, one ? (one->GetType() == RE::Setting::SETTING_TYPE::kBinary ? static_cast<int>(one->GetBinary()) : one->GetInt()) : -1);
					}
					REX::INFO("TEST the window's numbers were put in {} times:{}; {}; {}", times, is, Platform::GameWindowSays(), Platform::SwapChainSays(data ? data->renderWindow[0].swapChain : nullptr));
				}).detach();
			}
		}
		REX::INFO("TEST run: {} steps", steps.size());
		std::thread(Run, std::move(steps)).detach();
	}
}
