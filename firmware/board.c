#include "board.h"
#include "tusb.h"

#define LED_PIN GPIO_Pin_1
#define LED_PHASE_MS 25U
#define LED_STARTUP_MS (12U * LED_PHASE_MS)
#define LED_ACTIVITY_MS (10U * LED_PHASE_MS)

static bool dap_connected;
static bool target_running;
static bool flash_active;
static uint32_t flash_start;
static uint32_t last_activity;
static bool startup = true;

void board_init(void) {
    RCC_APB2PeriphClockCmd(RCC_APB2Periph_AFIO | RCC_APB2Periph_GPIOA |
                          RCC_APB2Periph_GPIOB | RCC_APB2Periph_GPIOC, ENABLE);
    GPIOB->BSHR = LED_PIN;
    GPIO_InitTypeDef led = {LED_PIN, GPIO_Speed_50MHz, GPIO_Mode_Out_PP};
    GPIO_Init(GPIOB, &led);

    SysTick->CTLR = 0;
    SysTick->CNT = 0;
    SysTick->CTLR = 0x05;  // HCLK, free running, no interrupt.
}

void board_usb_enable(void) {
    RCC_AHBPeriphClockCmd(RCC_AHBPeriph_USBFS, ENABLE);
    GPIO_InitTypeDef pin = {GPIO_Pin_16, GPIO_Speed_50MHz, GPIO_Mode_IN_FLOATING};
    GPIO_Init(GPIOC, &pin);
    pin.GPIO_Pin = GPIO_Pin_17;
    pin.GPIO_Mode = GPIO_Mode_IPU;
    GPIO_Init(GPIOC, &pin);
    AFIO->CTLR = (AFIO->CTLR & ~(AFIO_CTLR_UDP_PUE | AFIO_CTLR_UDM_PUE)) |
                 AFIO_CTLR_USB_PHY_V33 | AFIO_CTLR_UDP_PUE | AFIO_CTLR_USB_IOEN;
}

__attribute__((interrupt)) void USBFS_IRQHandler(void) { tud_int_handler(0); }
__attribute__((interrupt)) void USBFSWakeUp_IRQHandler(void) { tud_int_handler(0); }

uint32_t tusb_time_millis_api(void) {
    const volatile uint32_t *counter = (const volatile uint32_t *)0xE000F008U;
    uint32_t high, low;
    do {
        high = counter[1];
        low = counter[0];
    } while (high != counter[1]);
    return (uint32_t)((((uint64_t)high << 32) | low) / (PROBE_CLOCK_HZ / 1000U));
}

void board_serial_number(char serial[PROBE_UID_SIZE + 1]) {
    static const char hex[] = "0123456789ABCDEF";
    const volatile uint32_t *uid = (const volatile uint32_t *)0x1FFFF7E8U;
    for (unsigned word = 0; word < 3; ++word) {
        const uint32_t value = uid[word];
        for (unsigned digit = 0; digit < 8; ++digit) {
            serial[word * 8 + digit] = hex[(value >> (28 - 4 * digit)) & 15U];
        }
    }
    serial[PROBE_UID_SIZE] = '\0';
}

void board_led_connected(bool value) { dap_connected = value; }
void board_led_running(bool value) { target_running = value; }

void board_led_activity(void) {
    const uint32_t now = tusb_time_millis_api();
    if (!flash_active) {
        flash_start = now;
        flash_active = true;
    }
    last_activity = now;
}

void board_led_task(void) {
    const uint32_t now = tusb_time_millis_api();
    startup = startup && now < LED_STARTUP_MS;
    flash_active = flash_active && (now - last_activity < LED_ACTIVITY_MS);
    bool on = dap_connected || target_running;
    if (startup || flash_active) {
        const uint32_t elapsed = startup ? now : now - flash_start;
        on = (elapsed / LED_PHASE_MS) % 2U == 0;
    }
    GPIOB->BSHR = on ? (uint32_t)LED_PIN << 16 : LED_PIN;
}
