#ifndef PROBE_BOARD_H
#define PROBE_BOARD_H

#include <stdbool.h>
#include <stdint.h>
#include "ch32x035.h"

#define PROBE_PRODUCT "CH32X035 CMSIS-DAP"
#define PROBE_VENDOR "CH32X035 Probe"
#define PROBE_VERSION "1.0.0"
#define PROBE_CLOCK_HZ 48000000U
#define PROBE_UID_SIZE 24U

void board_init(void);
void board_usb_enable(void);
void board_serial_number(char serial[PROBE_UID_SIZE + 1]);
void board_led_connected(bool value);
void board_led_running(bool value);
void board_led_activity(void);
void board_led_task(void);
void board_uart_init(void);
void board_uart_task(void);

#endif
