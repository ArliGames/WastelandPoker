#pragma once

// Made by tools/re/old/make_table.py, not by hand. The game's functions and data that this mod uses, by their numbers in the Address Library:
// now = since the update of 2024 (1.10.980 and later), then = before it (1.10.163).
// "template": from LucaDotGit/CommonLibF4 (GPL-3.0). "compared": looked up for this mod by comparing the two versions.

#include <cstdint>

namespace REL::OldIDs
{
	struct Pair
	{
		std::uint64_t now;
		std::uint64_t then;
	};

	inline constexpr std::uint64_t kFirstNew = 2000000;

	inline constexpr Pair kTable[]{
		{ 2188681, 967277 },  // BSPointerHandle::BSPointerHandleManagerInterface::GetSmartPointer, template
		{ 2189587, 405390 },  // ActorValue::Singleton, template
		{ 2192245, 1425657 },  // BSSpinLock::lock, compared
		{ 2192301, 500304 },  // TESDataHandler::CreateReferenceAtLocation, template
		{ 2193874, 1001125 },  // the list of copies of a cloning process emptied (TableTop.cpp), compared
		{ 2193875, 1519805 },  // the list of what is done of a cloning process emptied (TableTop.cpp), compared
		{ 2194525, 781526 },  // NiCamera::BoundInFrustum, template
		{ 2194566, 1330136 },  // GridCellArray::Get, compared
		{ 2194959, 431436 },  // a place in the workshop menu by kind (Workshop.cpp), compared
		{ 2194962, 1468403 },  // a place in the workshop menu by recipe (Workshop.cpp), compared
		{ 2195747, 1379897 },  // hkReferencedObject::RemoveReference, template
		{ 2200263, 434717 },  // TESObjectCELL::Pick, compared
		{ 2200734, 660095 },  // walls off for the free camera (Engine.cpp), compared
		{ 2200939, 333415 },  // TESObjectREFR::GetInventoryObjectCount, template
		{ 2201082, 766937 },  // TESObjectREFR::FindReferenceFor3D, template
		{ 2201126, 1212056 },  // TESObjectREFR::GetDisplayFullName, compared
		{ 2201134, 1049748 },  // TESObjectREFR::SetAngleOnReference, template
		{ 2201147, 753531 },  // TESObjectREFR::ActivateRef, template
		{ 2201196, 1573130 },  // TESObjectREFR::GetHandle, compared
		{ 2201819, 166230 },  // TESActivateEvent::GetEventSource, template
		{ 2201884, 548625 },  // TerminalMenuItemRunEvent::GetEventSource, template
		{ 2202566, 1289825 },  // who uses or has reserved a marker (Engine.cpp), compared
		{ 2202567, 132520 },  // a marker taken into use (Engine.cpp), compared
		{ 2202568, 450280 },  // a marker reserved (Engine.cpp), compared
		{ 2202683, 897287 },  // TESObjectREFR::GetLinkedRef, template
		{ 2202924, 903020 },  // TESWorldSpace::GetSkyCell, compared
		{ 2205201, 652173 },  // TESObjectREFR::ApplyEffectShader, template
		{ 2207107, 1257181 },  // TESNPC::GetSex, compared
		{ 2207789, 1432753 },  // an alias emptied (Engine.cpp), compared
		{ 2207791, 448234 },  // an alias filled (Engine.cpp), compared
		{ 2207810, 688914 },  // TESQuest::GetAliasedRef, compared
		{ 2208288, 992447 },  // TESResponse::GetResponseText, template
		{ 2211747, 337771 },  // whether a furniture may be used (TestMode.cpp), compared
		{ 2214543, 1437197 },  // IAnimationGraphManagerHolder::SetGraphVariableBool, template
		{ 2214742, 858847 },  // PlayerCamera::SetState, template
		{ 2219437, 1176757 },  // PowerArmor::ActorInPowerArmor, template
		{ 2222440, 1163005 },  // SendHUDMessage::ShowHUDMessage, template
		{ 2222443, 1321764 },  // SendHUDMessage::PushHUDMode, template
		{ 2222444, 1495042 },  // SendHUDMessage::PopHUDMode, template
		{ 2223200, 863029 },  // GameMenuBase::CacheShaderFXQuadsForRenderer_Impl, template
		{ 2223201, 65166 },  // GameMenuBase::TransferCachedShaderFXQuadsForRenderer, template
		{ 2223202, 1554334 },  // GameMenuBase::SetViewportRect, template
		{ 2223203, 583584 },  // GameMenuBase::AppendShaderFXInfos, template
		{ 2223204, 1367353 },  // GameMenuBase::SetIsTopButtonBar, template
		{ 2223205, 1274450 },  // GameMenuBase::OnMenuDisplayStateChanged, template
		{ 2227150, 932296 },  // a package chosen (TestMode.cpp), compared
		{ 2227202, 1332891 },  // an actor put into a furniture (Engine.cpp), compared
		{ 2228028, 1569549 },  // BGSSaveLoadManager::GetSaveDirectoryPath, template
		{ 2228080, 1487308 },  // BGSSaveLoadManager::QueueSaveLoadTask, template
		{ 2228200, 1527703 },  // BGSNumericIDIndex::SetNumericID, template
		{ 2228956, 384264 },  // Main::WorldRootCamera, compared
		{ 2229805, 1395257 },  // an actor looks for its package anew (Engine.cpp), compared
		{ 2230668, 526783 },  // bhkPickData::ctor, template
		{ 2231227, 129904 },  // Actor::StopInteractingQuick, template
		{ 2231704, 1446774 },  // AIProcess::SetupSpecialIdle, template
		{ 2231944, 997955 },  // the fading of an actor ended (Engine.cpp EndFade), compared
		{ 2231949, 279642 },  // an actor looks at something (Engine.cpp), compared
		{ 2231955, 691250 },  // an actor stops looking (Engine.cpp), compared
		{ 2234097, 631860 },  // an effect shader ended (Glow.cpp), compared
		{ 2236391, 686648 },  // whether an animation can be loaded (Engine.cpp), compared
		{ 2236622, 747470 },  // bhkPickData::SetStartEnd, template
		{ 2248368, 224913 },  // PlayerCamera::ToggleFreeCameraMode, template
		{ 2248421, 839543 },  // PlayerCamera::QCameraEquals, compared
		{ 2248537, 1061864 },  // Console::ExecuteCommand, template
		{ 2249387, 827678 },  // MenuControls::RegisterHandler, compared
		{ 2249504, 454795 },  // SitWaitMenu::OnExitFurniture, template
		{ 2249651, 1579310 },  // the screen fades (Engine.cpp), compared
		{ 2249707, 1227993 },  // UIUtils::PlayMenuSound, template
		{ 2254291, 500225 },  // Papyrus' Say (Voices.cpp), compared
		{ 2267042, 384073 },  // BSSoundHandle::Play, template
		{ 2267059, 940583 },  // BSSoundHandle::SetFrequency, compared
		{ 2267061, 581557 },  // BSSoundHandle::SetStaticAttenuation, template
		{ 2267064, 1538508 },  // BSSoundHandle::SetPosition, template
		{ 2267105, 1419045 },  // BSAudioManager::GetSoundHandle, template
		{ 2267872, 652767 },  // MemoryManager::Allocate, template
		{ 2267874, 1582181 },  // MemoryManager::Deallocate, template
		{ 2267897, 1573164 },  // BSReadWriteLock::lock_read, compared
		{ 2268720, 1204430 },  // BSStringPool::Entry::Release, template
		{ 2268729, 507142 },  // BSStringPool::GetEntry_char, template
		{ 2269855, 418201 },  // NiObject::CreateClone (TableTop.cpp), compared
		{ 2270344, 109441 },  // NiCamera::WorldPtToScreenPt3, template
		{ 2277770, 1181584 },  // bhkPickData::HasHit, template
		{ 2277771, 476687 },  // bhkPickData::GetHitFraction, template
		{ 2284766, 1519575 },  // UI::RegisterMenu, compared
		{ 2284929, 1182019 },  // UIMessageQueue::AddMessage, compared
		{ 2286078, 788691 },  // GFx::Value::HasMember, template
		{ 2286101, 655847 },  // GFx::Value::Invoke, template
		{ 2286228, 244786 },  // GFx::Value::ObjectAddRef, template
		{ 2286229, 856221 },  // GFx::Value::ObjectRelease, template
		{ 2286589, 1360149 },  // GFx::Value::SetMember, template
		{ 2287021, 544646 },  // BSGFxShaderFXTarget::AppendShaderFXInfos, template
		{ 2287022, 278402 },  // BSGFxShaderFXTarget::EnableShadedBackground, template
		{ 2287027, 876001 },  // BSGFxShaderFXTarget::CreateAndSetFiltersToHUD, template
		{ 2287033, 848563 },  // BSGFxShaderFXTarget::ProcessEvent, template
		{ 2287230, 404814 },  // GFx::Movie::Release, template
		{ 2287327, 1229383 },  // BSGFxDisplayObject::RemoveChild, template
		{ 2287374, 1071829 },  // IMenu::RefreshPlatform, template
		{ 2287379, 937304 },  // IMenu::PassesRenderConditionText, template
		{ 2287392, 1241790 },  // IMenu::ShouldHandleEvent, template
		{ 2287395, 150211 },  // IMenu::ProcessScaleformEvent, template
		{ 2287422, 1526234 },  // BSScaleformManager::LoadMovieImpl, template
		{ 2316284, 1065016 },  // a property's passes cleared (Decks.cpp, TableTop.cpp), compared
		{ 2316285, 706318 },  // BSShaderProperty::SetMaterial, template
		{ 2661402, 226372 },  // TESFullName::SparseFullNameMap, compared
		{ 2661449, 1364497 },  // the end mark of a cloning process (TableTop.cpp), compared
		{ 2661450, 463710 },  // the end mark of a cloning process (TableTop.cpp), compared
		{ 2666440, 1412389 },  // the letter behind the names of copies (TableTop.cpp), compared
		{ 2697802, 1247320 },  // BGSSaveLoadManager::Singleton, template
		{ 2698043, 756304 },  // Main::Singleton, template
		{ 2698044, 1194835 },  // TES::Singleton, template
		{ 2703058, 1321158 },  // BSAudioManager::Singleton, template
		{ 2703179, 1256126 },  // BSTimer::Singleton, template
		{ 2703234, 767844 },  // INIPrefSettingCollection::Singleton, template
		{ 2703475, 895701 },  // how copies are made (TableTop.cpp), compared
		{ 2704108, 791183 },  // INISettingCollection::Singleton, template
		{ 2704429, 1235449 },  // BSGraphics::RenderData::Singleton, template
		{ 2704621, 600795 },  // BSGraphics::State::Singleton, template
		{ 2707105, 578487 },  // UI::MenuMapLock, template
		{ 2707340, 421543 },  // ApplyColorUpdateEvent::GetEventSource, template
		{ 2707353, 939898 },  // Memory::Heap, template
		{ 4471522, 343176 },  // MemoryManager::Singleton, template
		{ 4494126, 1517430 },  // GFx::Value::GetMember, template
		{ 4796064, 1391114 },  // MenuTopicManager::Singleton, template
		{ 4796065, 1171980 },  // PlayerCamera::Singleton, template
		{ 4796078, 1424022 },  // BSTEvent::BSTGlobalEvent::Singleton, template
		{ 4796135, 711558 },  // TESDataHandler::Singleton, template
		{ 4796160, 1569706 },  // ProcessLists::Singleton, template
		{ 4796314, 548587 },  // UI::Singleton, template
		{ 4796375, 520890 },  // MenuControls::Singleton, template
		{ 4796377, 82123 },  // UIMessageQueue::Singleton, template
		{ 4796378, 1444952 },  // Calendar::Singleton, template
		{ 4796465, 422985 },  // TESForm::FormNumericIDMap, template
		{ 4796476, 691815 },  // TESForm::FormNumericIDMapLock, template
		{ 4796889, 106578 },  // BSScaleformManager::Singleton, template
		{ 4797365, 1421138 },  // the workshop menu's root (Workshop.cpp), compared
		{ 4797590, 8308 },  // GameSettingCollection::Singleton, template
		{ 4798212, 303410 },  // PlayerCharacter::Singleton, template
		{ 4799306, 544871 },  // PlayerControls::Singleton, template
		{ 4799307, 325206 },  // ControlMap::Singleton, template
		{ 4807767, 1284221 },  // BSInputDeviceManager::Singleton, template
	};
}
