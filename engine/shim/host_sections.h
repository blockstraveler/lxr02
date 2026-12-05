/*
 * host_sections.h - force-included into every engine translation unit.
 *
 * The firmware keeps all of its state in global/static variables. To run
 * several independent plugin instances in one process, every mutable engine
 * variable is placed in two dedicated sections, which host_state.c saves and
 * restores when a different plugin instance takes over the engine.
 * GPL-3.0-only.
 */
#ifndef HOST_SECTIONS_H
#define HOST_SECTIONS_H
#ifndef __clang__
#error "The engine must be built with clang (it relies on #pragma clang section)."
#endif
#if defined(__APPLE__)
#pragma clang section data="__DATA,__lxr_data" bss="__DATA,__lxr_bss"
#elif defined(__ELF__)
#pragma clang section data="lxr_data" bss="lxr_bss"
#endif
#endif
