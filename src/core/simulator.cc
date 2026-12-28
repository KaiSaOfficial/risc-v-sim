#include "core/simulator.h"
#include "utils/debug.h"

Simulator::Simulator() {}

uint64_t Simulator::load(const char *filename) {
    return cpu.cpu_init(filename);
}

void Simulator::run(void) {
    uint32_t ins;

    while (cpu.state.state == CPU_RUNNING) {
        cpu.ifetch(&ins);
        cpu.decode_exec(ins);
    }
}

void Simulator::dump_regs(void) const {
    cpu.debug_reg();

    const CacheStats &ic = cpu.get_icache_stats();
    const CacheStats &dc = cpu.get_dcache_stats();
    Log("Ins. Cache Hits: %llu, Misses: %llu", (unsigned long long)ic.hits,
        (unsigned long long)ic.misses);
    Log("Data Cache Hits: %llu, Misses: %llu", (unsigned long long)dc.hits,
        (unsigned long long)dc.misses);
}

Simulator::~Simulator() {}
