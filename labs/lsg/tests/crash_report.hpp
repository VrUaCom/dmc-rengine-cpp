#pragma once
// On Windows a test that crashes says only "SegFault", and what it printed last is lost. This names the place.
#ifdef _WIN32
#define NOMINMAX
#include <windows.h>
#include <dbghelp.h>
#undef near
#undef far
#undef small
#include <cstdio>
#pragma comment(lib, "dbghelp")

namespace checks {
inline LONG WINAPI report_crash(EXCEPTION_POINTERS* crash) {
  std::fflush(stdout);
  std::fprintf(stderr, "crash %08lx at %p", crash->ExceptionRecord->ExceptionCode, crash->ExceptionRecord->ExceptionAddress);
  if (crash->ExceptionRecord->NumberParameters > 1) std::fprintf(stderr, ", address %llx", static_cast<unsigned long long>(crash->ExceptionRecord->ExceptionInformation[1]));
  std::fprintf(stderr, "\n");
  const HANDLE process = GetCurrentProcess();
  SymSetOptions(SYMOPT_LOAD_LINES | SYMOPT_UNDNAME);
  SymInitialize(process, nullptr, TRUE);
  CONTEXT now = *crash->ContextRecord;
  STACKFRAME64 frame{};
  frame.AddrPC = {now.Rip, 0, AddrModeFlat}; frame.AddrFrame = {now.Rbp, 0, AddrModeFlat}; frame.AddrStack = {now.Rsp, 0, AddrModeFlat};
  for (int i = 0; i < 24 && StackWalk64(IMAGE_FILE_MACHINE_AMD64, process, GetCurrentThread(), &frame, &now, nullptr, SymFunctionTableAccess64, SymGetModuleBase64, nullptr); ++i) {
    alignas(SYMBOL_INFO) char room[sizeof(SYMBOL_INFO) + 512]{};
    auto* symbol = reinterpret_cast<SYMBOL_INFO*>(room);
    symbol->SizeOfStruct = sizeof(SYMBOL_INFO); symbol->MaxNameLen = 500;
    DWORD64 off = 0; DWORD column = 0;
    IMAGEHLP_LINE64 line{}; line.SizeOfStruct = sizeof line;
    const bool named = SymFromAddr(process, frame.AddrPC.Offset, &off, symbol), placed = SymGetLineFromAddr64(process, frame.AddrPC.Offset, &column, &line);
    std::fprintf(stderr, "  %s %s:%lu\n", named ? symbol->Name : "?", placed ? line.FileName : "?", placed ? line.LineNumber : 0ul);
  }
  std::fflush(stderr);
  return EXCEPTION_EXECUTE_HANDLER;
}
// A crash of a full stack needs some room to be told.
inline const bool kReportsCrashes = [] { ULONG room = 65536; SetThreadStackGuarantee(&room); SetUnhandledExceptionFilter(report_crash); return true; }();
}  // namespace checks
#endif
