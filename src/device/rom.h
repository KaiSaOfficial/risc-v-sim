#ifndef __ROM_H__
#define __ROM_H__

#include <array>
#include <cstdint>

#include "device/device.h"

// ROM Construction
class ROM : public Device {
private:
    constexpr static uint64_t DRAM_SIZE = FLASH_Size; // DRAM_SIZE of ROM
    constexpr static uint64_t DRAM_BASE = FLASH_Base;
    constexpr static uint64_t DRAM_END = DRAM_SIZE + DRAM_BASE - 1;

    std::array<uint8_t, DRAM_SIZE> mem; // backing storage of ROM

public:
    ROM(void);

    // Returns OK on success, IOError when the image cannot be loaded.
    uint64_t load_bin(const char *filename);

    uint64_t read(const uint64_t addr, const uint8_t size,
                  uint64_t *values) override;

    uint64_t write(const uint64_t addr, const uint8_t size,
                   const uint64_t values) override;

    uint64_t read_block(const uint64_t addr, uint8_t *dst,
                        const uint32_t nbytes) override;

    uint64_t write_block(const uint64_t addr, const uint8_t *src,
                         const uint32_t nbytes) override;

    ~ROM() override = default;
};

#endif //__ROM_H__
