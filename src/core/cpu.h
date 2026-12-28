#ifndef __CPU_H__
#define __CPU_H__

#include <array>
#include <cstdint>
#include <memory>

#include "utils/utils.h"
#include "memory/cache.h"
#include "memory/bus.h"
#include "core/isa/register.h"

class CPU {
private:
    // Bus and instruction cache, owned by the CPU.
    std::unique_ptr<Bus> bus;
    std::unique_ptr<I_Cache> icache;

    // Register Files
    std::array<uint32_t, 32> reg;
    uint32_t pc;

    // Instruction execution trace (NEMU-style itrace) switch
    bool trace_on;

    void decode_operand(uint32_t instruction, uint32_t *rd, uint32_t *src1,
                        uint32_t *src2, uint32_t *imm, int32_t type);

    void raise_fault(uint64_t cause);

public:
    CPU();

    // Load program && init Reg and ROM. Returns OK or an error code.
    uint64_t cpu_init(const char *filename);

    // fecth ins from ROM
    void ifetch(uint32_t *);

    void decode_exec(const uint32_t ins);

    void debug_reg(void) const;

    uint32_t get_reg(uint32_t idx) const { return this->reg[idx]; }
    uint32_t get_pc(void) const { return this->pc; }

    // Enable/disable per-instruction tracing (printed to stderr).
    void set_trace(bool on) { this->trace_on = on; }
    bool trace_enabled(void) const { return this->trace_on; }

    const CacheStats &get_icache_stats(void) const {
        return this->icache->get_stats();
    }
    const CacheStats &get_dcache_stats(void) const {
        return this->bus->get_dcache_stats();
    }

    // CPU state
    CPU_Info state;

    ~CPU() = default;
};

#endif //__CPU_H__
