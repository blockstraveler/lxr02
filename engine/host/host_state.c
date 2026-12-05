/*
 * host_state.c - save/restore the complete mutable state of the engine.
 * See shim/host_sections.h. Deliberately NOT built with that header, so the
 * bookkeeping below is not itself part of the swapped state. GPL-3.0-only.
 */
#include <string.h>
#include <stdint.h>
#include "host_state.h"

#if defined(__APPLE__)
extern char lxr_data_start[] __asm("section$start$__DATA$__lxr_data");
extern char lxr_data_end[]   __asm("section$end$__DATA$__lxr_data");
extern char lxr_bss_start[]  __asm("section$start$__DATA$__lxr_bss");
extern char lxr_bss_end[]    __asm("section$end$__DATA$__lxr_bss");
#elif defined(__ELF__)
extern char __start_lxr_data[] __attribute__((weak));
extern char __stop_lxr_data[]  __attribute__((weak));
extern char __start_lxr_bss[]  __attribute__((weak));
extern char __stop_lxr_bss[]   __attribute__((weak));
#define lxr_data_start __start_lxr_data
#define lxr_data_end   __stop_lxr_data
#define lxr_bss_start  __start_lxr_bss
#define lxr_bss_end    __stop_lxr_bss
#else
#error "unsupported object format"
#endif

static size_t dsz(void) { return (lxr_data_start && lxr_data_end) ? (size_t)(lxr_data_end - lxr_data_start) : 0; }
static size_t bsz(void) { return (lxr_bss_start  && lxr_bss_end)  ? (size_t)(lxr_bss_end  - lxr_bss_start)  : 0; }

size_t host_state_size(void) { return dsz() + bsz(); }

int host_state_contains(const void *p)
{
	const char *c = (const char *)p;
	return (dsz() && c >= lxr_data_start && c < lxr_data_end) ||
	       (bsz() && c >= lxr_bss_start  && c < lxr_bss_end);
}

void host_state_save(void *dst)
{
	memcpy(dst, lxr_data_start, dsz());
	memcpy((char *)dst + dsz(), lxr_bss_start, bsz());
}

void host_state_load(const void *src)
{
	memcpy(lxr_data_start, src, dsz());
	memcpy(lxr_bss_start, (const char *)src + dsz(), bsz());
}
