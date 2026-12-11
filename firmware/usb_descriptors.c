#include "board.h"
#include "tusb.h"

#ifndef PROBE_USB_VID
// pid.codes private test allocation. Set assigned IDs for distribution.
#define PROBE_USB_VID 0x1209
#define PROBE_USB_PID 0x0001
#endif

enum {
    ITF_DAP,
    ITF_UART,
    ITF_UART_DATA,
    ITF_COUNT,
    STR_VENDOR = 1,
    STR_PRODUCT,
    STR_SERIAL,
    STR_DAP,
    STR_UART,
};

static const tusb_desc_device_t device = {
    .bLength = sizeof(device),
    .bDescriptorType = TUSB_DESC_DEVICE,
    .bcdUSB = 0x0210,
    .bDeviceClass = TUSB_CLASS_MISC,
    .bDeviceSubClass = MISC_SUBCLASS_COMMON,
    .bDeviceProtocol = MISC_PROTOCOL_IAD,
    .bMaxPacketSize0 = CFG_TUD_ENDPOINT0_SIZE,
    .idVendor = PROBE_USB_VID,
    .idProduct = PROBE_USB_PID,
    .bcdDevice = 0x0100,
    .iManufacturer = STR_VENDOR,
    .iProduct = STR_PRODUCT,
    .iSerialNumber = STR_SERIAL,
    .bNumConfigurations = 1,
};

#define CONFIG_LENGTH (TUD_CONFIG_DESC_LEN + TUD_VENDOR_DESC_LEN + TUD_CDC_DESC_LEN)
static const uint8_t configuration[] = {
    TUD_CONFIG_DESCRIPTOR(1, ITF_COUNT, 0, CONFIG_LENGTH, 0, 100),
    TUD_VENDOR_DESCRIPTOR(ITF_DAP, STR_DAP, 0x01, 0x81, 64),
    TUD_CDC_DESCRIPTOR(ITF_UART, STR_UART, 0x82, 16, 0x03, 0x83, 64),
};
_Static_assert(sizeof(configuration) == CONFIG_LENGTH, "USB configuration size");

enum {
    MS_SET_LEN = 10,
    MS_CFG_LEN = 8,
    MS_FUNC_LEN = 8,
    MS_COMPAT_LEN = 20,
    MS_PROPERTY_LEN = 132,
    MS_TOTAL_LEN = MS_SET_LEN + MS_CFG_LEN + MS_FUNC_LEN + MS_COMPAT_LEN + MS_PROPERTY_LEN,
    MS_VENDOR_REQUEST = 0x20,
};

static const uint8_t bos[] = {
    TUD_BOS_DESCRIPTOR(TUD_BOS_DESC_LEN + TUD_BOS_MICROSOFT_OS_DESC_LEN, 1),
    TUD_BOS_MS_OS_20_DESCRIPTOR(MS_TOTAL_LEN, MS_VENDOR_REQUEST),
};

// Windows binds WinUSB to interface 0 and exposes the CMSIS-DAP v2 interface GUID.
#define W(ch) ch, 0
static const uint8_t ms_os_20[] = {
    U16_TO_U8S_LE(MS_SET_LEN), 0, 0, U32_TO_U8S_LE(0x06030000), U16_TO_U8S_LE(MS_TOTAL_LEN),
    U16_TO_U8S_LE(MS_CFG_LEN), 1, 0, 0, 0, U16_TO_U8S_LE(MS_TOTAL_LEN - MS_SET_LEN),
    U16_TO_U8S_LE(MS_FUNC_LEN), 2, 0, ITF_DAP, 0, U16_TO_U8S_LE(MS_FUNC_LEN + MS_COMPAT_LEN + MS_PROPERTY_LEN),
    U16_TO_U8S_LE(MS_COMPAT_LEN), 3, 0, 'W', 'I', 'N', 'U', 'S', 'B', 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0,
    U16_TO_U8S_LE(MS_PROPERTY_LEN), 4, 0, 7, 0, 42, 0,
    W('D'), W('e'), W('v'), W('i'), W('c'), W('e'), W('I'), W('n'), W('t'), W('e'), W('r'),
    W('f'), W('a'), W('c'), W('e'), W('G'), W('U'), W('I'), W('D'), W('s'), W(0),
    80, 0,
    W('{'), W('C'), W('D'), W('B'), W('3'), W('B'), W('5'), W('A'), W('D'), W('-'),
    W('2'), W('9'), W('3'), W('B'), W('-'), W('4'), W('6'), W('6'), W('3'), W('-'),
    W('A'), W('A'), W('3'), W('6'), W('-'), W('1'), W('A'), W('A'), W('E'), W('4'),
    W('6'), W('4'), W('6'), W('3'), W('7'), W('7'), W('6'), W('}'), W(0), W(0),
};
#undef W
_Static_assert(sizeof(ms_os_20) == MS_TOTAL_LEN, "Microsoft OS descriptor size");

const uint8_t *tud_descriptor_device_cb(void) { return (const uint8_t *)&device; }
const uint8_t *tud_descriptor_configuration_cb(uint8_t index) { return index == 0 ? configuration : NULL; }
const uint8_t *tud_descriptor_bos_cb(void) { return bos; }

const uint16_t *tud_descriptor_string_cb(uint8_t index, uint16_t langid) {
    (void)langid;
    static uint16_t descriptor[32];
    static const char *const strings[] = {
        [STR_VENDOR] = PROBE_VENDOR,
        [STR_PRODUCT] = PROBE_PRODUCT,
        [STR_DAP] = "CMSIS-DAP v2",
        [STR_UART] = "CH32X035 UART",
    };
    char serial[PROBE_UID_SIZE + 1];
    if (index == 0) {
        descriptor[0] = (TUSB_DESC_STRING << 8) | 4;
        descriptor[1] = 0x0409;
        return descriptor;
    }
    if (index >= TU_ARRAY_SIZE(strings)) {
        return NULL;
    }
    const char *str = strings[index];
    if (index == STR_SERIAL) {
        board_serial_number(serial);
        str = serial;
    }
    unsigned length = 0;
    while (str[length] && length < TU_ARRAY_SIZE(descriptor) - 1) {
        descriptor[length + 1] = (uint8_t)str[length];
        ++length;
    }
    descriptor[0] = (TUSB_DESC_STRING << 8) | (2 * length + 2);
    return descriptor;
}

bool tud_vendor_control_xfer_cb(uint8_t port, uint8_t stage, const tusb_control_request_t *request) {
    if (stage != CONTROL_STAGE_SETUP) {
        return true;
    }
    if (request->bmRequestType != 0xC0 || request->bRequest != MS_VENDOR_REQUEST ||
        request->wIndex != 7 || request->wValue != 0) {
        return false;
    }
    return tud_control_xfer(port, request, (void *)ms_os_20, sizeof(ms_os_20));
}
