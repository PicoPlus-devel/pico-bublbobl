/*
 * Build glue shared by the Bubble Bobble core. The core has no Pico
 * dependencies, so the same sources build for the board and for the host
 * harness in hosttest/. On the board the hot paths go to SRAM.
 *
 * So do the tables they read: BB_RAM_DATA, the SDK's __not_in_flash (not
 * merely leaving out const: GCC puts a table that is never written in flash
 * all the same). Flash is read through the XIP cache, which the ROMs in PSRAM
 * and core1's sound code compete for; a table there misses all the time, and
 * each miss waits for the QSPI bus. The same goes for library calls (memset,
 * memcpy, 64-bit division), which live in flash: the hot paths use loops.
 *
 * From pico-robocop2's r2_port.h (from pico-system16's, pico-contra's,
 * pico-ddragon's and pico-salamander's).
 */
#ifndef BB_PORT_H
#define BB_PORT_H

#if defined(PICO_ON_DEVICE) && PICO_ON_DEVICE
#include "pico.h"
#define BB_HOT(f) __not_in_flash_func(f)
#define BB_RAM_DATA __not_in_flash("bb")
/* for const tables: a section of their own, as a read-only and a writable
 * object cannot share one */
#define BB_RAM_CONST __not_in_flash("bbro")
#else
#define BB_HOT(f) f
#define BB_RAM_DATA
#define BB_RAM_CONST
#endif

/* The Z80 core (z80.c, 93 KB of code) runs from flash unless the build asks
 * for SRAM (BB_Z80_IN_SRAM), as in pico-system16. */
#if BB_Z80_IN_SRAM
#define BB_Z80_HOT(f) BB_HOT(f)
#else
#define BB_Z80_HOT(f) f
#endif

#endif
