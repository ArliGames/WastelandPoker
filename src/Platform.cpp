// Compiled WITHOUT the precompiled header (see CMakeLists.txt).
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <mutex>
#include <Windows.h>
#include <Xinput.h>
#include <d3d11.h>
#include <dxgi.h>
#include <Psapi.h>

#include "Platform.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <random>
#include <thread>
#include <vector>

namespace Platform
{
	bool Readable(std::uintptr_t a_at, std::size_t a_size)
	{
		MEMORY_BASIC_INFORMATION m{};
		return a_at > 0x10000 && VirtualQuery(reinterpret_cast<LPCVOID>(a_at), &m, sizeof(m)) && m.State == MEM_COMMIT && !(m.Protect & (PAGE_NOACCESS | PAGE_GUARD)) && a_at + a_size <= reinterpret_cast<std::uintptr_t>(m.BaseAddress) + m.RegionSize;
	}

	int Memory()
	{
		PROCESS_MEMORY_COUNTERS_EX m{};
		return ::K32GetProcessMemoryInfo(::GetCurrentProcess(), reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&m), sizeof(m)) ? static_cast<int>(m.PrivateUsage >> 20) : -1;
	}

	namespace
	{
		int g_width{ 0 }, g_height{ 0 };
		std::atomic<int> g_asked{ 0 }, g_given{ 0 };
		decltype(&::GetPrivateProfileStringA) g_read{ nullptr };

		DWORD WINAPI Read(LPCSTR a_section, LPCSTR a_key, LPCSTR a_default, LPSTR a_out, DWORD a_size, LPCSTR a_file)
		{
			const auto is = [&](const char* a_name) { return a_key && _stricmp(a_key, a_name) == 0; };
			++g_asked;
			const int  v = is("iSize W") ? g_width : is("iSize H") ? g_height : is("bFull Screen") ? 0 : is("bBorderless") ? 1 : -1;
			if (v >= 0 && a_out && a_size > 8) {
				++g_given;
				return static_cast<DWORD>(std::snprintf(a_out, a_size, "%d", v));
			}
			return g_read(a_section, a_key, a_default, a_out, a_size, a_file);
		}

		decltype(&::GetPrivateProfileIntA) g_readInt{ nullptr };

		UINT WINAPI ReadInt(LPCSTR a_section, LPCSTR a_key, INT a_default, LPCSTR a_file)
		{
			const auto is = [&](const char* a_name) { return a_key && _stricmp(a_key, a_name) == 0; };
			++g_asked;
			const int v = is("iSize W") ? g_width : is("iSize H") ? g_height : is("bFull Screen") ? 0 : is("bBorderless") ? 1 : -1;
			if (v >= 0) {
				++g_given;
				return static_cast<UINT>(v);
			}
			return g_readInt(a_section, a_key, a_default, a_file);
		}

		BOOL WINAPI Written(LPCSTR, LPCSTR, LPCSTR, LPCSTR) { return TRUE; }  // nothing of such a run gets into the player's files
	}

	void InAWindow(void* a_swapChain) { static_cast<IDXGISwapChain*>(a_swapChain)->SetFullscreenState(FALSE, nullptr); }

	std::string SwapChainSays(void* a_swapChain)
	{
		const auto chain = static_cast<IDXGISwapChain*>(a_swapChain);
		DXGI_SWAP_CHAIN_DESC d{};
		if (!chain || FAILED(chain->GetDesc(&d))) {
			return "no picture yet";
		}
		BOOL full = FALSE;
		chain->GetFullscreenState(&full, nullptr);
		RECT r{};
		::GetWindowRect(d.OutputWindow, &r);
		return std::to_string(d.BufferDesc.Width) + " x " + std::to_string(d.BufferDesc.Height) + (d.Windowed ? " in a window" : " not in a window") + (full ? ", the whole screen" : "") + ", at " + std::to_string(r.left) + " " + std::to_string(r.top) + " " +
			std::to_string(r.right) + " " + std::to_string(r.bottom);
	}

	std::string GameWindowSays() { return std::to_string(g_asked.load()) + " settings read, " + std::to_string(g_given.load()) + " of them ours"; }

	bool GameWindow(int a_width, int a_height)
	{
		g_width = a_width;
		g_height = a_height;
		const auto base = reinterpret_cast<std::uintptr_t>(::GetModuleHandleW(nullptr));
		const auto dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(base);
		const auto nt = reinterpret_cast<const IMAGE_NT_HEADERS*>(base + dos->e_lfanew);
		const auto kernel = ::GetModuleHandleW(L"kernel32.dll");
		const auto read = reinterpret_cast<std::uintptr_t>(::GetProcAddress(kernel, "GetPrivateProfileStringA")), write = reinterpret_cast<std::uintptr_t>(::GetProcAddress(kernel, "WritePrivateProfileStringA"));
		const auto readInt = reinterpret_cast<std::uintptr_t>(::GetProcAddress(kernel, "GetPrivateProfileIntA"));
		g_read = reinterpret_cast<decltype(g_read)>(read);
		g_readInt = reinterpret_cast<decltype(g_readInt)>(readInt);
		int found = 0;
		for (auto d = reinterpret_cast<const IMAGE_IMPORT_DESCRIPTOR*>(base + nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT].VirtualAddress); d->FirstThunk; ++d) {
			for (auto t = reinterpret_cast<IMAGE_THUNK_DATA*>(base + d->FirstThunk); t->u1.Function; ++t) {
				const auto to = t->u1.Function == read ? reinterpret_cast<std::uintptr_t>(&Read) : t->u1.Function == write ? reinterpret_cast<std::uintptr_t>(&Written) : t->u1.Function == readInt ? reinterpret_cast<std::uintptr_t>(&ReadInt) : 0;
				DWORD      old = 0;
				if (to && ::VirtualProtect(&t->u1.Function, 8, PAGE_READWRITE, &old)) {
					found += t->u1.Function == read ? 1 : t->u1.Function == write ? 2 : 0;
					t->u1.Function = to;
					::VirtualProtect(&t->u1.Function, 8, old, &old);
				}
			}
		}
		return found == 3;
	}

	bool KeyDown(int a_vk)
	{
		return (::GetAsyncKeyState(a_vk) & 0x8000) != 0;
	}

	bool GameHasFocus()
	{
		const HWND fg = ::GetForegroundWindow();
		if (!fg) {
			return false;
		}
		DWORD pid = 0;
		::GetWindowThreadProcessId(fg, &pid);
		return pid == ::GetCurrentProcessId();
	}

	std::string InFront()
	{
		const HWND fg = ::GetForegroundWindow();
		DWORD      pid = 0;
		if (!fg || !::GetWindowThreadProcessId(fg, &pid)) {
			return "no window";
		}
		char       name[MAX_PATH]{};
		DWORD      size = MAX_PATH;
		const auto process = ::OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
		const bool known = process && ::QueryFullProcessImageNameA(process, 0, name, &size);
		if (process) {
			::CloseHandle(process);
		}
		const std::string path = known ? name : "not to be read";
		return path.substr(path.find_last_of('\\') + 1);
	}

	bool SaveWindowPicture(const std::string& a_file)
	{
		const HWND window = ::GetForegroundWindow();
		DWORD      owner = 0;
		::GetWindowThreadProcessId(window, &owner);
		RECT r{};
		if (owner != ::GetCurrentProcessId() || !::GetClientRect(window, &r) || r.right <= 0 || r.bottom <= 0) {
			return false;
		}
		POINT at{ 0, 0 };
		::ClientToScreen(window, &at);
		const HDC     screen = ::GetDC(nullptr);
		const HDC     memory = ::CreateCompatibleDC(screen);
		const HBITMAP bitmap = ::CreateCompatibleBitmap(screen, r.right, r.bottom);
		const HGDIOBJ before = ::SelectObject(memory, bitmap);
		bool          ok = ::BitBlt(memory, 0, 0, r.right, r.bottom, screen, at.x, at.y, SRCCOPY) != FALSE;
		::SelectObject(memory, before);
		BITMAPINFOHEADER info{ sizeof(BITMAPINFOHEADER), r.right, r.bottom, 1, 24, BI_RGB };
		const std::size_t line = (static_cast<std::size_t>(r.right) * 3 + 3) & ~std::size_t{ 3 };
		std::vector<char> pixels(line * r.bottom);
		ok = ok && ::GetDIBits(memory, bitmap, 0, static_cast<UINT>(r.bottom), pixels.data(), reinterpret_cast<BITMAPINFO*>(&info), DIB_RGB_COLORS) == r.bottom;
		::DeleteObject(bitmap);
		::DeleteDC(memory);
		::ReleaseDC(nullptr, screen);
		std::FILE* f = nullptr;
		if (!ok || ::fopen_s(&f, a_file.c_str(), "wb") != 0 || !f) {
			return false;
		}
		BITMAPFILEHEADER head{ 0x4D42, static_cast<DWORD>(14 + 40 + pixels.size()), 0, 0, 14 + 40 };
		ok = std::fwrite(&head, 14, 1, f) == 1 && std::fwrite(&info, 40, 1, f) == 1 && std::fwrite(pixels.data(), pixels.size(), 1, f) == 1;
		std::fclose(f);
		return ok;
	}

	// The frame itself, as the game hands it to Windows: a picture even when something covers the game (a screen saver, 2026-12-20). Only in test runs.
	namespace
	{
		using PresentFn = HRESULT(STDMETHODCALLTYPE*)(IDXGISwapChain*, UINT, UINT);
		PresentFn        g_present{ nullptr };
		std::atomic_int  g_wanted{ 0 };  // 1 asked for, 2 saved, -1 failed
		std::string      g_file;
		UINT             g_part{ 1 };    // 2: every second pixel of every second line

		bool SaveFrame(IDXGISwapChain* a_chain, const std::string& a_file)
		{
			ID3D11Texture2D *frame = nullptr, *copy = nullptr;
			ID3D11Device*        device = nullptr;
			ID3D11DeviceContext* context = nullptr;
			bool                 ok = false;
			if (SUCCEEDED(a_chain->GetBuffer(0, __uuidof(ID3D11Texture2D), reinterpret_cast<void**>(&frame))) && SUCCEEDED(a_chain->GetDevice(__uuidof(ID3D11Device), reinterpret_cast<void**>(&device)))) {
				device->GetImmediateContext(&context);
				D3D11_TEXTURE2D_DESC d{};
				frame->GetDesc(&d);
				d.Usage = D3D11_USAGE_STAGING;
				d.BindFlags = d.MiscFlags = 0;
				d.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
				D3D11_MAPPED_SUBRESOURCE m{};
				const bool ten = d.Format == DXGI_FORMAT_R10G10B10A2_UNORM, blue = d.Format == DXGI_FORMAT_B8G8R8A8_UNORM || d.Format == DXGI_FORMAT_B8G8R8A8_UNORM_SRGB;
				if (d.SampleDesc.Count == 1 && SUCCEEDED(device->CreateTexture2D(&d, nullptr, &copy))) {
					context->CopyResource(copy, frame);
					if (SUCCEEDED(context->Map(copy, 0, D3D11_MAP_READ, 0, &m))) {
						const UINT        wide = d.Width / g_part, high = d.Height / g_part;
						const std::size_t line = (static_cast<std::size_t>(wide) * 3 + 3) & ~std::size_t{ 3 };
						std::vector<char> pixels(line * high);
						for (UINT y = 0; y < high; ++y) {
							const auto* from = static_cast<const unsigned char*>(m.pData) + static_cast<std::size_t>(m.RowPitch) * y * g_part;
							auto*       to = pixels.data() + line * (high - 1 - y);
							for (UINT x = 0; x < wide; ++x, from += 4 * g_part, to += 3) {
								if (ten) {
									const auto v = *reinterpret_cast<const UINT*>(from);
									to[0] = static_cast<char>(v >> 22 & 255), to[1] = static_cast<char>(v >> 12 & 255), to[2] = static_cast<char>(v >> 2 & 255);
								} else {
									to[0] = static_cast<char>(from[blue ? 0 : 2]), to[1] = static_cast<char>(from[1]), to[2] = static_cast<char>(from[blue ? 2 : 0]);
								}
							}
						}
						context->Unmap(copy, 0);
						BITMAPINFOHEADER info{ sizeof(BITMAPINFOHEADER), static_cast<LONG>(wide), static_cast<LONG>(high), 1, 24, BI_RGB };
						BITMAPFILEHEADER head{ 0x4D42, static_cast<DWORD>(14 + 40 + pixels.size()), 0, 0, 14 + 40 };
						std::FILE*       f = nullptr;
						if (::fopen_s(&f, a_file.c_str(), "wb") == 0 && f) {
							ok = std::fwrite(&head, 14, 1, f) == 1 && std::fwrite(&info, 40, 1, f) == 1 && std::fwrite(pixels.data(), pixels.size(), 1, f) == 1;
							std::fclose(f);
						}
					}
				}
			}
			for (IUnknown* u : std::initializer_list<IUnknown*>{ copy, frame, context, device }) {
				if (u) {
					u->Release();
				}
			}
			return ok;
		}

		struct Shown
		{
			double        at;
			unsigned      picture;
			UINT          number, refresh;  // which picture was the last to be shown, and with which refresh of the screen
			double        shownAt;
			UINT          interval;
			HRESULT       told;
			UINT          before;  // how many were handed over before this one
			bool          saved;
		};
		std::atomic_bool   g_watches{ false };
		std::atomic<float> g_least{ 0.0f }, g_most{ 0.0f };
		std::atomic<unsigned (*)()> g_picture{ nullptr };
		std::mutex         g_shownLock;
		std::vector<Shown> g_shown;

		void Watch(IDXGISwapChain* a_chain, UINT a_interval)
		{
			static std::minstd_rand random{ 11 };
			if (const float most = g_most, least = g_least; most > 0.0f) {
				for (const double end = NowSeconds() + std::uniform_real_distribution<double>(least, most)(random) * 0.001; NowSeconds() < end;) {
					::YieldProcessor();
				}
			}
			const auto            picture = g_picture.load();
			DXGI_FRAME_STATISTICS s{};
			const HRESULT         told = a_chain->GetFrameStatistics(&s);
			UINT                  before = 0;
			a_chain->GetLastPresentCount(&before);
			LARGE_INTEGER f{};
			::QueryPerformanceFrequency(&f);
			const std::scoped_lock lock(g_shownLock);
			g_shown.push_back({ NowSeconds(), picture ? picture() : 0, s.PresentCount, s.PresentRefreshCount, static_cast<double>(s.SyncQPCTime.QuadPart) / static_cast<double>(f.QuadPart), a_interval, told, before, g_wanted == 1 });
		}

		HRESULT STDMETHODCALLTYPE Present(IDXGISwapChain* a_chain, UINT a_interval, UINT a_flags)
		{
			if (g_watches && !(a_flags & DXGI_PRESENT_TEST)) {
				Watch(a_chain, a_interval);
			}
			if (g_wanted == 1 && !(a_flags & DXGI_PRESENT_TEST)) {
				g_wanted = SaveFrame(a_chain, g_file) ? 2 : -1;
			}
			return g_present(a_chain, a_interval, a_flags);
		}
	}

	namespace
	{
		bool Watches(void* a_swapChain)  // our function in place of the one that hands a picture over
		{
			static std::mutex      one;
			const std::scoped_lock lock(one);
			if (a_swapChain && !g_present) {
				void** table = *static_cast<void***>(a_swapChain);
				DWORD  was = 0;
				if (!::VirtualProtect(&table[8], sizeof(void*), PAGE_READWRITE, &was)) {
					return false;
				}
				g_present = reinterpret_cast<PresentFn>(table[8]);
				table[8] = reinterpret_cast<void*>(&Present);
				::VirtualProtect(&table[8], sizeof(void*), was, &was);
			}
			return a_swapChain != nullptr;
		}
	}

	std::vector<std::string> WatchFrames(void* a_swapChain, bool a_on, unsigned (*a_picture)(), float a_least, float a_most)
	{
		std::vector<std::string> lines;
		if (a_on && !Watches(a_swapChain)) {
			return lines;
		}
		g_picture = a_picture;
		g_least = a_least;
		g_most = a_on ? a_most : 0.0f;
		if (g_watches.exchange(a_on) && !a_on) {
			const std::scoped_lock lock(g_shownLock);
			for (const auto& s : g_shown) {
				lines.push_back(std::format("SHOWN {} {:.3f} {} {} {:.3f} {} {:08X} {} {}", s.picture, s.at * 1000.0, s.number, s.refresh, s.shownAt * 1000.0, s.interval, static_cast<unsigned>(s.told), s.before, s.saved ? 1 : 0));
			}
			g_shown.clear();
		}
		return lines;
	}

	bool SaveFramePicture(void* a_swapChain, const std::string& a_file, int a_part)
	{
		static std::mutex      one;  // a film and a picture at the same time: the second changed the size while the first was being copied (turns1, 2026-12-20)
		const std::scoped_lock lock(one);
		if (!Watches(a_swapChain)) {
			return false;
		}
		g_file = a_file;
		g_part = static_cast<UINT>(a_part);
		g_wanted = 1;
		for (int i = 0; i < 1500 && g_wanted == 1; ++i) {
			std::this_thread::sleep_for(std::chrono::milliseconds(2));
		}
		return g_wanted.exchange(0) == 2;
	}

	char SignOf(unsigned a_key)
	{
		const auto sign = MapVirtualKeyA(a_key, MAPVK_VK_TO_CHAR) & 0x7FFFFFFF;
		return sign > ' ' && sign < 0x7F ? static_cast<char>(sign) : '\0';
	}

	std::string Utf8(const std::u16string& a_text)
	{
		const auto wide = reinterpret_cast<const wchar_t*>(a_text.data());
		const int  many = a_text.empty() ? 0 : ::WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, wide, static_cast<int>(a_text.size()), nullptr, 0, nullptr, nullptr);
		std::string said(static_cast<std::size_t>(std::max(many, 0)), '\0');
		if (many > 0) {
			::WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, wide, static_cast<int>(a_text.size()), said.data(), many, nullptr, nullptr);
		}
		return said;
	}

	bool IsUtf8(const std::string& a_text)
	{
		return a_text.empty() || ::MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, a_text.data(), static_cast<int>(a_text.size()), nullptr, 0) > 0;
	}

	std::string Upper(const std::string& a_text)
	{
		const int many = a_text.empty() ? 0 : ::MultiByteToWideChar(CP_UTF8, 0, a_text.data(), static_cast<int>(a_text.size()), nullptr, 0);
		if (many <= 0) {
			return a_text;
		}
		std::wstring wide(static_cast<std::size_t>(many), L'\0');
		::MultiByteToWideChar(CP_UTF8, 0, a_text.data(), static_cast<int>(a_text.size()), wide.data(), many);
		std::u16string high(wide.size(), u'\0');  // as many letters as before, without LCMAP_LINGUISTIC_CASING
		return ::LCMapStringEx(LOCALE_NAME_INVARIANT, LCMAP_UPPERCASE, wide.data(), many, reinterpret_cast<wchar_t*>(high.data()), many, nullptr, nullptr, 0) > 0 ? Utf8(high) : a_text;
	}

	void Key(unsigned a_key, bool a_down)
	{
		if (!GameHasFocus()) {
			return;  // never into another window
		}
		INPUT in{};
		in.type = INPUT_KEYBOARD;
		in.ki.wVk = static_cast<WORD>(a_key);
		in.ki.wScan = static_cast<WORD>(MapVirtualKeyA(a_key, MAPVK_VK_TO_VSC));
		in.ki.dwFlags = (a_down ? 0 : KEYEVENTF_KEYUP) | ((a_key >= VK_PRIOR && a_key <= VK_DOWN) || a_key == VK_INSERT || a_key == VK_DELETE ? KEYEVENTF_EXTENDEDKEY : 0);  // the arrows, not the number pad's
		SendInput(1, &in, sizeof(in));
	}

	void Mouse(int a_right, int a_down)
	{
		if (!GameHasFocus()) {
			return;
		}
		INPUT in{};
		in.type = INPUT_MOUSE;
		in.mi.dx = a_right;
		in.mi.dy = a_down;
		in.mi.dwFlags = MOUSEEVENTF_MOVE;
		SendInput(1, &in, sizeof(in));
	}

	void Button(bool a_right, bool a_down)
	{
		if (!GameHasFocus()) {
			return;
		}
		INPUT in{};
		in.type = INPUT_MOUSE;
		in.mi.dwFlags = a_right ? (a_down ? MOUSEEVENTF_RIGHTDOWN : MOUSEEVENTF_RIGHTUP) : (a_down ? MOUSEEVENTF_LEFTDOWN : MOUSEEVENTF_LEFTUP);
		SendInput(1, &in, sizeof(in));
	}

	double NowSeconds()
	{
		static const double freq = [] {
			LARGE_INTEGER f{};
			::QueryPerformanceFrequency(&f);
			return static_cast<double>(f.QuadPart);
		}();
		LARGE_INTEGER c{};
		::QueryPerformanceCounter(&c);
		return static_cast<double>(c.QuadPart) / freq;
	}

	std::string PluginDirectory()
	{
		HMODULE self = nullptr;
		::GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
			reinterpret_cast<LPCSTR>(&PluginDirectory), &self);
		char buf[MAX_PATH]{};
		const DWORD len = ::GetModuleFileNameA(self, buf, MAX_PATH);
		std::string path(buf, len);
		const auto slash = path.find_last_of("\\/");
		return slash == std::string::npos ? std::string{} : path.substr(0, slash + 1);
	}

	bool IniHasKey(const std::string& a_file, const char* a_section, const char* a_key)
	{
		char buf[16]{};
		::GetPrivateProfileStringA(a_section, a_key, "\x01", buf, sizeof(buf), a_file.c_str());
		return !(buf[0] == '\x01' && buf[1] == '\0');
	}

	std::string IniRead(const std::string& a_file, const char* a_section, const char* a_key, const std::string& a_default)
	{
		std::vector<char> buf(256);
		::GetPrivateProfileStringA(a_section, a_key, a_default.c_str(), buf.data(), static_cast<DWORD>(buf.size()), a_file.c_str());
		return std::string(buf.data());
	}

	void IniWrite(const std::string& a_file, const char* a_section, const char* a_key, const std::string& a_value)
	{
		::WritePrivateProfileStringA(a_section, a_key, a_value.c_str(), a_file.c_str());
	}

	namespace
	{
		std::atomic<float>    g_padX{ 0.0f }, g_padY{ 0.0f }, g_padLeft{ 0.0f }, g_padRight{ 0.0f };
		std::atomic<unsigned> g_padButtons{ 0 };
		std::atomic<int>      g_padAsked{ 0 };

		DWORD WINAPI PadState(DWORD a_which, XINPUT_STATE* a_state)
		{
			if (a_which != 0 || !a_state) {
				return ERROR_DEVICE_NOT_CONNECTED;
			}
			static std::minstd_rand random{ 7 };
			const auto stick = [](float a_v) { return a_v == 0.0f ? SHORT{ 0 } : static_cast<SHORT>(32767.0f * std::fmax(-1.0f, std::fmin(1.0f, a_v + std::uniform_real_distribution<float>(-0.015f, 0.015f)(random)))); };
			*a_state = {};
			a_state->dwPacketNumber = static_cast<DWORD>(++g_padAsked);
			a_state->Gamepad.wButtons = static_cast<WORD>(g_padButtons.load());
			a_state->Gamepad.bLeftTrigger = static_cast<BYTE>(255.0f * g_padLeft);
			a_state->Gamepad.bRightTrigger = static_cast<BYTE>(255.0f * g_padRight);
			a_state->Gamepad.sThumbRX = stick(g_padX);
			a_state->Gamepad.sThumbRY = stick(g_padY);
			return ERROR_SUCCESS;
		}

		DWORD WINAPI PadCan(DWORD a_which, DWORD, XINPUT_CAPABILITIES* a_can)
		{
			if (a_which != 0 || !a_can) {
				return ERROR_DEVICE_NOT_CONNECTED;
			}
			*a_can = {};
			a_can->Type = XINPUT_DEVTYPE_GAMEPAD;
			a_can->SubType = XINPUT_DEVSUBTYPE_GAMEPAD;
			return ERROR_SUCCESS;
		}
	}

	bool PretendPad()
	{
		const auto base = reinterpret_cast<std::byte*>(::GetModuleHandleW(nullptr));
		const auto pe = reinterpret_cast<const IMAGE_NT_HEADERS64*>(base + reinterpret_cast<const IMAGE_DOS_HEADER*>(base)->e_lfanew);
		int        found = 0;
		for (auto one = reinterpret_cast<const IMAGE_IMPORT_DESCRIPTOR*>(base + pe->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT].VirtualAddress); one->Name; ++one) {
			if (::_strnicmp(reinterpret_cast<const char*>(base + one->Name), "xinput", 6) != 0) {
				continue;
			}
			const auto names = reinterpret_cast<const IMAGE_THUNK_DATA64*>(base + one->OriginalFirstThunk);
			const auto at = reinterpret_cast<IMAGE_THUNK_DATA64*>(base + one->FirstThunk);
			for (int i = 0; names[i].u1.Ordinal; ++i) {
				const auto number = IMAGE_SNAP_BY_ORDINAL64(names[i].u1.Ordinal) ? IMAGE_ORDINAL64(names[i].u1.Ordinal) : 0;  // the game asks for them by number: 2 the state, 4 what it can do
				DWORD      was = 0;
				if ((number == 2 || number == 4) && ::VirtualProtect(&at[i], sizeof(at[i]), PAGE_READWRITE, &was)) {
					at[i].u1.Function = number == 2 ? reinterpret_cast<ULONGLONG>(&PadState) : reinterpret_cast<ULONGLONG>(&PadCan);
					::VirtualProtect(&at[i], sizeof(at[i]), was, &was);
					++found;
				}
			}
		}
		return found == 2;
	}

	void PadIs(float a_rightX, float a_rightY, float a_leftTrigger, float a_rightTrigger, unsigned a_buttons)
	{
		g_padX = a_rightX;
		g_padY = a_rightY;
		g_padLeft = a_leftTrigger;
		g_padRight = a_rightTrigger;
		g_padButtons = a_buttons;
	}

	int PadAsked() { return g_padAsked; }

	Pad ReadPad()
	{
		Pad pad;
		for (DWORD i = 0; i < XUSER_MAX_COUNT; ++i) {
			XINPUT_STATE st{};
			if (::XInputGetState(i, &st) != ERROR_SUCCESS) {
				continue;
			}
			pad.connected = true;
			float x = static_cast<float>(st.Gamepad.sThumbLX) / 32767.0f;
			constexpr float dz = static_cast<float>(XINPUT_GAMEPAD_LEFT_THUMB_DEADZONE) / 32767.0f;
			if (std::fabs(x) < dz) {
				x = 0.0f;
			} else {
				x = (x > 0.0f ? x - dz : x + dz) / (1.0f - dz);
			}
			pad.leftX = std::fmax(-1.0f, std::fmin(1.0f, x));
			auto trig = [](BYTE v) {
				return v < XINPUT_GAMEPAD_TRIGGER_THRESHOLD ? 0.0f : static_cast<float>(v - XINPUT_GAMEPAD_TRIGGER_THRESHOLD) / (255.0f - XINPUT_GAMEPAD_TRIGGER_THRESHOLD);
			};
			pad.leftTrigger = trig(st.Gamepad.bLeftTrigger);
			pad.rightTrigger = trig(st.Gamepad.bRightTrigger);
			pad.a = (st.Gamepad.wButtons & XINPUT_GAMEPAD_A) != 0;
			pad.b = (st.Gamepad.wButtons & XINPUT_GAMEPAD_B) != 0;
			break;
		}
		return pad;
	}
}
