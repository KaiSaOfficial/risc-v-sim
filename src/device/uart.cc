#include "device/device.h"
#include "device/uart.h"

#include "utils/debug.h"
#include <cstdint>
#include <cstdio>

UART::UART(void) {
    this->mem.fill(0x00);

    Log("device name: %s", "UART");
    Log("physical memory area [%p, %p]", this->mem.data(),
        this->mem.data() + this->mem.size());
};

uint64_t UART::read(const uint64_t addr, const uint8_t size, uint64_t *values) {
    uint64_t value = 0x0000;

    if (size != 8 && size != 16 && size != 32 && size != 64) {
        *values = value;
        return LoadAccessFault;
    }

    uint8_t nbytes = size / 8;
    uint64_t index = addr - this->UART_BASE;

    for (uint8_t i = 0; i < nbytes; i++) {
        value |= static_cast<uint64_t>(this->mem[index + i] << (i * 8));
    }

    *values = value;
    return OK;
};

uint64_t UART::write(const uint64_t addr, const uint8_t size,
                     const uint64_t values) {
    uint64_t value = values;

    if (size != 8 && size != 16 && size != 32 && size != 64) {
        return StoreAMOAccessFault;
    }

    uint8_t nbytes = size / 8;
    uint64_t index = addr - this->UART_BASE;

    for (uint8_t i = 0; i < nbytes; i++) {
        uint8_t offset = 8 * i;
        uint8_t val = (value >> offset) & 0xFF;
        this->mem[index + i] = val;
    }

    if (0x04 <= index && index < 0x0c) {
        for (uint8_t i = 0; i < nbytes; i++) {
            putchar(char(this->mem[index + i]));
        }
    }

    // The guest polls the TX-ready bit (bit 1) in UART_CTRL after writing
    // to the TX buffer. Raise it immediately so the poll loop can finish.
    this->mem[0x00] |= (1 << 1);
    return OK;
};

