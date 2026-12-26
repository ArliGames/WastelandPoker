#include "Engine.h"
#include "Platform.h"
#include "Try.h"

#include "Forms.h"

namespace Engine
{
	bool ForceRefTo(RE::TESQuest* a_quest, std::uint32_t a_slot, RE::TESObjectREFR* a_ref)
	{
		if (!a_quest || !a_ref) {
			return false;
		}
		using Fn = void (*)(RE::TESQuest*, std::uint32_t, RE::TESObjectREFR*);
		static const REL::Relocation<Fn> fn{ REL::ID(2207791) };
		fn(a_quest, a_slot, a_ref);
		return true;
	}

	void ClearSlot(RE::TESQuest* a_quest, std::uint32_t a_slot)
	{
		if (!a_quest) {
			return;
		}
		using Fn = void (*)(RE::TESQuest*, RE::BGSBaseAlias*);
		static const REL::Relocation<Fn> fn{ REL::ID(2207789) };
		for (const auto alias : a_quest->aliases) {
			if (alias && alias->aliasID == a_slot) {
				fn(a_quest, alias);
			}
		}
	}

	RE::Actor* InSlot(RE::TESQuest* a_quest, std::uint32_t a_slot)
	{
		const auto ref = a_quest ? a_quest->GetAliasedRef(a_slot).get() : nullptr;
		return ref ? ref->As<RE::Actor>() : nullptr;
	}

	void EvaluatePackage(RE::Actor* a_actor, bool a_now, bool a_reset)
	{
		using Fn = void (*)(RE::Actor*, bool, bool);
		static const REL::Relocation<Fn> fn{ REL::ID(2229805) };
		if (a_actor) {
			fn(a_actor, a_now, a_reset);
		}
	}

	bool HasOrder(RE::Actor* a_actor, std::uint32_t a_package)
	{
		const auto now = a_actor && a_actor->currentProcess ? a_actor->currentProcess->currentPackage.package : nullptr;
		return now && now == Forms::Find<RE::TESPackage>(a_package);
	}

	bool SnapInto(RE::Actor* a_actor, RE::TESObjectREFR* a_furniture)
	{
		using Fn = bool (*)(RE::Actor*, RE::TESObjectREFR*);
		static const REL::Relocation<Fn> fn{ REL::ID(2227202) };
		return a_actor && a_furniture && a_actor->Get3D() && a_furniture->Get3D() && fn(a_actor, a_furniture);
	}

	// SnapInto asks for the first free place and then does this
	bool SnapInto(RE::Actor* a_actor, RE::TESObjectREFR* a_furniture, int a_marker)
	{
		return a_actor && a_furniture && a_marker >= 0 && a_actor->Get3D() && a_furniture->Get3D() && a_actor->PutActorInChairBedQuick(a_furniture, static_cast<std::uint32_t>(a_marker));
	}

	// A chair has two lists: who sits in each place (extra data 0x12) and whom each is reserved for (0x7E). Some of the game's own ways to a free place leave the second out (id 2202570 with its last value 1, as
	// SnapInto does; Ghidra, 2026-12-22)
	RE::Actor* UsedBy(RE::TESObjectREFR* a_furniture, int a_marker)
	{
		using Fn = std::uint32_t* (*)(RE::TESObjectREFR*, std::uint32_t*, std::uint32_t, bool);
		static const REL::Relocation<Fn> fn{ REL::ID(2202566) };
		RE::ObjectRefHandle who;
		if (a_furniture && a_furniture->extraList && a_marker >= 0) {
			fn(a_furniture, reinterpret_cast<std::uint32_t*>(&who), static_cast<std::uint32_t>(a_marker), true);
		}
		return AsActor(who);
	}

	bool Use(RE::TESObjectREFR* a_furniture, int a_marker, RE::Actor* a_actor, bool a_on)
	{
		using Fn = bool (*)(RE::TESObjectREFR*, std::uint32_t, RE::TESObjectREFR*, bool, bool);
		static const REL::Relocation<Fn> fn{ REL::ID(2202567) };
		return a_furniture && a_furniture->extraList && a_actor && a_marker >= 0 && fn(a_furniture, static_cast<std::uint32_t>(a_marker), a_actor, a_on, true);
	}

