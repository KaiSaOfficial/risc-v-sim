#ifndef __ISA_TEST_HELPER_H__
#define __ISA_TEST_HELPER_H__

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

#include "core/cpu.h"

// ---------------------------------------------------------------------------
// Tiny assembler helpers for building RV32IM test programs as raw words.
// ---------------------------------------------------------------------------

static inline uint32_t enc_r(uint32_t funct7, uint32_t rs2, uint32_t rs1,
                             uint32_t funct3, uint32_t rd) {
    return (funct7 << 25) | (rs2 << 20) | (rs1 << 15) | (funct3 << 12) |
           (rd << 7) | 0x33u;
}

static inline uint32_t enc_i(int32_t imm, uint32_t rs1, uint32_t funct3,
                             uint32_t rd, uint32_t opcode = 0x13u) {
    return ((uint32_t)(imm & 0xfff) << 20) | (rs1 << 15) | (funct3 << 12) |
           (rd << 7) | opcode;
}

static inline uint32_t enc_s(int32_t imm, uint32_t rs2, uint32_t rs1,
                             uint32_t funct3) {
    uint32_t u = (uint32_t)imm;
    return (((u >> 5) & 0x7f) << 25) | (rs2 << 20) | (rs1 << 15) |
           (funct3 << 12) | ((u & 0x1f) << 7) | 0x23u;
}

static inline uint32_t enc_b(int32_t imm, uint32_t rs2, uint32_t rs1,
                             uint32_t funct3) {
    uint32_t u = (uint32_t)imm;
    return (((u >> 12) & 1) << 31) | (((u >> 5) & 0x3f) << 25) | (rs2 << 20) |
           (rs1 << 15) | (funct3 << 12) | (((u >> 1) & 0xf) << 8) |
           (((u >> 11) & 1) << 7) | 0x63u;
}

static inline uint32_t enc_u(uint32_t imm20, uint32_t rd, uint32_t opcode) {
    return (imm20 << 12) | (rd << 7) | opcode;
}

static inline uint32_t enc_j(int32_t imm, uint32_t rd) {
    uint32_t u = (uint32_t)imm;
    return (((u >> 20) & 1) << 31) | (((u >> 1) & 0x3ff) << 21) |
           (((u >> 11) & 1) << 20) | (((u >> 12) & 0xff) << 12) | (rd << 7) |
           0x6fu;
}

static inline uint32_t enc_ebreak(void) { return 0x00100073u; }

// CSR / environment instruction constructors --------------------------------
// funct3: 1=csrrw 2=csrrs 3=csrrc 5=csrrwi 6=csrrsi 7=csrrci
static inline uint32_t enc_csr(uint32_t csr, uint32_t rs1, uint32_t funct3,
                               uint32_t rd) {
    return (csr << 20) | (rs1 << 15) | (funct3 << 12) | (rd << 7) | 0x73u;
}
static inline uint32_t csrrw(uint32_t rd, uint32_t csr, uint32_t rs1) {
    return enc_csr(csr, rs1, 1, rd);
}
static inline uint32_t csrrs(uint32_t rd, uint32_t csr, uint32_t rs1) {
    return enc_csr(csr, rs1, 2, rd);
}
static inline uint32_t csrrc(uint32_t rd, uint32_t csr, uint32_t rs1) {
    return enc_csr(csr, rs1, 3, rd);
}
static inline uint32_t csrrwi(uint32_t rd, uint32_t csr, uint32_t zimm) {
    return enc_csr(csr, zimm, 5, rd);
}
static inline uint32_t csrrsi(uint32_t rd, uint32_t csr, uint32_t zimm) {
    return enc_csr(csr, zimm, 6, rd);
}
static inline uint32_t csrrci(uint32_t rd, uint32_t csr, uint32_t zimm) {
    return enc_csr(csr, zimm, 7, rd);
}
static inline uint32_t enc_ecall(void) { return 0x00000073u; }
static inline uint32_t enc_mret(void) { return 0x30200073u; }
static inline uint32_t enc_nop(void) { return 0x00000013u; }

// Common instruction constructors -------------------------------------------
static inline uint32_t addi(uint32_t rd, uint32_t rs1, int32_t imm) {
    return enc_i(imm, rs1, 0, rd);
}
static inline uint32_t lui(uint32_t rd, uint32_t imm20) {
    return enc_u(imm20, rd, 0x37u);
}
static inline uint32_t lw(uint32_t rd, uint32_t rs1, int32_t imm) {
    return enc_i(imm, rs1, 2, rd, 0x03u);
}
static inline uint32_t sw(uint32_t rs2, uint32_t rs1, int32_t imm) {
    return enc_s(imm, rs2, rs1, 2);
}
static inline uint32_t sb(uint32_t rs2, uint32_t rs1, int32_t imm) {
    return enc_s(imm, rs2, rs1, 0);
}

// Register numbers ----------------------------------------------------------
enum {
    ZERO = 0,
    RA = 1,
    SP = 2,
    GP = 3,
    TP = 4,
    T0 = 5,
    T1 = 6,
    T2 = 7,
    S0 = 8,
    S1 = 9,
    A0 = 10,
    A1 = 11,
    A2 = 12,
    A3 = 13,
    A4 = 14,
    A5 = 15,
    A6 = 16,
    A7 = 17,
    S2 = 18,
    S3 = 19,
    S4 = 20,
    S5 = 21,
    S6 = 22,
    S7 = 23,
    S8 = 24,
    S9 = 25,
    S10 = 26,
    S11 = 27,
    T3 = 28,
    T4 = 29,
    T5 = 30,
    T6 = 31,
};

// ---------------------------------------------------------------------------
// Test harness: writes the program to a temp file, boots a fresh CPU and
// runs until CPU_STOP / CPU_ABORT.
// ---------------------------------------------------------------------------
class IsaHarness {
private:
    std::string path_;

public:
    IsaHarness(void) {
        static int counter = 0;
        path_ = "/tmp/riscv_sim_test_" + std::to_string(counter++) + ".bin";
    }

    ~IsaHarness(void) { remove(path_.c_str()); }

    // Load program words into a fresh CPU.
    void load(const std::vector<uint32_t> &program, CPU &cpu) {
        FILE *f = fopen(path_.c_str(), "wb");
        if (!f) {
            fprintf(stderr, "cannot create temp file %s\n", path_.c_str());
            exit(1);
        }
        for (uint32_t w : program) {
            uint8_t bytes[4] = {(uint8_t)(w & 0xff), (uint8_t)((w >> 8) & 0xff),
                                (uint8_t)((w >> 16) & 0xff),
                                (uint8_t)((w >> 24) & 0xff)};
            fwrite(bytes, 1, 4, f);
        }
        fclose(f);
        cpu.cpu_init(path_.c_str());
    }

    // Run the loaded program to completion.
    void run(CPU &cpu) {
        uint32_t ins;
        while (cpu.state.state == CPU_RUNNING) {
            cpu.ifetch(&ins);
            cpu.decode_exec(ins);
        }
    }

    // Convenience: load + run.
    void execute(const std::vector<uint32_t> &program, CPU &cpu) {
        load(program, cpu);
        run(cpu);
    }
};

#endif //__ISA_TEST_HELPER_H__
