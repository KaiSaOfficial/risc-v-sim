#ifndef __CACHE_H__
#define __CACHE_H__

#include <bits/stdint-uintn.h>
#include <cstdint>
#include "device/device.h"
#include "utils.h"
#include "bus.h"
#include "register.h"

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

    // constexpr static uint8_t NUM_WAYS = 2; // 2路组相联
    // constexpr static uint8_t NUM_CACHE_LINES =
    //    (CACHE_SIZE / CACHE_LINE_SIZE); // 64 lines total
    // constexpr static uint8_t NUM_SETS = (NUM_CACHE_LINES / NUM_WAYS); // 32
    // sets

public:
    I_Cache(void);

    void icache_load_line_from_ram(uint32_t addr, int index);
    void fetch_instruction(uint32_t addr, uint32_t *instruction);
};

#endif //__CACHE_H__