	RE::Actor* ReservedFor(RE::TESObjectREFR* a_furniture, int a_marker)
	{
		using Fn = std::uint32_t* (*)(RE::TESObjectREFR*, std::uint32_t*, std::uint32_t, bool);
		static const REL::Relocation<Fn> fn{ REL::ID(2202566) };  // who sits there or, if nobody does, whom it is reserved for
		RE::ObjectRefHandle who;
		static_assert(sizeof(who) == sizeof(std::uint32_t));
		if (a_furniture && a_furniture->extraList && a_marker >= 0) {
			fn(a_furniture, reinterpret_cast<std::uint32_t*>(&who), static_cast<std::uint32_t>(a_marker), false);
		}
		return AsActor(who);
	}

	bool Reserve(RE::TESObjectREFR* a_furniture, int a_marker, RE::Actor* a_actor, bool a_on)
	{
		using Fn = bool (*)(RE::TESObjectREFR*, std::uint32_t, RE::TESObjectREFR*, bool, bool);
		static const REL::Relocation<Fn> fn{ REL::ID(2202568) };
		return a_furniture && a_furniture->extraList && a_actor && a_marker >= 0 && fn(a_furniture, static_cast<std::uint32_t>(a_marker), a_actor, a_on, false);
	}

	namespace
	{
		// One bone of a BSLookAtModifier (RaiderRootBehavior.hkx, 2026-12-20): which, how many degrees it turns at most, what part of the rest it does per picture
		struct LookBone
		{
			std::uint8_t pad00[0x34];
			float        limit[3], up, down;  // 34
			float        on, off, leadIn[2];  // 48
			std::uint8_t pad58[0x210 - 0x58];
		};
		static_assert(sizeof(LookBone) == 0x210);

		bool IsLook(std::uintptr_t a_at)
		{
			return a_at % 8 == 0 && Platform::Readable(a_at, 0x280) && *reinterpret_cast<std::uintptr_t*>(a_at) == RE::VTABLE::BSLookAtModifier[0].address();
		}

		// The file's look-at parts are shared by everybody who has this behaviour; each running graph makes its own copies and lists them: template, copy (hkbBehaviorGraph +118).
		// Only copies whose bones are their own are handed on. Nothing is taken for granted: what doesn't look as expected is left alone
		template <class F>
		int EachLook(RE::Actor* a_actor, F a_do)
		{
			RE::BSTSmartPointer<RE::BSAnimationGraphManager> manager;
			if (!a_actor || !a_actor->GetAnimationGraphManagerImpl(manager) || !manager || manager->activeGraph >= manager->graph.size()) {
				return 0;
			}
			const auto word = [](std::uintptr_t a_at) { return *reinterpret_cast<std::uintptr_t*>(a_at); };
			const auto graph = reinterpret_cast<std::uintptr_t>(manager->graph[manager->activeGraph].get());
			const auto behavior = graph && Platform::Readable(graph, 0x250) ? word(graph + 0x248) : 0;
			if (!behavior || behavior % 8 || !Platform::Readable(behavior, 0x120) || word(behavior) != RE::VTABLE::hkbBehaviorGraph[0].address()) {
				return 0;
			}
			const auto map = word(behavior + 0x118);
			if (!map || map % 8 || !Platform::Readable(map, 0x10)) {
				return 0;
			}
			const auto pairs = word(map);
			const auto last = *reinterpret_cast<std::int32_t*>(map + 0xC);  // how many places there are, less one
			if (last < 0 || last > 0xFFFF || ((last + 1) & last) || !pairs || pairs % 8 || !Platform::Readable(pairs, (last + 1) * 16ull)) {
				return 0;
			}
			int found = 0;
			for (std::int32_t i = 0; i <= last; ++i) {
				const auto shared = word(pairs + i * 16ull), own = word(pairs + i * 16ull + 8);
				if (shared == own || !IsLook(shared) || !IsLook(own)) {
					continue;
				}
				const auto from = word(shared + 0x270), to = word(own + 0x270);
				const auto n = *reinterpret_cast<std::int32_t*>(own + 0x278);
				if (from != to && n == 4 && *reinterpret_cast<std::int32_t*>(shared + 0x278) == 4 && Platform::Readable(from, 4 * sizeof(LookBone)) && Platform::Readable(to, 4 * sizeof(LookBone))) {
					a_do(reinterpret_cast<const LookBone*>(from), reinterpret_cast<LookBone*>(to));
					++found;
				}
			}
			return found;
		}
	}

