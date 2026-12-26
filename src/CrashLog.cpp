// Build 12c crash logging (see CrashLog.h). Kept to plain C-style code: the parts that read memory that may be bad run
// under __try/__except, which can't sit in a function with C++ objects that need unwinding.

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <Windows.h>

#include <atomic>
#include <cstdarg>
#include <cstdint>
#include <cstdio>

#include "CrashLog.h"

namespace CrashLog
{
	namespace
	{
		constexpr int kMaxReports = 4;  // detailed reports per session; later ones are only counted

		LineFn           g_log = nullptr;
		StateFn          g_state = nullptr;
		PVOID            g_handle = nullptr;
		std::atomic<int> g_reports{ 0 };
		thread_local bool t_inHandler = false;

		bool FatalType(DWORD a_code)
		{
			switch (a_code) {
			case EXCEPTION_ACCESS_VIOLATION:
			case EXCEPTION_ILLEGAL_INSTRUCTION:
			case EXCEPTION_PRIV_INSTRUCTION:
			case EXCEPTION_INT_DIVIDE_BY_ZERO:
			case EXCEPTION_STACK_OVERFLOW:
			case EXCEPTION_ARRAY_BOUNDS_EXCEEDED:
			case EXCEPTION_IN_PAGE_ERROR:
			case EXCEPTION_DATATYPE_MISALIGNMENT:
			case 0xC0000374:  // heap corruption
			case 0xC0000409:  // stack buffer overrun / fast fail
				return true;
			default:
				return false;
			}
		}

		const char* CodeName(DWORD a_code)
		{
			switch (a_code) {
			case EXCEPTION_ACCESS_VIOLATION: return "access violation";
			case EXCEPTION_ILLEGAL_INSTRUCTION: return "illegal instruction";
			case EXCEPTION_PRIV_INSTRUCTION: return "privileged instruction";
			case EXCEPTION_INT_DIVIDE_BY_ZERO: return "integer divide by zero";
			case EXCEPTION_STACK_OVERFLOW: return "stack overflow";
			case EXCEPTION_ARRAY_BOUNDS_EXCEEDED: return "array bounds exceeded";
			case EXCEPTION_IN_PAGE_ERROR: return "in-page error";
			case EXCEPTION_DATATYPE_MISALIGNMENT: return "datatype misalignment";
			case 0xC0000374: return "heap corruption";
			case 0xC0000409: return "stack buffer overrun";
			default: return "exception";
			}
		}

		// "address module+offset", or just the address when it isn't inside a loaded module
		void Describe(std::uintptr_t a_addr, char* a_out, std::size_t a_size)
		{
			HMODULE mod = nullptr;
			if (a_addr && GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
							  reinterpret_cast<LPCSTR>(a_addr), &mod) &&
				mod) {
				char        path[MAX_PATH]{};
				const DWORD len = GetModuleFileNameA(mod, path, MAX_PATH);
				const char* name = path;
				for (DWORD i = 0; i < len; ++i) {
					if (path[i] == '\\' || path[i] == '/') {
						name = path + i + 1;
					}
				}
				std::snprintf(a_out, a_size, "%016llX %s+%llX", static_cast<unsigned long long>(a_addr), name,
					static_cast<unsigned long long>(a_addr - reinterpret_cast<std::uintptr_t>(mod)));
			} else {
				std::snprintf(a_out, a_size, "%016llX", static_cast<unsigned long long>(a_addr));
			}
		}

		bool IsCode(std::uintptr_t a_addr)
		{
			if (a_addr < 0x10000) {
				return false;
			}
			MEMORY_BASIC_INFORMATION mbi{};
			if (!VirtualQuery(reinterpret_cast<LPCVOID>(a_addr), &mbi, sizeof(mbi)) || mbi.State != MEM_COMMIT || mbi.Type != MEM_IMAGE) {
				return false;
			}
			return (mbi.Protect & (PAGE_EXECUTE | PAGE_EXECUTE_READ | PAGE_EXECUTE_READWRITE | PAGE_EXECUTE_WRITECOPY)) != 0;
		}

		// call stack from the unwind data (x64), on a copy of the context
		int Walk(CONTEXT a_ctx, std::uintptr_t* a_out, int a_max)
		{
			int n = 0;
			__try {
				while (n < a_max && a_ctx.Rip) {
					a_out[n++] = a_ctx.Rip;
					DWORD64     imageBase = 0;
					const auto  fn = RtlLookupFunctionEntry(a_ctx.Rip, &imageBase, nullptr);
					if (fn) {
						PVOID   handlerData = nullptr;
						DWORD64 establisher = 0;
						RtlVirtualUnwind(UNW_FLAG_NHANDLER, imageBase, a_ctx.Rip, fn, &a_ctx, &handlerData, &establisher, nullptr);
					} else {
						a_ctx.Rip = *reinterpret_cast<const DWORD64*>(a_ctx.Rsp);  // leaf function
						a_ctx.Rsp += 8;
					}
				}
			} __except (EXCEPTION_EXECUTE_HANDLER) {
			}
			return n;
		}

