#include "core/simulator.h"
#include "utils/debug.h"

extern uint32_t I_Cache_Hits;
extern uint32_t I_Cache_Misses;
extern uint32_t D_Cache_Hits;
extern uint32_t D_Cache_Misses;

Simulator::Simulator() {}

void Simulator::load(const char *filename) { cpu.cpu_init(filename); }

void Simulator::run(void) {
    uint32_t ins;

    while (cpu.state.state == CPU_RUNNING) {
        cpu.ifetch(&ins);
        cpu.decode_exec(ins);
    }
}

void Simulator::dump_regs(void) const {
    cpu.debug_reg();
    Log("Ins. Cache Hits: %u, Misses: %u", I_Cache_Hits, I_Cache_Misses);
    Log("Data Cache Hits: %u, Misses: %u", D_Cache_Hits, D_Cache_Misses);
}

Simulator::~Simulator() {}
