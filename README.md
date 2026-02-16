# `__compiler_memory_barrier()` insufficient for PIO register ordering on RP2350 — CYW43 SPI failure with GCC 15

## Summary

`__compiler_memory_barrier()` in pico-sdk `compiler.h` emits only a compiler fence
(`asm volatile("" ::: "memory")`), not a hardware `DMB`. On RP2350 (Cortex-M33), this
is insufficient to ensure PIO register writes have propagated before subsequent
operations. GCC 15's more aggressive instruction scheduling exposes this, causing
CYW43 SPI initialization to fail on hardware using PIO2 with `gpiobase` offset.

## Affected code

`cyw43_bus_pio_spi.c` uses `__compiler_memory_barrier()` as a DMA/PIO fence in three
places within `cyw43_spi_transfer()`:

1. **After `pio_sm_set_enabled()`** (line ~298) — PIO SM enable write may still be in the CPU write buffer when DMA begins
2. **After writing `pio->instr_mem[]`** (line ~333) — instruction memory writes may not have landed before `memset()` on the DMA receive buffer
3. **After polling `pio->fdebug`** (line ~372) — before disabling the SM

`dma_channel_wait_for_finish_blocking()` in `dma.h` also uses only `__compiler_memory_barrier()`.

## Hardware test results

**Hardware**: RP2350B board with CYW43 on GPIO 40-43 via PIO2 (`gpiobase=16`). Tested
on BlueSCSI Ultra. Stock Pico 2 W used as control (PIO0, standard pins).

**SDK**: pico-sdk 2.2.0 (`bluescsi/pico-sdk-internal v2.2.0-UltraSupport-rel1`, but the
issue is in upstream code).

| Build | Pin mode | Result |
|-------|----------|--------|
| GCC 14.3.1, pico2_w (PIO0) | static | PASS |
| GCC 15.2.1, pico2_w (PIO0) | static | PASS |
| GCC 14.3.1, RP2350B + PIO2/gpiobase | dynamic | PASS |
| GCC 15.2.1, RP2350B + PIO2/gpiobase | dynamic | **FAIL** |
| GCC 15.2.1, RP2350B + PIO2/gpiobase | static | **FAIL** |
| GCC 15.2.1, RP2350B + PIO2/gpiobase + DMB patch | dynamic | PASS |
| GCC 15.2.1, RP2350B + PIO2/gpiobase + DMB patch | static | PASS |

Both `CYW43_PIN_WL_DYNAMIC=1` (runtime function calls) and `CYW43_PIN_WL_DYNAMIC=0`
(compile-time constants) fail identically with GCC 15, ruling out the function call
overhead as a confounding factor.

The failure is a 1-bit SPI clock/data phase misalignment: `read_reg_u32_swap` returns
`0xFF765F56` instead of the expected test pattern `0xFEEDBEAD`.

## Not a D-cache issue

D-cache is not present on RP2350. `SCB->CCR = 0x00000201` (DC=0, IC=0). Explicitly
clearing the DC bit before `cyw43_arch_init()` has no effect — the test still fails.
This is purely a write-buffer ordering issue.

## Why this happens

PIO peripherals on RP2350 are accessed via a fast bus path without the APB bridge delay
that other peripherals have. The CPU write buffer (Device-nGnRE — Early write
acknowledgement) can acknowledge PIO register stores before they reach the hardware. A
compiler barrier prevents reordering by the compiler but does not drain the write
buffer. A `DMB` instruction does.

GCC 14 happens to schedule enough intervening instructions between PIO writes and
subsequent operations that the write buffer drains naturally. GCC 15 schedules them
tighter, exposing the race.

The issue only manifests with PIO2 + `gpiobase` offset (higher peripheral addresses),
not with PIO0 at default addresses.

## Fix

Changing `compiler.h:174` from:

```c
pico_default_asm_volatile ("" : : : "memory");
```

to:

```c
pico_default_asm_volatile ("dmb" : : : "memory");
```

fixes the issue. This is the only change required.

Alternatively, the three `__compiler_memory_barrier()` calls in `cyw43_bus_pio_spi.c`
could be replaced with `__dmb()`.

## Building

Uses Nix flakes. Two dev shells are provided:

### GCC 15 (default — fails on Ultra hardware):

```bash
nix develop
mkdir -p build && cd build
cmake .. -DPICO_BOARD=bluescsi_ultra -DCMAKE_BUILD_TYPE=Release
make -j$(nproc)
```

### GCC 14 (working):

```bash
nix develop .#gcc14
mkdir -p build && cd build
cmake .. -DPICO_BOARD=bluescsi_ultra -DCMAKE_BUILD_TYPE=Release
make -j$(nproc)
```

For stock Pico 2 W (not affected, but useful as a control):

```bash
nix develop
mkdir -p build && cd build
cmake .. -DPICO_BOARD=pico2_w -DCMAKE_BUILD_TYPE=Release
make -j$(nproc)
```

## Related upstream issues

- [raspberrypi/pico-feedback#160](https://github.com/raspberrypi/pico-feedback/issues/160) — Same class of bug: PIO FIFO writes not visible to status reads without DMB. Wren6991 confirmed a 2-cycle delay from FSTAT->INTS specific to PIO (other peripherals go through APB bridge). Still open.
- [raspberrypi/pico-sdk#2206](https://github.com/raspberrypi/pico-sdk/issues/2206) / [#2209](https://github.com/raspberrypi/pico-sdk/pull/2209) — Similar write ordering issue in `cyw43_bus_pio_spi.c` on RP2350, fixed with `dma_channel_wait_for_finish_blocking` but did not address the underlying barrier issue.

---

*I am not an expert on GCC internals or pico-sdk low-level hardware details — AI was used to help reason through this issue. All findings were validated on real hardware by a human, with input from discussions with other humans.*