		// values on the stack that point into a module's code (likely return addresses; some are stale)
		int Scan(std::uintptr_t a_rsp, std::uintptr_t* a_out, int a_max)
		{
			int n = 0;
			__try {
				const auto* p = reinterpret_cast<const std::uintptr_t*>(a_rsp);
				for (int i = 0; i < 2048 && n < a_max; ++i) {
					if (IsCode(p[i])) {
						a_out[n++] = p[i];
					}
				}
			} __except (EXCEPTION_EXECUTE_HANDLER) {
			}
			return n;
		}

		void Line(const char* a_fmt, ...)
		{
			char    buf[512];
			va_list args;
			va_start(args, a_fmt);
			std::vsnprintf(buf, sizeof(buf), a_fmt, args);
			va_end(args);
			if (g_log) {
				g_log(buf);
			}
		}

		void Report(EXCEPTION_POINTERS* a_ep, int a_index)
		{
			const EXCEPTION_RECORD* er = a_ep->ExceptionRecord;
			const CONTEXT*          c = a_ep->ContextRecord;
			char                    where[160];
			Describe(reinterpret_cast<std::uintptr_t>(er->ExceptionAddress), where, sizeof(where));

			char detail[96] = "";
			if (er->ExceptionCode == EXCEPTION_ACCESS_VIOLATION && er->NumberParameters >= 2) {
				const ULONG_PTR op = er->ExceptionInformation[0];
				std::snprintf(detail, sizeof(detail), ": %s %016llX", op == 0 ? "read of" : op == 1 ? "write to" : op == 8 ? "execute at" : "access to",
					static_cast<unsigned long long>(er->ExceptionInformation[1]));
			}
			Line("CRASH LOG %d/%d: %s (%08lX)%s at %s, thread %lu. If the game closed right after this, this is the crash.",
				a_index, kMaxReports, CodeName(er->ExceptionCode), er->ExceptionCode, detail, where, GetCurrentThreadId());
			if (er->ExceptionCode == EXCEPTION_STACK_OVERFLOW) {
				return;  // little stack left for more
			}
			Line("  rax %016llX rbx %016llX rcx %016llX rdx %016llX", c->Rax, c->Rbx, c->Rcx, c->Rdx);
			Line("  rsi %016llX rdi %016llX rbp %016llX rsp %016llX", c->Rsi, c->Rdi, c->Rbp, c->Rsp);
			Line("  r8  %016llX r9  %016llX r10 %016llX r11 %016llX", c->R8, c->R9, c->R10, c->R11);
			Line("  r12 %016llX r13 %016llX r14 %016llX r15 %016llX", c->R12, c->R13, c->R14, c->R15);

			std::uintptr_t frames[40];
			const int      nf = Walk(*c, frames, 40);
			Line("  call stack (%d frames, from the unwind data):", nf);
			for (int i = 0; i < nf; ++i) {
				Describe(frames[i], where, sizeof(where));
				Line("    [%2d] %s", i, where);
			}
			std::uintptr_t found[32];
			const int      ns = Scan(c->Rsp, found, 32);
			Line("  code addresses on the stack (%d, newest first; some are stale):", ns);
			for (int i = 0; i < ns; ++i) {
				Describe(found[i], where, sizeof(where));
				Line("    %s", where);
			}
			if (g_state) {
				g_state();
			}
		}

		LONG CALLBACK Handler(EXCEPTION_POINTERS* a_ep)
		{
			if (!a_ep || !a_ep->ExceptionRecord || !FatalType(a_ep->ExceptionRecord->ExceptionCode) || t_inHandler) {
				return EXCEPTION_CONTINUE_SEARCH;
			}
			const int index = g_reports.fetch_add(1) + 1;
			if (index > kMaxReports) {
				return EXCEPTION_CONTINUE_SEARCH;
			}
			t_inHandler = true;
			Report(a_ep, index);
			t_inHandler = false;
			return EXCEPTION_CONTINUE_SEARCH;  // never handled here: the game goes on as it would have
		}
	}

	void Install(LineFn a_log, StateFn a_state)
	{
		g_log = a_log;
		g_state = a_state;
		if (g_handle) {
			RemoveVectoredExceptionHandler(g_handle);  // re-added below so it's first in line again
		}
		g_handle = AddVectoredExceptionHandler(1, Handler);
		Line("crash logging %s (fatal-type exceptions are written here with their call stack; the first %d per session)",
			g_handle ? "on" : "FAILED to install", kMaxReports);
	}
}
