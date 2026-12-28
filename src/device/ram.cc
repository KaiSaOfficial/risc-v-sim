#include "device/device.h"
#include "device/ram.h"

#include <cstring>

#include "utils/debug.h"

RAM::RAM(void) {
    this->mem.fill(0x00);

    Log("device name: %s", "RAM");
    Log("physical memory area [%p, %p]", this->mem.data(),
        this->mem.data() + this->mem.size());
};

uint64_t RAM::read(const uint64_t addr, const uint8_t size, uint64_t *values) {
    uint64_t value = 0x0000;

    if (size != 8 && size != 16 && size != 32 && size != 64) {
        *values = value;
        return LoadAccessFault;
    }

    uint8_t nbytes = size / 8;
    uint64_t index = addr - this->RAM_BASE;

    for (uint8_t i = 0; i < nbytes; i++) {
        value |= static_cast<uint64_t>(this->mem[index + i] << (i * 8));
    }

    *values = value;
    return OK;
};

uint64_t RAM::write(const uint64_t addr, const uint8_t size,
                    const uint64_t values) {
    uint64_t value = values;

    if (size != 8 && size != 16 && size != 32 && size != 64) {
        return StoreAMOAccessFault;
    }

    uint8_t nbytes = size / 8;
    uint64_t index = addr - this->RAM_BASE;

    for (uint8_t i = 0; i < nbytes; i++) {
        uint8_t offset = 8 * i;
        this->mem[index + i] = ((value >> offset) & 0xFF);
    }

    return OK;
};

uint64_t RAM::read_block(const uint64_t addr, uint8_t *dst,
                         const uint32_t nbytes) {
    if (addr < this->RAM_BASE || addr + nbytes > this->RAM_BASE + RAM_SIZE) {
        return LoadAccessFault;
    }

    std::memcpy(dst, this->mem.data() + (addr - this->RAM_BASE), nbytes);
    return OK;
}

uint64_t RAM::write_block(const uint64_t addr, const uint8_t *src,
                          const uint32_t nbytes) {
    if (addr < this->RAM_BASE || addr + nbytes > this->RAM_BASE + RAM_SIZE) {
        return StoreAMOAccessFault;
    }

    std::memcpy(this->mem.data() + (addr - this->RAM_BASE), src, nbytes);
    return OK;
}
