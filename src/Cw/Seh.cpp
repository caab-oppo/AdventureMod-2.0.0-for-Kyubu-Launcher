#include "Vorgaben.h"   // zuerst: Vorgaben fuer Windows-Koepfe (Katalogbau ohne -D)
// Cw/Seh.cpp -- siehe Seh.h.
#include "Seh.h"
#include <windows.h>

extern "C" { uint32_t Cw_SehRtlUnwindPtr = 0; }
#define g_rtlUnwind Cw_SehRtlUnwindPtr
namespace {
	volatile LONG g_count = 0;
	bool Ignorable(DWORD c) {
		return c == 0x40010006 || c == 0x4001000A || c == 0x406D1388 || c == EXCEPTION_BREAKPOINT || c == EXCEPTION_SINGLE_STEP;
	}
}

extern "C" void __cdecl Cw_SehResume(Cw::Seh* s, EXCEPTION_RECORD* rec);   // asm, kehrt nicht zurueck

extern "C" EXCEPTION_DISPOSITION __cdecl Cw_SehHandler(EXCEPTION_RECORD* rec, void* frame, CONTEXT*, void*) {
	if (rec->ExceptionFlags & (EXCEPTION_UNWINDING | EXCEPTION_EXIT_UNWIND)) return ExceptionContinueSearch;
	if (Ignorable(rec->ExceptionCode)) return ExceptionContinueSearch;
	Cw::Seh* s = (Cw::Seh*)frame;
	if (!s->linked || !g_rtlUnwind) return ExceptionContinueSearch;
	s->code = rec->ExceptionCode;
	s->address = (uint32_t)(uintptr_t)rec->ExceptionAddress;
	InterlockedIncrement(&g_count);
	Cw_SehResume(s, rec);
	return ExceptionContinueSearch;   // nicht erreicht
}

extern "C" uint32_t Cw_SehRtlUnwind() {
	if (!g_rtlUnwind) {
		HMODULE k = GetModuleHandleA("kernel32.dll");
		FARPROC f = k ? GetProcAddress(k, "RtlUnwind") : nullptr;
		if (!f) { HMODULE n = GetModuleHandleA("ntdll.dll"); f = n ? GetProcAddress(n, "RtlUnwind") : nullptr; }
		g_rtlUnwind = (uint32_t)(uintptr_t)f;
	}
	return g_rtlUnwind;
}

// Cw_SehEnter(s): Register und Ruecksprung sichern, Rahmen in fs:[0] eintragen, 0 liefern.
// Cw_SehResume(s, rec): RtlUnwind bis zu s, s austragen, Register herstellen, mit eax = 1 hinter Cw_SehEnter weiter.
// Nach RtlUnwind darf kein C-Code laufen (ebx/esi/edi koennen 0 sein), deshalb alles in einem Stueck.
asm(R"(
	.text
	.globl _Cw_SehEnter
	.def _Cw_SehEnter; .scl 2; .type 32; .endef
_Cw_SehEnter:
	movl 4(%esp), %eax
	movl %ebx, 8(%eax)
	movl %esi, 12(%eax)
	movl %edi, 16(%eax)
	movl %ebp, 20(%eax)
	leal 4(%esp), %ecx
	movl %ecx, 24(%eax)
	movl (%esp), %ecx
	movl %ecx, 28(%eax)
	pushl %eax
	call _Cw_SehRtlUnwind
	popl %eax
	movl %fs:0, %ecx
	movl %ecx, 0(%eax)
	movl $_Cw_SehHandler, 4(%eax)
	movl %eax, %fs:0
	movl $1, 32(%eax)
	xorl %eax, %eax
	ret

	.globl _Cw_SehResume
	.def _Cw_SehResume; .scl 2; .type 32; .endef
_Cw_SehResume:
	movl 4(%esp), %eax
	movl 8(%esp), %ecx
	pushl $0
	pushl %ecx
	pushl $0
	pushl %eax
	call *_Cw_SehRtlUnwindPtr
	movl 4(%esp), %eax
	movl 0(%eax), %ecx
	movl %ecx, %fs:0
	movl $0, 32(%eax)
	movl 8(%eax), %ebx
	movl 12(%eax), %esi
	movl 16(%eax), %edi
	movl 20(%eax), %ebp
	movl 28(%eax), %ecx
	movl 24(%eax), %esp
	movl $1, %eax
	jmp *%ecx
)");

namespace Cw {
	void Seh::Leave() {
		uint32_t top;
		asm volatile("movl %%fs:0, %0" : "=r"(top));
		if (top == (uint32_t)(uintptr_t)this) {
			uint32_t n = (uint32_t)(uintptr_t)next;
			asm volatile("movl %0, %%fs:0" : : "r"(n) : "memory");
		}
		linked = 0;
	}
	uint32_t SehCount() { return (uint32_t)g_count; }
}
