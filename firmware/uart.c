#include "board.h"
#include "tusb.h"

#define UART_BUFFER_SIZE 1024U
#define UART_BUFFER_MASK (UART_BUFFER_SIZE - 1U)
typedef struct {
    uint8_t data[UART_BUFFER_SIZE];
    volatile unsigned head;
    volatile unsigned tail;
} uart_queue_t;

static uart_queue_t from_uart, to_uart;

static void uart_configure(uint32_t baud, uint16_t word, uint16_t parity, uint16_t stop) {
    USART_InitTypeDef settings = {
        .USART_BaudRate = baud,
        .USART_WordLength = word,
        .USART_StopBits = stop,
        .USART_Parity = parity,
        .USART_Mode = USART_Mode_Rx | USART_Mode_Tx,
        .USART_HardwareFlowControl = USART_HardwareFlowControl_None,
    };
    NVIC_DisableIRQ(USART2_IRQn);
    USART_Cmd(USART2, DISABLE);
    USART_Init(USART2, &settings);
    USART_ITConfig(USART2, USART_IT_RXNE, ENABLE);
    USART_Cmd(USART2, ENABLE);
    NVIC_EnableIRQ(USART2_IRQn);
}

void board_uart_init(void) {
    RCC_APB1PeriphClockCmd(RCC_APB1Periph_USART2, ENABLE);
    AFIO->PCFR1 &= ~AFIO_PCFR1_USART2_REMAP;
    GPIOA->BSHR = GPIO_Pin_2;
    GPIO_InitTypeDef pin = {GPIO_Pin_2, GPIO_Speed_50MHz, GPIO_Mode_AF_PP};
    GPIO_Init(GPIOA, &pin);
    pin.GPIO_Pin = GPIO_Pin_3;
    pin.GPIO_Mode = GPIO_Mode_IPU;
    GPIO_Init(GPIOA, &pin);
    uart_configure(115200, USART_WordLength_8b, USART_Parity_No, USART_StopBits_1);
}

__attribute__((interrupt)) void USART2_IRQHandler(void) {
    const uint32_t status = USART2->STATR;
    if (status & (USART_FLAG_RXNE | USART_FLAG_ORE)) {
        const uint8_t byte = (uint8_t)USART2->DATAR;
        const unsigned head = from_uart.head;
        if ((status & USART_FLAG_RXNE) && head - from_uart.tail < UART_BUFFER_SIZE) {
            from_uart.data[head & UART_BUFFER_MASK] = byte;
            __asm volatile("" ::: "memory");
            from_uart.head = head + 1U;
        }
    }
    if ((status & USART_FLAG_TXE) && (USART2->CTLR1 & USART_CTLR1_TXEIE)) {
        const unsigned tail = to_uart.tail;
        if (tail != to_uart.head) {
            USART2->DATAR = to_uart.data[tail & UART_BUFFER_MASK];
            to_uart.tail = tail + 1U;
        } else {
            USART2->CTLR1 &= ~USART_CTLR1_TXEIE;
        }
    }
}

void board_uart_task(void) {
    if (!tud_cdc_connected()) {
        from_uart.tail = from_uart.head;
        return;
    }

    const unsigned tx_head = to_uart.head;
    const unsigned tx_free = UART_BUFFER_SIZE - (tx_head - to_uart.tail);
    const unsigned tx_span = UART_BUFFER_SIZE - (tx_head & UART_BUFFER_MASK);
    uint32_t sent = tud_cdc_read(to_uart.data + (tx_head & UART_BUFFER_MASK), TU_MIN(tx_free, tx_span));
    if (sent) {
        NVIC_DisableIRQ(USART2_IRQn);
        to_uart.head = tx_head + sent;
        USART2->CTLR1 |= USART_CTLR1_TXEIE;
        NVIC_EnableIRQ(USART2_IRQn);
    }

    const unsigned rx_tail = from_uart.tail;
    const unsigned received = from_uart.head - rx_tail;
    if (received) {
        const unsigned rx_span = UART_BUFFER_SIZE - (rx_tail & UART_BUFFER_MASK);
        from_uart.tail = rx_tail + tud_cdc_write(from_uart.data + (rx_tail & UART_BUFFER_MASK), TU_MIN(received, rx_span));
        tud_cdc_write_flush();
    }
}

void tud_cdc_line_coding_cb(uint8_t instance, const cdc_line_coding_t *coding) {
    (void)instance;
    static const uint16_t stops[] = {USART_StopBits_1, USART_StopBits_1_5, USART_StopBits_2};
    static const uint16_t parities[] = {USART_Parity_No, USART_Parity_Odd, USART_Parity_Even};
    const unsigned frame_bits = coding->data_bits + (coding->parity != 0);
    if (coding->bit_rate < 1200 || coding->bit_rate > 1000000 || coding->data_bits > 8 ||
        frame_bits < 8 || frame_bits > 9 || coding->parity >= TU_ARRAY_SIZE(parities) ||
        coding->stop_bits >= TU_ARRAY_SIZE(stops)) {
        return;
    }
    const uint16_t word = frame_bits == 9 ? USART_WordLength_9b : USART_WordLength_8b;
    uart_configure(coding->bit_rate, word, parities[coding->parity], stops[coding->stop_bits]);
}