	bool HeadTurns(RE::Actor* a_actor, float a_degrees, float a_gain, float a_up, bool a_neckUp)
	{
		static constexpr float all[]{ 0.0f, 0.08f, 0.34f, 0.58f }, neckUp[]{ 0.0f, 0.0f, 0.42f, 0.58f };  // lower back, chest, neck, head
		const auto&            share = a_neckUp ? neckUp : all;
		const int found = EachLook(a_actor, [&](const LookBone* a_from, LookBone* a_to) {
			for (int i = 0; i < 4; ++i) {
				const float most = a_degrees * share[i];
				for (int k = 0; k < 3; ++k) {
					a_to[i].limit[k] = a_degrees > 0.0f ? std::min(most, a_from[i].limit[k]) : a_from[i].limit[k];
				}
				a_to[i].up = a_degrees > 0.0f ? std::min(a_up * share[i], a_from[i].up) : a_from[i].up;
				a_to[i].down = a_degrees > 0.0f ? 0.0f : a_from[i].down;  // never lower than the pose holds it: else a head sinks by 10 to 25 degrees while it turns to somebody (heads2, heads3)
				a_to[i].on = a_degrees > 0.0f ? std::min(a_gain, a_from[i].on) : a_from[i].on;
				a_to[i].off = a_degrees > 0.0f ? std::min(a_gain, a_from[i].off) : a_from[i].off;
			}
		});
		return found > 0;
	}

	std::string HeadSays(RE::Actor* a_actor)
	{
		std::string all;
		EachLook(a_actor, [&](const LookBone* a_from, LookBone* a_to) {
			all += std::format(" [head {:.1f} of {:.0f} degrees, {:.3f} of {:.3f} a picture; neck {:.1f} of {:.0f}]", a_to[3].limit[0], a_from[3].limit[0], a_to[3].on, a_from[3].on, a_to[2].limit[0], a_from[2].limit[0]);
		});
		return all;
	}

	// A pose played by the plugin switches the head's following off (heads2, 2026-12-20): until here a look was asked for and nothing but the eyes did it
	void HeadFollows(RE::Actor* a_actor, bool a_follows)
	{
		if (a_actor) {
			a_actor->SetGraphVariableBool("bAllowHeadTracking", a_follows);
		}
	}

	void LookAt(RE::Actor* a_actor, RE::TESObjectREFR* a_target)
	{
		using Fn = void (*)(RE::AIProcess*, RE::Actor*, RE::TESObjectREFR*);
		static const REL::Relocation<Fn> fn{ REL::ID(2231949) };
		if (a_actor && a_actor->currentProcess && a_target) {
			fn(a_actor->currentProcess, a_actor, a_target);
		}
	}

	void StopLooking(RE::Actor* a_actor)
	{
		using Fn = void (*)(RE::AIProcess*, RE::Actor*);
		static const REL::Relocation<Fn> fn{ REL::ID(2231955) };
		if (a_actor && a_actor->currentProcess) {
			fn(a_actor->currentProcess, a_actor);
		}
	}

	bool Event(RE::Actor* a_actor, const char* a_event)
	{
		return a_actor && a_actor->NotifyAnimationGraphImpl(a_event);
	}

	bool PlayIdle(RE::Actor* a_actor, RE::TESIdleForm* a_idle)
	{
		return a_actor && a_idle && a_actor->currentProcess && a_actor->currentProcess->PlayIdle(*a_actor, a_idle, nullptr);
	}

