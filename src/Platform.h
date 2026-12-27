#pragma once

// Thin wrappers around Win32 / XInput, compiled in Platform.cpp without the
// CommonLibF4 precompiled header so <Windows.h> never meets RE/ headers.

#include <cstdint>
#include <string>
#include <vector>

namespace Platform
{
	bool Readable(std::uintptr_t a_at, std::size_t a_size);  // may this memory be read; for looking about in tests
	// true while the key is held (GetAsyncKeyState high bit)
	bool KeyDown(int a_vk);

	// true when the game window is the foreground window
	bool GameHasFocus();
	std::string InFront();  // the program whose window is in front, for the tests' log

	// the game's window as it is on the screen, as a .bmp; only while it is in front, so nothing else gets into the picture (test runs)
	bool SaveFramePicture(void* a_swapChain, const std::string& a_file, int a_part = 1);  // the game's own frame, whatever covers the window; waits for the next one
	bool SaveWindowPicture(const std::string& a_file);

	// monotonic seconds (QueryPerformanceCounter)
	double NowSeconds();
	void   Mouse(int a_right, int a_down);    // test runs: the mouse is moved, through Windows
	void   Button(bool a_right, bool a_down);  // test runs: a button of the mouse, the same way
	char   SignOf(unsigned a_key);  // what a key of the keyboard writes ('.', '-'), 0: nothing that could be shown
	std::string Utf8(const std::u16string& a_text);  // empty if it isn't text
	bool        IsUtf8(const std::string& a_text);
	std::string Upper(const std::string& a_text);  // UTF-8, letters of every language
	void   Key(unsigned a_key, bool a_down);  // test runs: a key of the keyboard, as if pressed (Windows' number for it)

	std::string GameWindowSays();
	void        InAWindow(void* a_swapChain);     // it no longer has the screen for itself
	std::string SwapChainSays(void* a_swapChain);  // size, and whether it has the whole screen for itself
	int    Memory();                          // test runs: MB the game uses
	bool   GameWindow(int a_width, int a_height);  // test runs, before the game reads its settings: it gets these instead of what its files say, and writes none back

	// directory that contains this DLL, with trailing separator
	std::string PluginDirectory();

	// INI helpers (Win32 profile API). Read returns a_default when the key is missing.
	bool        IniHasKey(const std::string& a_file, const char* a_section, const char* a_key);
	std::string IniRead(const std::string& a_file, const char* a_section, const char* a_key, const std::string& a_default);
	void        IniWrite(const std::string& a_file, const char* a_section, const char* a_key, const std::string& a_value);

	struct Pad
	{
		bool  connected{ false };
		float leftX{ 0.0f };         // -1..1, deadzone applied
		float leftTrigger{ 0.0f };   // 0..1
		float rightTrigger{ 0.0f };  // 0..1
		bool  a{ false };            // A button (activate)
		bool  b{ false };            // B button (the Pip-Boy: held while riding, the headlight; build 76)
	};

	// test runs: the game's own questions to the controller are answered here (its import table; the real one isn't asked). A hand never holds a stick quite still: 1.5 % to and fro
	bool PretendPad();
	void PadIs(float a_rightX, float a_rightY, float a_leftTrigger, float a_rightTrigger, unsigned a_buttons);
	int  PadAsked();
	// test runs: when each picture is handed to Windows and when it was shown, a line for each when it ends (build\shown.py). a_picture: the picture's number; each made later by so many ms
	std::vector<std::string> WatchFrames(void* a_swapChain, bool a_on, unsigned (*a_picture)() = nullptr, float a_least = 0.0f, float a_most = 0.0f);

	// first connected XInput controller
	Pad ReadPad();
}
