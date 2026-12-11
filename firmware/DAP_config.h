#ifndef CH32X035_DAP_CONFIG_H
#define CH32X035_DAP_CONFIG_H

#include <string.h>
#include "board.h"
#include "cmsis_compiler.h"

#define CPU_CLOCK PROBE_CLOCK_HZ
#define IO_PORT_WRITE_CYCLES 7U
#define DELAY_SLOW_CYCLES 3U
#define DAP_DEFAULT_SWJ_CLOCK 1000000U
#define DAP_DEFAULT_PORT 1U
#define DAP_SWD 1U
#define DAP_JTAG 0U
#define DAP_JTAG_DEV_CNT 0U
#define DAP_PACKET_SIZE 64U
#define DAP_PACKET_COUNT 1U
#define SWO_UART 0U
#define SWO_MANCHESTER 0U
#define SWO_STREAM 0U
#define TIMESTAMP_CLOCK PROBE_CLOCK_HZ
#define DAP_UART 0U
#define DAP_UART_USB_COM_PORT 1U

#define GPIO_INPUT_NIBBLE 0x4U
#define GPIO_PULL_INPUT_NIBBLE 0x8U
#define GPIO_OUTPUT_NIBBLE ((uint32_t)GPIO_Speed_50MHz)

__STATIC_INLINE uint8_t DAP_GetVendorString(char *str) {
    memcpy(str, PROBE_VENDOR, sizeof(PROBE_VENDOR));
    return sizeof(PROBE_VENDOR);
}

__STATIC_INLINE uint8_t DAP_GetProductString(char *str) {
    memcpy(str, PROBE_PRODUCT, sizeof(PROBE_PRODUCT));
    return sizeof(PROBE_PRODUCT);
}

__STATIC_INLINE uint8_t DAP_GetSerNumString(char *str) {
    board_serial_number(str);
    return PROBE_UID_SIZE + 1U;
}

__STATIC_INLINE uint8_t DAP_GetProductFirmwareVersionString(char *str) {
    memcpy(str, PROBE_VERSION, sizeof(PROBE_VERSION));
    return sizeof(PROBE_VERSION);
}

__STATIC_INLINE uint8_t DAP_GetTargetDeviceVendorString(char *str) { (void)str; return 0; }
__STATIC_INLINE uint8_t DAP_GetTargetDeviceNameString(char *str) { (void)str; return 0; }
__STATIC_INLINE uint8_t DAP_GetTargetBoardVendorString(char *str) { (void)str; return 0; }
__STATIC_INLINE uint8_t DAP_GetTargetBoardNameString(char *str) { (void)str; return 0; }

// PA0/PA1 use the low GPIO configuration register. PC1 is target nRESET.
__STATIC_FORCEINLINE void PIN_SWDIO_OUT_ENABLE(void) {
    GPIOA->CFGLR = (GPIOA->CFGLR & ~0xFU) | GPIO_OUTPUT_NIBBLE;
}

__STATIC_FORCEINLINE void PIN_SWDIO_OUT_DISABLE(void) {
    GPIOA->CFGLR = (GPIOA->CFGLR & ~0xFU) | GPIO_INPUT_NIBBLE;
}

__STATIC_FORCEINLINE uint32_t PIN_SWCLK_TCK_IN(void) { return (GPIOA->INDR >> 1) & 1U; }
__STATIC_FORCEINLINE void PIN_SWCLK_TCK_SET(void) { GPIOA->BSHR = GPIO_Pin_1; }
__STATIC_FORCEINLINE void PIN_SWCLK_TCK_CLR(void) { GPIOA->BCR = GPIO_Pin_1; }
__STATIC_FORCEINLINE uint32_t PIN_SWDIO_IN(void) { return GPIOA->INDR & 1U; }
__STATIC_FORCEINLINE uint32_t PIN_SWDIO_TMS_IN(void) { return PIN_SWDIO_IN(); }
__STATIC_FORCEINLINE void PIN_SWDIO_TMS_SET(void) { GPIOA->BSHR = GPIO_Pin_0; }
__STATIC_FORCEINLINE void PIN_SWDIO_TMS_CLR(void) { GPIOA->BCR = GPIO_Pin_0; }

__STATIC_FORCEINLINE void PIN_SWDIO_OUT(uint32_t bit) {
    GPIOA->BSHR = (bit & 1U) ? GPIO_Pin_0 : (uint32_t)GPIO_Pin_0 << 16;
}

__STATIC_INLINE void PIN_nRESET_OUT(uint32_t bit) {
    if (bit & 1U) {
        GPIOC->BSHR = GPIO_Pin_1;
    } else {
        GPIOC->BCR = GPIO_Pin_1;
    }
    // The weak input pull-up keeps a disconnected reset line deasserted.
    GPIOC->CFGLR = (GPIOC->CFGLR & ~(0xFU << 4)) |
                  ((bit & 1U ? GPIO_PULL_INPUT_NIBBLE : GPIO_OUTPUT_NIBBLE) << 4);
}

__STATIC_INLINE uint32_t PIN_nRESET_IN(void) { return (GPIOC->INDR >> 1) & 1U; }
__STATIC_INLINE uint32_t PIN_TDI_IN(void) { return 0; }
__STATIC_INLINE uint32_t PIN_TDO_IN(void) { return 0; }
__STATIC_INLINE uint32_t PIN_nTRST_IN(void) { return 0; }
__STATIC_INLINE void PIN_TDI_OUT(uint32_t bit) { (void)bit; }
__STATIC_INLINE void PIN_nTRST_OUT(uint32_t bit) { (void)bit; }
__STATIC_INLINE void PORT_JTAG_SETUP(void) {}

__STATIC_INLINE void PORT_SWD_SETUP(void) {
    GPIOA->BSHR = GPIO_Pin_0 | GPIO_Pin_1;
    GPIOA->CFGLR = (GPIOA->CFGLR & ~0xFFU) | (GPIO_OUTPUT_NIBBLE * 0x11U);
    PIN_nRESET_OUT(1);
}

__STATIC_INLINE void PORT_OFF(void) {
    GPIOA->CFGLR = (GPIOA->CFGLR & ~0xFFU) | (GPIO_INPUT_NIBBLE * 0x11U);
    PIN_nRESET_OUT(1);
}

__STATIC_INLINE void LED_CONNECTED_OUT(uint32_t bit) { board_led_connected(bit != 0U); }
__STATIC_INLINE void LED_RUNNING_OUT(uint32_t bit) { board_led_running(bit != 0U); }
__STATIC_INLINE void DAP_SETUP(void) { PORT_OFF(); }

__STATIC_FORCEINLINE uint32_t TIMESTAMP_GET(void) { return (uint32_t)SysTick->CNT; }

__STATIC_INLINE uint8_t RESET_TARGET(void) {
    PIN_nRESET_OUT(0);
    const uint32_t start = TIMESTAMP_GET();
    while ((uint32_t)(TIMESTAMP_GET() - start) < (PROBE_CLOCK_HZ / 100U)) {}
    PIN_nRESET_OUT(1);
    return 1;
}

#endif