	// The game reads an animation's file when it is asked for, on another thread. The request lies in a list; once a picture (rva 1368420) those whose file is there are moved to a second one, and with the next update of
	// that body its movement begins (1368670). This is the game's own question whether a file is still in one of the two (E140B0, 1413682E0; decompiled 2026-12-25, 1.11.240). Until that day another list was asked,
	// the behaviours a body has (graph +3A0), which never says so: where the file took a picture longer, in Vault 88 nearly always, the hand was sent ahead before its movement had begun (hand1, hand2)
	bool Loads(RE::Actor* a_actor)
	{
		const auto high = a_actor && a_actor->currentProcess ? a_actor->currentProcess->high : nullptr;
		using Fn = bool (*)(RE::Actor*, const RE::BSFixedString*);
		static const REL::Relocation<Fn> fn{ REL::ID(2236391) };
		return high && !high->loadingDynamicIdleFilename.empty() && fn(a_actor, &high->loadingDynamicIdleFilename);
	}

	// In steps, as if so many pictures had gone by: an animation asked for begins with the first and comes in with the next
	void Forward(RE::Actor* a_actor, float a_seconds)
	{
		constexpr float kStep = 0.05f;
		for (float t = 0.0f; a_actor && a_actor->Get3D(false) && t < a_seconds; t += kStep) {
			a_actor->UpdateAnimation(kStep);
		}
	}

	RE::SIT_SLEEP_STATE Sitting(RE::Actor* a_actor)
	{
		return a_actor ? a_actor->DoGetSitSleepState() : RE::SIT_SLEEP_STATE::kNormal;
	}

	RE::TESObjectREFR* FurnitureOf(RE::Actor* a_actor)
	{
		const auto high = a_actor && a_actor->currentProcess ? a_actor->currentProcess->middleHigh : nullptr;
		if (!high) {
			return nullptr;
		}
		const auto in = high->occupiedFurniture.get();
		return in ? in.get() : high->currentFurniture.get().get();
	}

	int MarkerOf(RE::Actor* a_actor)
	{
		const auto high = a_actor && a_actor->currentProcess ? a_actor->currentProcess->middleHigh : nullptr;
		if (!high) {
			return -1;
		}
		return static_cast<int>(high->occupiedFurniture.get() ? high->occupiedFurnitureMarkerID : high->currentFurniture.get() ? high->currentFurnitureMarkerID : 0xFFFFFFFF);
	}

	RE::Actor* AsActor(const RE::ObjectRefHandle& a_handle)
	{
		const auto ref = a_handle.get();
		return ref ? ref->As<RE::Actor>() : nullptr;
	}

	RE::ObjectRefHandle HandleOf(RE::TESObjectREFR* a_ref)
	{
		return a_ref ? a_ref->GetHandle() : RE::ObjectRefHandle{};
	}

	RE::TESObjectREFR* Place(RE::TESBoundObject* a_what, const RE::NiPoint3& a_at, float a_heading, bool a_persist)
	{
		const auto player = RE::PlayerCharacter::GetSingleton();
		const auto cell = player ? player->GetParentCell() : nullptr;
		if (!a_what || !cell) {
			return nullptr;
		}
		RE::NEW_REFR_DATA data;
		data.location = a_at;
		data.direction = { 0.0f, 0.0f, a_heading };
		data.object = a_what;
		data.interior = cell->IsInterior() ? cell : nullptr;
		data.world = cell->IsInterior() ? nullptr : cell->worldSpace;
		data.forcePersist = a_persist;
		data.clearStillLoadingFlag = true;
		return RE::TESDataHandler::GetSingleton()->CreateReferenceAtLocation(data).get().get();
	}

	void PutAt(RE::Actor* a_actor, const RE::NiPoint3& a_at, float a_heading)
	{
		if (a_actor) {
			a_actor->SetAngleOnReference({ 0.0f, 0.0f, a_heading });
			a_actor->SetPosition(a_at, true);
			a_actor->Update3DPosition(true);
		}
	}

	void GetUp(RE::Actor* a_actor)
	{
		if (a_actor) {
			a_actor->StopInteractingQuick(true, true, true);
		}
	}

