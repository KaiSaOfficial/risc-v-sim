#include <cstdint>
#include <cstring>

#include "memory/bus.h"
#include "memory/cache.h"
#include "utils/debug.h"

uint32_t I_Cache_Hits = 0;
uint32_t I_Cache_Misses = 0;
uint32_t D_Cache_Hits = 0;
uint32_t D_Cache_Misses = 0;

I_Cache::I_Cache(ROM *rom) : rom(rom) {
    if (this->rom == nullptr) {
        Error("I_Cache: null ROM device");
    }

    for (auto &line : this->cache_mem) {
        line.tag = 0x0000'0000;
        line.valid = false;
        line.dirty = false;
        line.data.fill(0x00);
    }

    Log("cache area [%p, %p]", this->cache_mem.data(),
        this->cache_mem.data() + this->cache_mem.size());
}

void I_Cache::icache_load_line_from_rom(uint32_t addr, uint32_t index) {
    uint32_t line_start_addr =
        addr & ~(CACHE_LINE_SIZE - 1); // align to line start
    for (uint8_t i = 0; i < CACHE_LINE_SIZE; i++) {
        uint64_t value = 0x0000'0000;
        if ((line_start_addr + i) >= FLASH_Base &&
            (line_start_addr + i) < FLASH_Base + FLASH_Size) {
            rom->read(line_start_addr + i, 8, &value);
            this->cache_mem[index].data[i] = value;
        }
    }
}

void I_Cache::fetch_instruction(uint32_t addr, uint32_t *instruction) {
    uint32_t offset = addr & CACHE_OFFSET_MASK;
    uint32_t index = (addr >> CACHE_LINE_OFFSET_BITS) & (CACHE_LINE_NUM - 1);
    uint32_t tag = addr >> (CACHE_LINE_OFFSET_BITS + CACHE_INDEX_BITS);

    CacheLine *line = &this->cache_mem[index];

    if (line->valid && line->tag == tag) {
        // Cache Hit!
        I_Cache_Hits++;
    } else {
        // Cache Miss!
        I_Cache_Misses++;
        // load the cache line from memory
        icache_load_line_from_rom(addr, index);
        // update the tag and valid bit
        line->tag = tag;
        line->valid = true;
    }

    *instruction = *(uint32_t *)(line->data.data() + offset);
}

D_Cache::D_Cache(RAM *ram) : ram(ram) {
    if (this->ram == nullptr) {
        Error("D_Cache: null RAM device");
    }

    for (auto &line : this->cache_mem) {
        line.tag = 0x0000'0000;
        line.valid = false;
        line.dirty = false;
        line.data.fill(0x00);
    }

    Log("D_cache area [%p, %p]", this->cache_mem.data(),
        this->cache_mem.data() + this->cache_mem.size());
}

void D_Cache::dcache_write_back_to_ram(uint32_t old_tag, uint32_t index) {
    uint32_t line_start_addr =
        (old_tag << (CACHE_LINE_OFFSET_BITS + CACHE_INDEX_BITS)) |
        (index << CACHE_LINE_OFFSET_BITS);

    for (uint8_t i = 0; i < CACHE_LINE_SIZE; i++) {
        if ((line_start_addr + i) >= RAM_Base &&
            (line_start_addr + i) < RAM_Base + RAM_Size) {
            ram->write(line_start_addr + i, 8, this->cache_mem[index].data[i]);
        }
    }
}

void D_Cache::dcache_load_line_from_ram(uint32_t addr, uint32_t index) {
    uint32_t line_start_addr =
        addr & ~(CACHE_LINE_SIZE - 1); // align to line start

    uint64_t value = 0x0000'0000;
    for (uint8_t i = 0; i < CACHE_LINE_SIZE; i++) {
        if ((line_start_addr + i) >= RAM_Base &&
            (line_start_addr + i) < RAM_Base + RAM_Size) {
            ram->read(line_start_addr + i, 8, &value);
            this->cache_mem[index].data[i] = value;
        }
    }
}

uint64_t D_Cache::D_cache_read(uint32_t addr, uint8_t size, uint64_t *values) {
    uint32_t offset = addr & CACHE_OFFSET_MASK;
    uint32_t index = (addr >> CACHE_LINE_OFFSET_BITS) & (CACHE_LINE_NUM - 1);
    uint32_t tag = addr >> (CACHE_LINE_OFFSET_BITS + CACHE_INDEX_BITS);

    CacheLine *line = &this->cache_mem[index];

    if (!line->valid || line->tag != tag) { // Cache Miss
        D_Cache_Misses++;

        // write-back policy: flush the dirty line to memory before replacing
        if (line->valid && line->dirty) {
            dcache_write_back_to_ram(line->tag, index);
        }

        // load the new line from memory
        dcache_load_line_from_ram(addr, index);
        line->tag = tag;
        line->valid = true;
        line->dirty = false; // the newly loaded line is clean
    } else {                 // Cache Hit
        D_Cache_Hits++;
    }

    // read data from the cache line
    uint32_t data = 0;

    if (size == 32) {
        data = *(uint32_t *)(line->data.data() + offset);
    } else if (size == 16) {
        data = *(uint16_t *)(line->data.data() + offset);
    } else if (size == 8) {
        data = *(uint8_t *)(line->data.data() + offset);
    }

    *values = data;

    return OK;
}

uint64_t D_Cache::D_cache_write(uint32_t addr, uint8_t size,
                                const uint64_t values) {
    uint32_t offset = addr & CACHE_OFFSET_MASK;
    uint32_t index = (addr >> CACHE_LINE_OFFSET_BITS) & (CACHE_LINE_NUM - 1);
    uint32_t tag = addr >> (CACHE_LINE_OFFSET_BITS + CACHE_INDEX_BITS);

    CacheLine *line = &this->cache_mem[index];

    if (!line->valid || line->tag != tag) { // Cache Miss
        D_Cache_Misses++;

        // write-back policy: flush the dirty line to memory before replacing
        if (line->valid && line->dirty) {
            dcache_write_back_to_ram(line->tag, index);
        }

        // load the new line from memory
        dcache_load_line_from_ram(addr, index);
        line->tag = tag;
        line->valid = true;
        line->dirty = true; // the newly loaded line is dirty
    } else {                // Cache Hit
        D_Cache_Hits++;
        line->dirty = true; // mark as dirty
    }

    uint32_t data = (uint32_t)values;
    // write the data into the cache line
    if (size == 32) {
        *(uint32_t *)(line->data.data() + offset) = data;
    } else if (size == 16) {
        *(uint16_t *)(line->data.data() + offset) = data;
    } else if (size == 8) {
        *(uint8_t *)(line->data.data() + offset) = data;
    }

    return OK;
}

uint64_t D_Cache::read(const uint64_t addr, const uint8_t size,
                       uint64_t *values) {
    return D_cache_read(static_cast<uint32_t>(addr), size, values);
}

uint64_t D_Cache::write(const uint64_t addr, const uint8_t size,
                        const uint64_t values) {
    return D_cache_write(static_cast<uint32_t>(addr), size, values);
}