#include "DAP_config.h"
#include "DAP.h"
#include "tusb.h"

static bool swd_connected;

// Arm's packet dispatcher assumes that command fields fit within one DAP packet.
// Check both directions before letting the dispatcher access variable-length data.
static bool command_fits(const uint8_t *request, unsigned length) {
    switch (request[0]) {
    case ID_DAP_Info:
    case ID_DAP_Connect:
    case ID_DAP_SWD_Configure:
        return length >= 2;
    case ID_DAP_HostStatus:
    case ID_DAP_Delay:
        return length >= 3;
    case ID_DAP_SWJ_Clock:
        return length >= 5;
    case ID_DAP_WriteABORT:
    case ID_DAP_TransferConfigure:
        return length >= 6;
    case ID_DAP_SWJ_Pins:
        return length >= 7;
    case ID_DAP_SWJ_Sequence:
        return swd_connected && length >= 2 &&
               length >= 2U + (request[1] ? (request[1] + 7U) / 8U : 32U);
    case ID_DAP_SWD_Sequence: {
        if (!swd_connected || length < 2) {
            return false;
        }
        unsigned need = 2, response = 2;
        for (unsigned sequence = 0; sequence < request[1]; ++sequence) {
            if (need >= length) {
                return false;
            }
            const uint8_t info = request[need++];
            unsigned bits = info & SWD_SEQUENCE_CLK;
            const unsigned bytes = bits ? (bits + 7U) / 8U : 8U;
            if (info & SWD_SEQUENCE_DIN) {
                response += bytes;
            } else {
                need += bytes;
            }
        }
        return need <= length && response <= DAP_PACKET_SIZE;
    }
    case ID_DAP_Transfer: {
        if (length < 3) {
            return false;
        }
        unsigned need = 3, response = 3;
        for (unsigned transfer = 0; transfer < request[2]; ++transfer) {
            if (need >= length) {
                return false;
            }
            const uint8_t flags = request[need++];
            const bool read = (flags & DAP_TRANSFER_RnW) != 0;
            const bool match = (flags & DAP_TRANSFER_MATCH_VALUE) != 0;
            if (!read || match) {
                need += 4;
            }
            if (read && !match) {
                response += 4;
            }
            if (flags & DAP_TRANSFER_TIMESTAMP) {
                response += 4;
            }
        }
        return need <= length && response <= DAP_PACKET_SIZE;
    }
    case ID_DAP_TransferBlock: {
        if (length < 5) {
            return false;
        }
        const unsigned count = request[2] | ((unsigned)request[3] << 8);
        return count <= ((request[4] & DAP_TRANSFER_RnW) ? (DAP_PACKET_SIZE - 4U) / 4U : (length - 5U) / 4U);
    }
    case ID_DAP_Disconnect:
    case ID_DAP_ResetTarget:
    case ID_DAP_TransferAbort:
        return true;
    default:
        return false;
    }
}

void tud_mount_cb(void) {
    DAP_Setup();
    swd_connected = false;
    board_led_connected(false);
    board_led_running(false);
    tud_vendor_read_xfer();
}

void tud_umount_cb(void) {
    DAP_Setup();
    swd_connected = false;
    board_led_connected(false);
    board_led_running(false);
}

void tud_vendor_rx_cb(uint8_t instance, const uint8_t *request, uint32_t length) {
    if (length == 0 || request[0] == ID_DAP_TransferAbort) {
        if (length != 0) {
            DAP_TransferAbort = 1;
        }
        tud_vendor_n_read_xfer(instance);
        return;
    }

    uint8_t response[DAP_PACKET_SIZE] = {ID_DAP_Invalid};
    uint16_t size = 1;
    if (length <= DAP_PACKET_SIZE && command_fits(request, length)) {
        const uint8_t command = request[0];
        if (swd_connected && (command == ID_DAP_Transfer || command == ID_DAP_TransferBlock ||
                              command == ID_DAP_WriteABORT || command == ID_DAP_ResetTarget)) {
            board_led_activity();
        }
        size = (uint16_t)DAP_ProcessCommand(request, response);
        if (command == ID_DAP_Info && request[1] == DAP_ID_CAPABILITIES) {
            // The upstream core reports atomic commands by default. This transport handles one request at a time.
            response[2] &= ~(1U << 4);
        }
        if (command == ID_DAP_Connect) {
            swd_connected = response[1] == DAP_PORT_SWD;
            board_led_connected(swd_connected);
        } else if (command == ID_DAP_Disconnect) {
            swd_connected = false;
            board_led_connected(false);
            board_led_running(false);
        }
    }
    if (tud_vendor_n_write(instance, response, size) != size) {
        tud_vendor_n_read_xfer(instance);
    }
}

void tud_vendor_tx_cb(uint8_t instance, uint32_t sent_bytes) {
    (void)sent_bytes;
    tud_vendor_n_read_xfer(instance);
}
