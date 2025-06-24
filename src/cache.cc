#include <bits/stdint-uintn.h>
#include <cstdint>
#include <cstring>

#include "bus.h"
#include "cache.h"
#include "debug.h"

uint32_t hits = 0;
uint32_t misses = 0;

I_Cache::I_Cache(void) : CACHE_MEM(new CacheLine[CACHE_LINE_NUM]) {
    assert(this->CACHE_MEM != nullptr);

    for (uint64_t i = 0; i < CACHE_LINE_NUM; i++) {
        this->CACHE_MEM[i].tag = 0x0000'0000;
        this->CACHE_MEM[i].valid = false;
        this->CACHE_MEM[i].dirty = false;
        memset(this->CACHE_MEM[i].data, 0x00, CACHE_LINE_SIZE);
    }

    Log("cache area [%p, %p]", this->CACHE_MEM,
        this->CACHE_MEM + CACHE_LINE_NUM);
}

inline void I_Cache::icache_load_line_from_ram(uint32_t addr, uint32_t index) {
    uint32_t line_start_addr = addr & ~(CACHE_LINE_SIZE - 1); // 对齐到行首
    for (uint8_t i = 0; i < CACHE_LINE_SIZE; i++) {
        uint64_t value = 0x0000'0000;
        if ((line_start_addr + i) < RAM_Base + RAM_Size) {
            Bus::read(line_start_addr + i, 8, &value);
            this->CACHE_MEM[index].data[i] = value;
        }
    }
}

void I_Cache::fetch_instruction(uint32_t addr, uint32_t *instruction) {
    uint32_t offset = addr & CACHE_OFFSET_MASK;
    uint32_t index = (addr >> CACHE_LINE_OFFSET_BITS) & (CACHE_LINE_NUM - 1);
    uint32_t tag = addr >> (CACHE_LINE_OFFSET_BITS + CACHE_INDEX_BITS);

    CacheLine *line = &(this->CACHE_MEM[index]);

    if (line->valid && line->tag == tag) {
        // Cache Hit!
        hits++;
    } else {
        // Cache Miss!
        misses++;
        // 从内存加载数据到缓存行
        icache_load_line_from_ram(addr, index);
        // 更新标记和有效位
        line->tag = tag;
        line->valid = true;
    }

    *instruction = *(uint32_t *)(line->data + offset);
}

I_Cache::~I_Cache(void) { delete[] CACHE_MEM; }
