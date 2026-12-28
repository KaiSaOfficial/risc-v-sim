#include <cstdint>
#include <cstring>

#include "memory/bus.h"
#include "memory/cache.h"
#include "utils/debug.h"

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
        addr & ~(static_cast<uint32_t>(CACHE_LINE_SIZE) - 1); // align to line

    CacheLine &line = this->cache_mem[index];
    line.data.fill(0x00);

    // Copy the part of the line that actually falls inside FLASH in one go.
    uint64_t flash_end = FLASH_Base + FLASH_Size;
    if (line_start_addr >= FLASH_Base && line_start_addr < flash_end) {
        uint32_t nbytes = static_cast<uint32_t>(CACHE_LINE_SIZE);
        if (line_start_addr + nbytes > flash_end) {
            nbytes = static_cast<uint32_t>(flash_end - line_start_addr);
        }
        rom->read_block(line_start_addr, line.data.data(), nbytes);
    }
}

void I_Cache::fetch_instruction(uint32_t addr, uint32_t *instruction) {
    uint32_t offset = addr & CACHE_OFFSET_MASK;
    uint32_t index = (addr >> CACHE_LINE_OFFSET_BITS) & (CACHE_LINE_NUM - 1);
    uint32_t tag = addr >> (CACHE_LINE_OFFSET_BITS + CACHE_INDEX_BITS);

    CacheLine *line = &this->cache_mem[index];

    if (line->valid && line->tag == tag) {
        // Cache Hit!
        this->stats.hits++;
    } else {
        // Cache Miss!
        this->stats.misses++;
        // load the cache line from memory
        icache_load_line_from_rom(addr, index);
        // update the tag and valid bit
        line->tag = tag;
        line->valid = true;
    }

    if (offset + sizeof(uint32_t) > CACHE_LINE_SIZE) {
        // Instruction fetch straddling two cache lines: assemble it byte by
        // byte through this same path so each byte hits the right line.
        uint32_t value = 0;
        for (uint32_t i = 0; i < sizeof(uint32_t); i++) {
            uint32_t byte = 0;
            this->fetch_instruction(addr + i, &byte);
            value |= (byte & 0xff) << (i * 8);
        }
        *instruction = value;
        return;
    }

    std::memcpy(instruction, line->data.data() + offset, sizeof(uint32_t));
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

    uint64_t ram_end = RAM_Base + RAM_Size;
    if (line_start_addr < RAM_Base || line_start_addr >= ram_end) {
        return;
    }

    uint32_t nbytes = static_cast<uint32_t>(CACHE_LINE_SIZE);
    if (line_start_addr + nbytes > ram_end) {
        nbytes = static_cast<uint32_t>(ram_end - line_start_addr);
    }
    ram->write_block(line_start_addr, this->cache_mem[index].data.data(),
                     nbytes);
}

void D_Cache::dcache_load_line_from_ram(uint32_t addr, uint32_t index) {
    uint32_t line_start_addr =
        addr & ~(static_cast<uint32_t>(CACHE_LINE_SIZE) - 1); // align to line

    CacheLine &line = this->cache_mem[index];
    line.data.fill(0x00);

    uint64_t ram_end = RAM_Base + RAM_Size;
    if (line_start_addr < RAM_Base || line_start_addr >= ram_end) {
        return;
    }

    uint32_t nbytes = static_cast<uint32_t>(CACHE_LINE_SIZE);
    if (line_start_addr + nbytes > ram_end) {
        nbytes = static_cast<uint32_t>(ram_end - line_start_addr);
    }
    ram->read_block(line_start_addr, line.data.data(), nbytes);
}

uint64_t D_Cache::D_cache_read(uint32_t addr, uint8_t size,
                               uint64_t *values) {
    uint32_t nbytes = size / 8;
    uint32_t offset = addr & CACHE_OFFSET_MASK;

    if (offset + nbytes > CACHE_LINE_SIZE) {
        // The access straddles two cache lines: split it into byte accesses
        // that each land inside a single line.
        uint64_t result = 0;
        for (uint32_t i = 0; i < nbytes; i++) {
            uint64_t byte = 0;
            uint64_t err = this->D_cache_read(addr + i, 8, &byte);
            if (err != OK) {
                return err;
            }
            result |= (byte & 0xff) << (i * 8);
        }
        *values = result;
        return OK;
    }

    uint32_t index = (addr >> CACHE_LINE_OFFSET_BITS) & (CACHE_LINE_NUM - 1);
    uint32_t tag = addr >> (CACHE_LINE_OFFSET_BITS + CACHE_INDEX_BITS);

    CacheLine *line = &this->cache_mem[index];

    if (!line->valid || line->tag != tag) { // Cache Miss
        this->stats.misses++;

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
        this->stats.hits++;
    }

    // Read the data byte by byte: accesses may be unaligned, so a plain typed
    // load would be undefined behaviour.
    uint32_t data = 0;
    for (uint32_t i = 0; i < nbytes; i++) {
        data |= static_cast<uint32_t>(line->data[offset + i]) << (i * 8);
    }

    *values = data;

    return OK;
}

uint64_t D_Cache::D_cache_write(uint32_t addr, uint8_t size,
                                const uint64_t values) {
    uint32_t nbytes = size / 8;
    uint32_t offset = addr & CACHE_OFFSET_MASK;

    if (offset + nbytes > CACHE_LINE_SIZE) {
        // The access straddles two cache lines: split it into byte accesses.
        for (uint32_t i = 0; i < nbytes; i++) {
            uint64_t err =
                this->D_cache_write(addr + i, 8, (values >> (i * 8)) & 0xff);
            if (err != OK) {
                return err;
            }
        }
        return OK;
    }

    uint32_t index = (addr >> CACHE_LINE_OFFSET_BITS) & (CACHE_LINE_NUM - 1);
    uint32_t tag = addr >> (CACHE_LINE_OFFSET_BITS + CACHE_INDEX_BITS);

    CacheLine *line = &this->cache_mem[index];

    if (!line->valid || line->tag != tag) { // Cache Miss
        this->stats.misses++;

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
        this->stats.hits++;
        line->dirty = true; // mark as dirty
    }

    // Write the data byte by byte so unaligned accesses work.
    for (uint32_t i = 0; i < nbytes; i++) {
        line->data[offset + i] = static_cast<uint8_t>((values >> (i * 8)) & 0xff);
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
