#include "device/device.h"
#include "device/rom.h"

#include <cstdio>
#include <cstring>

#include "utils/debug.h"

ROM::ROM(void) {
    this->mem.fill(0x00);

    Log("device name: %s", "FLASH");
    Log("physical memory area [%p, %p]", this->mem.data(),
        this->mem.data() + this->mem.size());
}

uint64_t ROM::load_bin(const char *filename) {
    FILE *file = fopen(filename, "rb");
    if (file == nullptr) {
        Error("Cannot open image file: %s", filename);
        return IOError;
    }

    if (fseek(file, 0, SEEK_END) != 0) {
        Error("Cannot seek image file: %s", filename);
        fclose(file);
        return IOError;
    }

    long size = ftell(file);
    if (size < 0) {
        Error("Cannot determine size of image file: %s", filename);
        fclose(file);
        return IOError;
    }

    if (static_cast<uint64_t>(size) > this->mem.size()) {
        Error("Image %s (size = %ld) is larger than FLASH (%zu bytes)",
              filename, size, this->mem.size());
        fclose(file);
        return IOError;
    }

    Log("The image is %s, size = %ld", filename, size);

    fseek(file, 0, SEEK_SET);
    size_t ret = fread((void *)(this->mem.data()), sizeof(uint8_t),
                       static_cast<size_t>(size), file);
    fclose(file);

    if (ret != static_cast<size_t>(size)) {
        Error("Failed to read image %s: got %zu of %ld bytes", filename, ret,
              size);
        return IOError;
    }

    return OK;
}

uint64_t ROM::read(const uint64_t addr, const uint8_t size, uint64_t *values) {
    uint64_t value = 0x0000;

    if (size != 8 && size != 16 && size != 32 && size != 64) {
        *values = value;
        return LoadAccessFault;
    }

    uint8_t nbytes = size / 8;
    uint64_t index = addr - this->DRAM_BASE;

    for (uint8_t i = 0; i < nbytes; i++) {
        value |= static_cast<uint64_t>(this->mem[index + i] << (i * 8));
    }

    *values = value;
    return OK;
};

uint64_t ROM::write(const uint64_t addr, const uint8_t size,
                    const uint64_t values) {
    uint64_t value = values;

    if (size != 8 && size != 16 && size != 32 && size != 64) {
        return StoreAMOAccessFault;
    }

    uint8_t nbytes = size / 8;
    uint64_t index = addr - this->DRAM_BASE;

    for (uint8_t i = 0; i < nbytes; i++) {
        uint8_t offset = 8 * i;
        this->mem[index + i] = ((value >> offset) & 0xFF);
    }

    return OK;
};

uint64_t ROM::read_block(const uint64_t addr, uint8_t *dst,
                         const uint32_t nbytes) {
    if (addr < this->DRAM_BASE || addr + nbytes > this->DRAM_BASE + DRAM_SIZE) {
        return LoadAccessFault;
    }

    std::memcpy(dst, this->mem.data() + (addr - this->DRAM_BASE), nbytes);
    return OK;
}

uint64_t ROM::write_block(const uint64_t addr, const uint8_t *src,
                          const uint32_t nbytes) {
    if (addr < this->DRAM_BASE || addr + nbytes > this->DRAM_BASE + DRAM_SIZE) {
        return StoreAMOAccessFault;
    }

    std::memcpy(this->mem.data() + (addr - this->DRAM_BASE), src, nbytes);
    return OK;
}
