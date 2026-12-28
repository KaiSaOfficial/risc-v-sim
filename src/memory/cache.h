#ifndef __CACHE_H__
#define __CACHE_H__

#include <bits/stdint-uintn.h>
#include <cstdint>

#include "utils/utils.h"
#include "core/isa/register.h"

#include "device/ram.h"
#include "device/rom.h"
#include "device/device.h"

class I_Cache {
private:
    constexpr static uint64_t CACHE_SIZE = 256;     // Cache Size 256KB
    constexpr static uint64_t CACHE_LINE_SIZE = 16; // CacheLine Size 16KB
    constexpr static uint64_t CACHE_LINE_NUM =
        CACHE_SIZE / CACHE_LINE_SIZE; // Cache line 16

    constexpr static uint64_t CACHE_LINE_OFFSET_BITS = 4; // 2 ^ 4 = 16
    constexpr static uint64_t CACHE_INDEX_BITS = 4;       // 2 ^ 4 = 16
    constexpr static uint64_t CACHE_OFFSET_MASK =
        (1 << CACHE_LINE_OFFSET_BITS) - 1; // 0

    typedef struct CacheLine {
        uint32_t tag;                  // Tag bits
        uint8_t data[CACHE_LINE_SIZE]; // Data bytes
        bool valid;                    // Valid bit
        bool dirty;                    // Dirty bit
    } CacheLine;

    CacheLine *const CACHE_MEM;
    ROM *const rom;

    // constexpr static uint8_t NUM_WAYS = 2; // 2-way set associative
    // constexpr static uint8_t NUM_CACHE_LINES =
    //    (CACHE_SIZE / CACHE_LINE_SIZE); // 64 lines total
    // constexpr static uint8_t NUM_SETS = (NUM_CACHE_LINES / NUM_WAYS); // 32
    // sets

    void icache_load_line_from_rom(uint32_t addr, uint32_t index);

public:
    I_Cache(ROM *rom);
    ~I_Cache(void);

    void fetch_instruction(uint32_t addr, uint32_t *instruction);
};

class D_Cache {
private:
    constexpr static uint64_t CACHE_SIZE = 256;     // Cache Size 256KB
    constexpr static uint64_t CACHE_LINE_SIZE = 16; // CacheLine Size 16KB
    constexpr static uint64_t CACHE_LINE_NUM =
        CACHE_SIZE / CACHE_LINE_SIZE; // Cache line 16

    constexpr static uint64_t CACHE_LINE_OFFSET_BITS = 4; // 2 ^ 4 = 16
    constexpr static uint64_t CACHE_INDEX_BITS = 4;       // 2 ^ 4 = 16
    constexpr static uint64_t CACHE_OFFSET_MASK =
        (1 << CACHE_LINE_OFFSET_BITS) - 1; // 0

    typedef struct CacheLine {
        uint32_t tag;                  // Tag bits
        uint8_t data[CACHE_LINE_SIZE]; // Data bytes
        bool valid;                    // Valid bit
        bool dirty;                    // Dirty bit
    } CacheLine;

    CacheLine *const CACHE_MEM;
    RAM *const ram;

    // constexpr static uint8_t NUM_WAYS = 2; // 2-way set associative
    // constexpr static uint8_t NUM_CACHE_LINES =
    //    (CACHE_SIZE / CACHE_LINE_SIZE); // 64 lines total
    // constexpr static uint8_t NUM_SETS = (NUM_CACHE_LINES / NUM_WAYS); // 32
    // sets

    void dcache_write_back_to_ram(uint32_t old_tag, uint32_t index);
    void dcache_load_line_from_ram(uint32_t addr, uint32_t index);

public:
    D_Cache(RAM *ram);
    ~D_Cache(void);

    uint64_t D_cache_read(uint32_t addr, uint8_t size, uint64_t *values);
    uint64_t D_cache_write(uint32_t addr, uint8_t size, uint64_t values);
};

#endif //__CACHE_H__
