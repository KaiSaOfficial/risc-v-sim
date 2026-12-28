#ifndef __RAM_H__
#define __RAM_H__

#include <array>
#include <cstdint>

#include "device/device.h"

// RAM Construction
class RAM : public Device {
private:
    constexpr static uint64_t RAM_SIZE = RAM_Size; // DRAM_SIZE of RAM
    constexpr static uint64_t RAM_BASE = RAM_Base;
    constexpr static uint64_t RAM_END = RAM_SIZE + RAM_BASE - 1;

    std::array<uint8_t, RAM_SIZE> mem; // backing storage of RAM

public:
    RAM(void);

    uint64_t read(const uint64_t addr, const uint8_t size,
                  uint64_t *values) override;

    uint64_t write(const uint64_t addr, const uint8_t size,
                   const uint64_t values) override;

    uint64_t read_block(const uint64_t addr, uint8_t *dst,
                        const uint32_t nbytes) override;

    uint64_t write_block(const uint64_t addr, const uint8_t *src,
                         const uint32_t nbytes) override;

    ~RAM() override = default;
};

#endif //__RAM_H__
