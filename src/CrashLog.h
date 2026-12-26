#pragma once

// Build 12c: crash logging. A vectored exception handler that, on a fatal-type exception (access violation and the
// like), writes where it happened to our log: the exception, the registers, the call stack from the unwind data, and
// return addresses found on the stack, each as module+offset. It never handles the exception: the game carries on
// exactly as it would have (crashes, or handles it itself). Compiled without the CommonLibF4 PCH (needs <Windows.h>).

namespace CrashLog
{
	using LineFn = void (*)(const char* a_line);  // writes one line to the plugin log (flushed)
	using StateFn = void (*)();                   // logs a line about the plugin's own state

	// installs the handler (first in line at the time of the call); safe to call more than once
	void Install(LineFn a_log, StateFn a_state);
}
