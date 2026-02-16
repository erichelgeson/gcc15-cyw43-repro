#include <stdio.h>
#include "pico/stdlib.h"
#include "pico/cyw43_arch.h"

// Minimal reproduction for pico-sdk __compiler_memory_barrier() bug.
//
// The CYW43 driver reads SPI_READ_TEST_REGISTER expecting 0xFEEDBEAD.
// GCC 15's tighter instruction scheduling exposes a write-buffer ordering
// issue on RP2350 when using PIO2 with gpiobase offset (GPIO 40+).
//
// Build for pico2_w to test on stock Pico 2 W (PIO0 — not affected).
// Build for bluescsi_ultra to test on RP2350B + PIO2 (affected).

#if CYW43_PIN_WL_DYNAMIC
#include "pico/cyw43_driver.h"
#endif

int main() {
    stdio_init_all();

    // Wait for USB serial
    for (int i = 0; i < 30; i++) {
        if (stdio_usb_connected()) break;
        sleep_ms(100);
    }

    printf("\n=== pico-sdk __compiler_memory_barrier DMB Bug Repro ===\n");
    printf("Compiler: GCC %d.%d.%d\n", __GNUC__, __GNUC_MINOR__, __GNUC_PATCHLEVEL__);
    printf("Board: %s\n", PICO_BOARD);

#if CYW43_PIN_WL_DYNAMIC
    printf("CYW43_PIN_WL_DYNAMIC=1, configuring pins...\n");
    uint pins[CYW43_PIN_INDEX_WL_COUNT] = {0};
    pins[CYW43_PIN_INDEX_WL_REG_ON]    = CYW43_DEFAULT_PIN_WL_REG_ON;
    pins[CYW43_PIN_INDEX_WL_DATA_OUT]   = CYW43_DEFAULT_PIN_WL_DATA_OUT;
    pins[CYW43_PIN_INDEX_WL_DATA_IN]    = CYW43_DEFAULT_PIN_WL_DATA_IN;
    pins[CYW43_PIN_INDEX_WL_HOST_WAKE]  = CYW43_DEFAULT_PIN_WL_HOST_WAKE;
    pins[CYW43_PIN_INDEX_WL_CLOCK]      = CYW43_DEFAULT_PIN_WL_CLOCK;
    pins[CYW43_PIN_INDEX_WL_CS]         = CYW43_DEFAULT_PIN_WL_CS;
    int pins_result = cyw43_set_pins_wl(pins);
    printf("cyw43_set_pins_wl: %d\n", pins_result);
    printf("Pins: REG_ON=%u DATA=%u CLK=%u CS=%u\n",
           (unsigned)pins[CYW43_PIN_INDEX_WL_REG_ON],
           (unsigned)pins[CYW43_PIN_INDEX_WL_DATA_OUT],
           (unsigned)pins[CYW43_PIN_INDEX_WL_CLOCK],
           (unsigned)pins[CYW43_PIN_INDEX_WL_CS]);
#else
    printf("CYW43_PIN_WL_DYNAMIC=0 (static pins)\n");
    printf("Pins: REG_ON=%u DATA=%u CLK=%u CS=%u\n",
           (unsigned)CYW43_DEFAULT_PIN_WL_REG_ON,
           (unsigned)CYW43_DEFAULT_PIN_WL_DATA_OUT,
           (unsigned)CYW43_DEFAULT_PIN_WL_CLOCK,
           (unsigned)CYW43_DEFAULT_PIN_WL_CS);
#endif

    printf("\nCalling cyw43_arch_init()...\n");
    int result = cyw43_arch_init();
    printf("cyw43_arch_init() returned: %d\n", result);

    if (result == 0) {
        printf("SUCCESS: CYW43 initialized correctly.\n");
        printf("Toggling LED to confirm...\n");
        for (int i = 0; i < 5; i++) {
            cyw43_arch_gpio_put(CYW43_WL_GPIO_LED_PIN, 1);
            sleep_ms(250);
            cyw43_arch_gpio_put(CYW43_WL_GPIO_LED_PIN, 0);
            sleep_ms(250);
        }
    } else {
        printf("FAILURE: CYW43 init failed (error %d).\n", result);
        printf("Expected test pattern: 0xFEEDBEAD\n");
        printf("GCC 15 reads shifted:  0xFF765F56\n");
    }

    printf("\nDone. Looping forever.\n");
    while (1) {
        sleep_ms(1000);
    }
}