	namespace
	{
		RE::TESBoundObject* CapsObject() { return static_cast<RE::TESBoundObject*>(RE::TESForm::GetFormByID(0x0000000F)); }
	}

	int Caps()
	{
		const auto player = RE::PlayerCharacter::GetSingleton();
		const auto caps = CapsObject();
		return player && caps ? static_cast<int>(player->GetInventoryObjectCount(caps)) : 0;
	}

	void GiveCaps(int a_count)
	{
		const auto player = RE::PlayerCharacter::GetSingleton();
		const auto caps = CapsObject();
		if (player && caps && a_count > 0) {
			player->AddObjectToContainer(caps, nullptr, a_count, nullptr, RE::ITEM_REMOVE_REASON::kNone);
			REX::INFO("caps: {} given, {} now", a_count, Caps());
		}
	}

	void TakeCaps(int a_count)
	{
		const auto player = RE::PlayerCharacter::GetSingleton();
		const auto caps = CapsObject();
		if (player && caps && a_count > 0) {
			RE::TESObjectREFR::RemoveItemData what(caps, a_count);
			what.reason = RE::ITEM_REMOVE_REASON::kNone;
			player->RemoveItem(what);
			REX::INFO("caps: {} taken, {} now", a_count, Caps());
		}
	}

	// The console's "tcl" for one thing (its handler is at 5E4770): a flag on what is loaded of him, gone when his 3D goes.
	// The body's own "no simulation" flag wasn't enough: both robots were pushed out of their chairs (robotsit1, 2026-12-20)
	void Firm(RE::Actor* a_actor, bool a_on)
	{
		using Fn = void (*)(RE::TESObjectREFR*, bool);
		static const REL::Relocation<Fn> fn{ REL::ID(2200734) };
		if (a_actor) {
			fn(a_actor, a_on);
		}
	}

	namespace
	{
		float g_fov{ 0.0f };     // hers, while a camera of ours has another
		bool  g_outside{ false };  // she was looking through her own eyes before
	}

	// The game draws her body only in the view from behind her; the free camera keeps what was there when it began (cam0, 2026-12-20: her chair was empty)
	bool SeenFromOutside(bool a_on)
	{
		const auto camera = RE::PlayerCamera::GetSingleton();
		const auto to = camera ? camera->cameraStates[a_on ? RE::CameraState::k3rdPerson : RE::CameraState::kFirstPerson].get() : nullptr;
		// the idle camera too, which comes after two minutes without a key
		const bool inside = camera && (camera->QCameraEquals(RE::CameraState::kFirstPerson) || camera->QCameraEquals(RE::CameraState::kAutoVanity));
		if (!to || (a_on ? !Try::body || !inside : !g_outside)) {
			return false;
		}
		camera->SetState(to);
		g_outside = a_on;
		REX::INFO("the view changes to {}", a_on ? "outside" : "her own eyes");
		return true;
	}

	// The game fades her out when its own view comes too close to her, as behind a chair at a table, and fades her in after a load. It goes on with that only in its own views:
	// under our camera it stood still, and her chair stayed empty (4 of 7 times in gone1, and after a load in gone2, 2026-12-20). So it is ended once, when our camera takes over,
	// with the game's own function for that (RVA D0B410: the value to 1, the state to normal, then Actor::UpdateAlpha; without the last her body kept the fade it had)
	// Papyrus' Game.FadeOutGame (its native, rva 1121750) only hands its values on to this function, which sends the fader menu its message (rva 1082EB0; the game's waiting and
	// sleeping call it too): fading out, black, how long, stay black, after how long; the last three are what the native always gives
	void Fade(bool a_out, float a_seconds)
	{
		using Fn = void (*)(bool, bool, float, bool, float, void*, bool, std::uint32_t);
		static const REL::Relocation<Fn> fn{ REL::ID(2249651) };
		fn(a_out, true, a_seconds, a_out, 0.0f, nullptr, true, 0);
		REX::INFO("the screen fades {} ({:.1f} s)", a_out ? "to black" : "in", a_seconds);
	}

