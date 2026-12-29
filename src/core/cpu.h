#ifndef __CPU_H__
#define __CPU_H__

#include <array>
#include <cstdint>
#include <memory>

#include "utils/utils.h"
#include "memory/cache.h"
#include "memory/bus.h"
#include "core/isa/register.h"
#include "core/isa/csr.h"

class CPU {
private:
    // Bus and instruction cache, owned by the CPU.
    std::unique_ptr<Bus> bus;
    std::unique_ptr<I_Cache> icache;

    // Register Files
    std::array<uint32_t, 32> reg;
    uint32_t pc;

    // Machine-mode CSRs. Only the subset needed for traps/interrupts exists;
    // unimplemented addresses read back as zero.
    uint32_t mstatus;
    uint32_t misa;
    uint32_t mie;
    uint32_t mtvec;
    uint32_t mscratch;
    uint32_t mepc;
    uint32_t mcause;
    uint32_t mtval;
    uint32_t mip;

    // Current privilege level (PRIV_M after reset).
    uint32_t priv;

    // Set when the current instruction took a trap, so decode_exec knows not
    // to overwrite pc with the sequential dnpc.
    bool trap_taken;

    // Instruction execution trace (NEMU-style itrace) switch
    bool trace_on;

    void decode_operand(uint32_t instruction, uint32_t *rd, uint32_t *src1,
                        uint32_t *src2, uint32_t *imm, int32_t type);

    void raise_fault(uint64_t err, uint32_t tval);
    void raise_illegal(uint32_t ins);

    // CSR access helpers.
    uint32_t read_csr(uint32_t addr) const;
    void write_csr(uint32_t addr, uint32_t value);

    // Deliver a trap to the M-mode handler at mtvec.
    void take_trap(uint32_t cause, uint32_t tval, bool is_interrupt);

    // Execute a csrr* instruction (opcode 0x73, funct3 != 0).
    void exec_csr(uint32_t ins, uint32_t funct3, uint32_t rd, uint32_t src1);

public:
    CPU();

    // Load program && init Reg and ROM. Returns OK or an error code.
    uint64_t cpu_init(const char *filename);

    // fecth ins from ROM
    void ifetch(uint32_t *);

    void decode_exec(const uint32_t ins);

    // Sample device interrupt lines and take a pending interrupt if enabled.
    // Called at every instruction boundary (start of ifetch).
    void check_interrupt(void);

    void debug_reg(void) const;

    uint32_t get_reg(uint32_t idx) const { return this->reg[idx]; }
    uint32_t get_pc(void) const { return this->pc; }

    // CSR / privilege inspection (used by tests).
    uint32_t get_csr(uint32_t addr) const { return read_csr(addr); }
    uint32_t get_priv(void) const { return this->priv; }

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
