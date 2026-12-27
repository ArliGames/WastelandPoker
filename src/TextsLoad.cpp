#include "Texts.h"

#include <fstream>

namespace Texts
{
	void LoadFile(const std::string& a_path, const std::string& a_what)
	{
		std::ifstream in(a_path, std::ios::binary);
		if (!in) {
			Take({});
			REX::INFO("texts: {}, no {}: English", a_what, a_path);
			return;
		}
		const std::string all{ std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>() };
		const auto        read = Take(all);
		if (!read.understood) {
			REX::INFO("texts: {} can't be read. Save it as UTF-16 LE or as UTF-8; until then it is English", a_path);
			return;
		}
		REX::INFO("texts: {}, {}: {} of {} texts", a_what, a_path, read.used, static_cast<int>(Id::kAll));
		for (const auto& w : read.wrong) {  // for whoever translates
			REX::INFO("texts: {}", w);
		}
		if (!read.missing.empty() && read.used > 0) {
			std::string some;
			for (std::size_t i = 0; i < read.missing.size() && i < 40; ++i) {
				some += (i ? ", " : "") + read.missing[i];
			}
			REX::INFO("texts: not in it, so English: {}{}", some, read.missing.size() > 40 ? ", ..." : "");
		}
	}

	void Load()
	{
		const auto        setting = RE::GetINISetting("sLanguage:General");
		const std::string language{ setting ? setting->GetString() : "" };  // en, de, ru, ptbr, ...
		const bool        fit = !language.empty() && language.size() < 12 && std::ranges::all_of(language, [](char c) { return std::isalnum(static_cast<unsigned char>(c)); });
		const auto        name = fit ? language : std::string("en");
		LoadFile("Data\\Interface\\Translations\\WastelandPoker_" + name + ".txt", "the game's language is " + name);
	}
}