	void EndFade(RE::Actor* a_actor)
	{
		using Fn = void (*)(RE::AIProcess*, RE::Actor*);
		using State = RE::HighProcessData::FADE_STATE;
		static const REL::Relocation<Fn> fn{ REL::ID(2231944) };
		const auto process = a_actor ? a_actor->currentProcess : nullptr;
		const auto high = process ? process->high : nullptr;
		if (high && (high->fadeState == State::kIn || high->fadeState == State::kOut)) {
			REX::INFO("the game was fading her {} and had got to {:.2f}: ended", high->fadeState == State::kIn ? "in" : "out", high->fadeAlpha);
			fn(process, a_actor);
		}
	}

	// Before every picture the game's free camera, the one we use, turns itself by what the game's look control has taken in (rva 1022B60: PlayerControls' lookInputVec times the time the picture took), and that
	// came on top of where we had put it: nothing with the mouse, whose news we keep, but the stick gets there all the same. Held right over, 42 to 60 pixels, up to 33 more or less from one picture to the next
	// (pad2, 2026-12-22; Arli, builds 29 and 30: "still very jittery. If moved slowly it was relatively smooth"). So that control is off as long as the view is ours, as those for walking are (Play.cpp)
	void Looking(bool a_on)
	{
		static bool off = false;
		const auto  pc = RE::PlayerControls::GetSingleton();
		const auto  handler = pc ? reinterpret_cast<std::byte*>(pc->lookHandler) : nullptr;
		if (!handler || off == !a_on || *reinterpret_cast<void**>(handler + 0x10) != &pc->data) {
			return;
		}
		reinterpret_cast<RE::BSInputEventUser*>(handler)->inputEventHandlingEnabled = a_on;
		pc->data.lookInputVec = { 0.0f, 0.0f };
		off = !a_on;
		REX::INFO("the game's look control is {}", a_on ? "on" : "off: the view is our camera's");
	}

	// Where the game has worked out beforehand what can be seen from where (previs: Vault 88, not a settlement whose old things have been scrapped), it leaves out loose things nearer to the camera than what it doesn't draw
	// anyway (15) and fPreVisCameraBufferNear (16) together (rva 21B44C0). Her cards are held 19 away: the hand came up without them (Arli, 2026-12-25; bare3, bare6). While the view is ours that addition is 0
	void SeesNear(bool a_on)
	{
		static bool  on = false;
		static float was = 0.0f;
		if (on == a_on) {
			return;
		}
		const auto settings = RE::INISettingCollection::GetSingleton();
		const auto more = settings ? settings->GetSetting("fPreVisCameraBufferNear:General") : nullptr;
		if (!more) {
			return;
		}
		if (a_on) {
			was = more->GetFloat();
		}
		more->SetFloat(a_on ? 0.0f : was);
		on = a_on;
		REX::INFO("loose things near the camera are {}: {:.0f}", a_on ? "drawn everywhere" : "the game's affair again", more->GetFloat());
	}

