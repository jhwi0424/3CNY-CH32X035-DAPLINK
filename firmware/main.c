#include "board.h"
#include "DAP_config.h"
#include "DAP.h"
#include "tusb.h"

int main(void) {
    board_init();
    DAP_Setup();
    board_uart_init();
    board_usb_enable();
    const tusb_rhport_init_t usb = {.role = TUSB_ROLE_DEVICE, .speed = TUSB_SPEED_FULL};
    tusb_init(0, &usb);

    for (;;) {
        tud_task();
        board_uart_task();
        board_led_task();
    }
}
