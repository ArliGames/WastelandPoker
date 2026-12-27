#include "Sounds.h"

#include "Forms.h"
#include "Platform.h"
#include "Settings.h"
#include "Try.h"

namespace Sounds
{
	namespace
	{
		constexpr std::uint32_t kCapsDown = 0x0007FBB3, kCapsUp = 0x0007FBB2, kClip = 0x001D3311, kBook = 0x001EC1D5;  // ITMBottlecapsDownx, ITMBottlecapsUpx, PHYClipboardL, PHYPaperBookL
		constexpr int kTossQuieter = 850, kShuffleQuieter = 800;  // about 3 dB under the caps of a call (Arli, 2026-12-27: "a slightly lower volume than the caps"); at 500 a toss was as loud as they are (sound5)
		constexpr int kTapQuieter = 600;  // hundredths of a decibel; not heard in the game yet
		std::array<std::pair<std::uint32_t, double>, 4> g_last{ { { kCapsDown, -9.0 }, { kCapsUp, -9.0 }, { kClip, -9.0 }, { kBook, -9.0 } } };

		bool Heard(RE::BGSSoundDescriptorForm* a_form, std::uint32_t a_which, const RE::NiPoint3& a_where, int a_quieter, float a_pitch, bool a_tell = true)
		{
			const auto audio = RE::BSAudioManager::GetSingleton();
			RE::BSSoundHandle sound;
			if (!a_form || !audio || !audio->GetSoundHandle(sound, static_cast<RE::BSISoundDescriptor*>(a_form), 0.0f, 0x10)) {
				REX::INFO("no sound {:08X}", a_which);
				return false;
			}
			sound.SetPosition(a_where);
			sound.SetStaticAttenuation(static_cast<std::uint16_t>(a_quieter));
			if (a_pitch != 1.0f) {
				sound.SetFrequency(a_pitch);
			}
			const bool plays = sound.Play();
			if (a_tell || !plays) {
				REX::INFO("sound {:08X}, {:.1f} dB quieter, pitch {:.3f}{}", a_which, a_quieter / 100.0f, a_pitch, plays ? "" : ": it doesn't play");
			}
			return plays;
		}

		// Arli's own recordings (tools\sound\cards.py): any of ten tosses for one card, any of four pieces of the shuffle for all of them. Two cards may land at almost the same moment, so nothing is left out here
		void Cards(std::uint32_t a_which, const RE::NiPoint3& a_where, int a_quieter)
		{
			static std::mt19937 dice{ std::random_device{}() };
			std::uniform_real_distribution<float> pitch(0.95f, 1.06f), softer(0.0f, 200.0f);
			Heard(Forms::Find<RE::BGSSoundDescriptorForm>(a_which), a_which, a_where, a_quieter + static_cast<int>(softer(dice)), pitch(dice));
		}

		// Arli's own recording: one file for each tap of the finger, any of six; the two of one check differ a little too, as in the recording: the second is softer
		void Tap(const RE::NiPoint3& a_where)
		{
			static std::mt19937 dice{ std::random_device{}() };
			static double       last = -9.0;
			const double        now = Platform::NowSeconds();
			const bool          second = now - last < 0.6;
			last = now;
			std::uniform_real_distribution<float> pitch(0.95f, 1.06f), softer(0.0f, 250.0f);
			Heard(Forms::Find<RE::BGSSoundDescriptorForm>(Forms::kTapSound), Forms::kTapSound, a_where, kTapQuieter + static_cast<int>(softer(dice)) + (second ? 150 : 0), pitch(dice));
		}

		void Play(std::uint32_t a_which, const RE::NiPoint3& a_where, int a_quieter, float a_pitch = 1.0f)  // a_quieter: hundredths of a decibel
		{
			const auto now = Platform::NowSeconds();
			for (auto& [id, at] : g_last) {
				if (id == a_which) {
					if (now - at < (id == kClip || id == kBook ? 0.15 : 0.25)) {
						return;  // the same twice within a moment sounds like a fault
					}
					at = now;
				}
			}
			Heard(RE::TESForm::GetFormByID<RE::BGSSoundDescriptorForm>(a_which), a_which, a_where, a_quieter, a_pitch);
		}
	}

	void Door(std::uint32_t a_which, const RE::NiPoint3& a_where, int a_quieter, float a_pitch, bool a_tell) { Heard(Forms::Find<RE::BGSSoundDescriptorForm>(a_which), a_which, a_where, a_quieter, a_pitch, a_tell); }

	void Hear(std::uint32_t a_which, const RE::NiPoint3& a_where, int a_quieter, float a_pitch) { Play(a_which, a_where, a_quieter, a_pitch); }

	void At(Kind a_kind, const RE::NiPoint3& a_where)
	{
		const int way = Try::sounds;
		if (way <= 0) {
			return;
		}
		// Measured from the playing camera (sound3, 2026-12-21, tools\sound\heard.py): the game's coins (PHYCoinLSD, PHYCoinHSD) can't be heard from there even at full level, these can: the quietest is about 13 dB over the background
		switch (a_kind) {
		case Kind::kLittle:
			Play(kCapsDown, a_where, 1900, 1.15f);
			break;
		case Kind::kMore:
			Play(kCapsDown, a_where, 1400);
			break;
		case Kind::kAll:
			Play(kCapsDown, a_where, 900);
			break;
		case Kind::kPot:
			Play(kCapsUp, a_where, 1700);
			break;
		case Kind::kWon:
			Play(kCapsUp, a_where, 1000);
			break;
		case Kind::kCard:
			// Until build 57 two of the game's sounds took turns, one of them the turning of a page; in build 58 only its short tap of paper (PHYPaperMagazineL, 1EC667)
			if (way == 2) {
				Cards(Forms::kTossSound, a_where, kTossQuieter);
			}
			break;
		case Kind::kShuffle:
			if (way == 2) {
				Cards(Forms::kShuffleSound, a_where, kShuffleQuieter);
			}
			break;
		case Kind::kTap:
			if (way == 2) {
				switch (Try::knock) {
				case 1: Play(kClip, a_where, 1300); break;
				case 2: Play(kClip, a_where, 1300, 0.7f); break;
				case 3: Play(kBook, a_where, 0, 0.85f); break;
				case 4: Tap(a_where); break;
				default: break;
				}
			}
			break;
		}
	}
}