	void CameraTo(const RE::NiPoint3& a_from, const RE::NiPoint3& a_at, float a_fov)
	{
		const auto camera = RE::PlayerCamera::GetSingleton();
		if (!camera) {
			return;
		}
		const auto state = camera->cameraStates[RE::CameraState::kFree].get();
		const auto free = static_cast<RE::FreeCameraState*>(state);
		if (!free) {
			return;
		}
		if (camera->currentState.get() != state) {
			// The game draws her body some frames after the change to its own view from outside; ours takes over as soon as it does. Much later is no good either:
			// the game's view fades her out when it is close to her, as in a chair at a table (own1, own2, 2026-12-20)
			const auto body = RE::PlayerCharacter::GetSingleton()->Get3D(false);
			if (SeenFromOutside(true) || (CameraComes() && body && body->GetAppCulled())) {
				return;  // until the next call
			}
			camera->ToggleFreeCameraMode(false);
			EndFade(RE::PlayerCharacter::GetSingleton());
			REX::INFO("our camera takes over");
		}
		// where the camera is, the game takes in with the next frame, how wide it sees at once: the width waits a call, or there is one picture of the old place seen in the new width (cards1, 22:30)
		static float next = 0.0f;
		a_fov = std::exchange(next, a_fov);
		if (a_fov > 0.0f) {
			if (g_fov <= 0.0f) {
				g_fov = camera->worldFOV;
			}
			camera->worldFOV = a_fov;
		} else if (g_fov > 0.0f) {
			camera->worldFOV = g_fov;
			g_fov = 0.0f;
		}
		Looking(!Try::lookOff);
		SeesNear(Try::seesNear);
		const auto  d = a_at - a_from;
		const float flat = std::sqrt(d.x * d.x + d.y * d.y);
		static float up = 0.0f, round = 0.0f;
		Try::besidesUp = std::remainder(free->rotation.x - up, 6.28318531f);
		Try::besides = std::remainder(free->rotation.y - round, 6.28318531f);
		static RE::NiPoint3 put{};
		if (const auto by = free->translation - put; Try::trace && by.Length() > 0.0005f) {
			REX::INFO("MOVED besides ours: {:.3f} {:.3f} {:.3f}; up and down {:.2f} {:.2f}", by.x, by.y, by.z, free->upDown.x, free->upDown.y);
		}
		put = free->translation = a_from;
		free->rotation.x = up = -std::atan2(d.z, flat);  // down is more
		free->rotation.y = round = std::atan2(d.x, d.y);
	}

	void DrawBody(bool a_on)
	{
		static bool hidden = false;
		const auto  me = RE::PlayerCharacter::GetSingleton();
		const auto  body = me ? me->Get3D(false) : nullptr;
		if (a_on && !hidden) {
			return;  // whatever else hides her is the game's affair
		}
		if (body && body->GetAppCulled() == a_on) {
			body->SetAppCulled(!a_on);
		}
		hidden = !a_on;
	}

	float CameraWidth()
	{
		const auto camera = RE::PlayerCamera::GetSingleton();
		return g_fov > 0.0f || !camera ? g_fov : camera->worldFOV;
	}

	// The game's own setting (Fallout4.ini knows it too). Whoever walks up to speak to her stops at her back, the table being in the way in front, and the answers come only while she looks at him:
	// with a real mouse she got no further than 90 degrees (talk7, 2026-12-21)
	void LookBehind(bool a_on)
	{
		static float was = 0.0f;
		const auto   limit = RE::GetINISetting("fFirstPersonSittingAngleLimit:Camera");
		if (!limit || a_on == (was > 0.0f)) {
			return;
		}
		if (a_on) {
			was = std::max(0.1f, limit->GetFloat());
		}
		limit->SetFloat(a_on ? std::max(was, 3.14159265f) : std::exchange(was, 0.0f));  // radians
		REX::INFO("from her chair she can look {:.0f} degrees round", limit->GetFloat() * 57.29578f);
	}

	// The menu closes first; the game's camera for conversations (near faces, narrow, the rest blurred) goes a little later and takes width and blur with it.
	// Ours took over in between, and the table stayed narrow and blurred (talk5, 2026-12-21)
	bool Talking()
	{
		const auto ui = RE::UI::GetSingleton();
		const auto camera = RE::PlayerCamera::GetSingleton();
		return (ui && ui->GetMenuOpen("DialogueMenu")) || (camera && camera->QCameraEquals(RE::CameraState::kDialogue));
	}

	bool CameraComes()
	{
		const auto camera = RE::PlayerCamera::GetSingleton();
		return g_outside && camera && camera->QCameraEquals(RE::CameraState::k3rdPerson);
	}

	void CameraBack()
	{
		Looking(true);
		SeesNear(false);
		const auto camera = RE::PlayerCamera::GetSingleton();
		if (camera && g_fov > 0.0f) {
			camera->worldFOV = g_fov;
			g_fov = 0.0f;
		}
		if (camera && camera->currentState.get() == camera->cameraStates[RE::CameraState::kFree].get()) {
			camera->ToggleFreeCameraMode(false);
			SeenFromOutside(false);
		}
	}
}
