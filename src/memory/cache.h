#ifndef __CACHE_H__
#define __CACHE_H__

#include <array>
#include <cstdint>

#include "utils/utils.h"
#include "core/isa/register.h"

#include "device/ram.h"
#include "device/rom.h"
#include "device/device.h"

// Per-cache hit/miss statistics (no global state).
struct CacheStats {
    uint64_t hits = 0;
    uint64_t misses = 0;
};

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
        uint32_t tag = 0;                          // Tag bits
        std::array<uint8_t, CACHE_LINE_SIZE> data; // Data bytes
        bool valid = false;                        // Valid bit
        bool dirty = false;                        // Dirty bit
    } CacheLine;

    std::array<CacheLine, CACHE_LINE_NUM> cache_mem;
    ROM *const rom;

    CacheStats stats;

    // constexpr static uint8_t NUM_WAYS = 2; // 2-way set associative
    // constexpr static uint8_t NUM_CACHE_LINES =
    //    (CACHE_SIZE / CACHE_LINE_SIZE); // 64 lines total
    // constexpr static uint8_t NUM_SETS = (NUM_CACHE_LINES / NUM_WAYS); // 32
    // sets

    void icache_load_line_from_rom(uint32_t addr, uint32_t index);

public:
    I_Cache(ROM *rom);

    void fetch_instruction(uint32_t addr, uint32_t *instruction);

    const CacheStats &get_stats(void) const { return this->stats; }
};

class D_Cache : public Device {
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
        uint32_t tag = 0;                          // Tag bits
        std::array<uint8_t, CACHE_LINE_SIZE> data; // Data bytes
        bool valid = false;                        // Valid bit
        bool dirty = false;                        // Dirty bit
    } CacheLine;

    std::array<CacheLine, CACHE_LINE_NUM> cache_mem;
    RAM *const ram;

    CacheStats stats;

    // constexpr static uint8_t NUM_WAYS = 2; // 2-way set associative
    // constexpr static uint8_t NUM_CACHE_LINES =
    //    (CACHE_SIZE / CACHE_LINE_SIZE); // 64 lines total
    // constexpr static uint8_t NUM_SETS = (NUM_CACHE_LINES / NUM_WAYS); // 32
    // sets

    void dcache_write_back_to_ram(uint32_t old_tag, uint32_t index);
    void dcache_load_line_from_ram(uint32_t addr, uint32_t index);

public:
    D_Cache(RAM *ram);

    // Device interface: routes RAM-range accesses through the cache.
    uint64_t read(const uint64_t addr, const uint8_t size,
                  uint64_t *values) override;
    uint64_t write(const uint64_t addr, const uint8_t size,
                   const uint64_t values) override;

    uint64_t D_cache_read(uint32_t addr, uint8_t size, uint64_t *values);
    uint64_t D_cache_write(uint32_t addr, uint8_t size, uint64_t values);

    const CacheStats &get_stats(void) const { return this->stats; }
};

#endif //__CACHE_H__
