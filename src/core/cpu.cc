#include <array>
#include <cstdint>
#include <cstring>
#include <memory>

#include "memory/cache.h"
#include "utils/utils.h"
#include "core/cpu.h"
#include "core/isa/inst.h"
#include "core/isa/decoder.h"
#include "utils/debug.h"

void set_nemu_state(CPU *cpu, CPU_State state, uint32_t pc, uint32_t halt_ret) {
    cpu->state.state = state;
    cpu->state.halt_pc = pc;
    cpu->state.halt_ret = halt_ret;
}

static inline uint32_t div_signed(int32_t a, int32_t b) {
    if (b == 0) {
        return 0xffff'ffffu;
    }
    if (a == INT32_MIN && b == -1) {
        return static_cast<uint32_t>(INT32_MIN);
    }
    return static_cast<uint32_t>(a / b);
}

static inline uint32_t rem_signed(int32_t a, int32_t b) {
    if (b == 0) {
        return static_cast<uint32_t>(a);
    }
    if (a == INT32_MIN && b == -1) {
        return 0;
    }
    return static_cast<uint32_t>(a % b);
}

static inline uint32_t div_unsigned(uint32_t a, uint32_t b) {
    if (b == 0) {
        return 0xffff'ffffu;
    }
    return a / b;
}

static inline uint32_t rem_unsigned(uint32_t a, uint32_t b) {
    if (b == 0) {
        return a;
    }
    return a % b;
}

void CPU::raise_fault(uint64_t cause) {
    set_nemu_state(this, CPU_ABORT, this->pc, static_cast<uint32_t>(cause));
}

CPU::CPU(void)
    : bus(std::make_unique<Bus>()),
      icache(std::make_unique<I_Cache>(bus->get_rom())),
      reg(),
      trace_on(false) {
    this->reg.fill(0x0000'0000);
    Log("physical reg area [%p, %p]", this->reg.data(),
        this->reg.data() + this->reg.size());

    this->pc = 0x0800'0000;

    set_nemu_state(this, CPU_STOP, 0x0800'0000, 0x8000'0000);
}

uint64_t CPU::cpu_init(const char *filename) {
    // load Bin
    uint64_t err = this->bus->init(filename);
    if (err != OK) {
        return err;
    }

    // $0: 0000'0000
    this->reg[0] = 0x0000'0000;

    set_nemu_state(this, CPU_RUNNING, 0x0800'0000, 0x8000'0000);
    return OK;
}

void CPU::ifetch(uint32_t *ins) { icache->fetch_instruction(pc, ins); }

inline void CPU::decode_operand(uint32_t instruction, uint32_t *rd,
                                uint32_t *src1, uint32_t *src2, uint32_t *imm,
                                int32_t type) {
    uint8_t rs1 = (instruction >> 15) & 0x1f;
    uint8_t rs2 = (instruction >> 20) & 0x1f;
    *rd = (instruction >> 7) & 0x1f;

    switch (type) {
        case TYPE_I: {
            *src1 = this->reg[rs1];
            // I 12-bits
            *imm = ((instruction >> 20) & 0xff'f) & 0xfff;

            if (*imm & 0x0800) {
                *imm |= 0xffff'f000;
            }

            break;
        }
        case TYPE_U: {
            // U 20-bits
            *imm = (((instruction >> 12) & 0xf'ffff) & 0xf'ffff) << 12;

            break;
        }
        case TYPE_S: {
            *src1 = this->reg[rs1];
            *src2 = this->reg[rs2];
            *imm = (((instruction >> 7) & 0x1f) |
                    (((instruction >> 25) & 0x7f) << 5));

            *imm = *imm & 0x0fff;

            if (*imm & 0x0800) {
                *imm |= 0xffff'f000;
            }

            break;
        }
        case TYPE_J: {
            *imm = ((((instruction >> 12) & 0xff) << 11) |
                    (((instruction >> 20) & 0x01) << 10) |
                    ((instruction >> 21) & 0x3'ff) |
                    (((instruction >> 31) & 0x01) << 19));

            *imm = *imm << 1;

            if (*imm & 0x0010'0000) {
                *imm |= 0xfff00000;
            }

            break;
        }
        case TYPE_B: {
            *src1 = this->reg[rs1];
            *src2 = this->reg[rs2];
            *imm = ((((instruction >> 7) & 0x01) << 10) |
                    ((instruction >> 8) & 0x0f) |
                    (((instruction >> 25) & 0x3f) << 4) |
                    (((instruction >> 31) & 0x01) << 11));

            // B 13-bits
            *imm = *imm << 1;

            if (*imm & 0x1000) {
                *imm |= 0xffff'e000;
            }

            break;
        }
        case TYPE_R: {
            *src1 = this->reg[rs1];
            *src2 = this->reg[rs2];

            break;
        }
    }
}

void CPU::decode_exec(const uint32_t ins) {
    uint32_t rd = 0;
    uint32_t src1 = 0, src2 = 0;
    uint32_t imm = 0;

    static uint32_t dnpc = 0;
    uint32_t snpc = this->pc + 4;
    dnpc = snpc;

    // Captured for the optional trace line printed after execution.
    const uint32_t trace_pc = this->pc;
    const char *inst_name = "unknown";
    int32_t inst_type = TYPE_N;

#define INSTPAT_MATCH(ins, name, type, ... /* execute body */) \
    {                                                          \
        inst_name = #name;                                     \
        inst_type = concat(TYPE_, type);                       \
        this->decode_operand(ins, &rd, &src1, &src2, &imm,     \
                             concat(TYPE_, type));             \
        __VA_ARGS__;                                           \
    }

    INSTPAT_START()

    INSTPAT("??????? ????? ????? 000 ????? 00100 11", addi, I,
            R(rd) = src1 + imm);
    INSTPAT("??????? ????? ????? ??? ????? 01101 11", lui, U, R(rd) = imm);
    INSTPAT("??????? ????? ????? ??? ????? 00101 11", auipc, U,
            R(rd) = this->pc + imm);
    INSTPAT(
        "??????? ????? ????? 010 ????? 00000 11", lw, I,
        uint64_t tmp = 0x0000'0000;
        uint64_t err = Mr(src1 + imm, 32, &tmp); if (err != OK) {
            this->raise_fault(err);
        } else { R(rd) = (tmp & 0xffff'ffff); });
    INSTPAT(
        "??????? ????? ????? 100 ????? 00000 11", lbu, I,
        uint64_t tmp = 0x0000'0000;
        uint64_t err = Mr(src1 + imm, 8, &tmp); if (err != OK) {
            this->raise_fault(err);
        } else { R(rd) = (tmp & 0xffff'ffff); });
    INSTPAT(
        "??????? ????? ????? 000 ????? 00000 11", lb, I, uint64_t tmp = 0;
        uint64_t err = Mr(src1 + imm, 8, &tmp); if (err != OK) {
            this->raise_fault(err);
        } else { R(rd) = (int32_t)(int8_t)(tmp & 0xff); });
    INSTPAT(
        "??????? ????? ????? 001 ????? 00000 11", lh, I, uint64_t tmp = 0;
        uint64_t err = Mr(src1 + imm, 16, &tmp); if (err != OK) {
            this->raise_fault(err);
        } else { R(rd) = (int32_t)(int16_t)(tmp & 0xffff); });
    INSTPAT(
        "??????? ????? ????? 101 ????? 00000 11", lhu, I, uint64_t tmp = 0;
        uint64_t err = Mr(src1 + imm, 16, &tmp); if (err != OK) {
            this->raise_fault(err);
        } else { R(rd) = (tmp & 0xffff); });
    INSTPAT("??????? ????? ????? 111 ????? 00100 11", andi, I,
            R(rd) = imm & src1);
    INSTPAT(
        "??????? ????? ????? 000 ????? 01000 11", sb, S,
        uint64_t err = Mw(src1 + imm, 8, src2);
        if (err != OK) { this->raise_fault(err); });
    INSTPAT(
        "??????? ????? ????? 010 ????? 01000 11", sw, S,
        uint64_t err = Mw(src1 + imm, 32, src2);
        if (err != OK) { this->raise_fault(err); });
    INSTPAT(
        "??????? ????? ????? 001 ????? 01000 11", sh, S,
        uint64_t err = Mw(src1 + imm, 16, src2);
        if (err != OK) { this->raise_fault(err); });
    INSTPAT("??????? ????? ????? ??? ????? 11011 11", jal, J,
            R(rd) = this->pc + 4;
            dnpc += imm - 4;);
    INSTPAT("??????? ????? ????? 100 ????? 00100 11", xori, I,
            R(rd) = src1 ^ imm);
    INSTPAT("??????? ????? ????? 110 ????? 00100 11", ori, I,
            R(rd) = src1 | imm);
    INSTPAT("0100000 ????? ????? 101 ????? 00100 11", srai, I,
            imm = imm & 0x0000'001f;
            R(rd) = (uint32_t)((int32_t)src1 >> imm));
    INSTPAT("0000000 ????? ????? 101 ????? 00100 11", srli, I,
            R(rd) = src1 >> (imm & 0x0000'001f));
    INSTPAT("0000000 ????? ????? 001 ????? 00100 11", slli, I,
            R(rd) = src1 << (imm & 0x0000'001f));
    INSTPAT("??????? ????? ????? 000 ????? 11001 11", jalr, I,
            R(rd) = this->pc + 4;
            dnpc = (src1 + imm) & ~1);
    INSTPAT("??????? ????? ????? 100 ????? 11000 11", blt, B,
            dnpc += (int32_t)src1 < (int32_t)src2 ? imm - 4 : 0);
    INSTPAT("??????? ????? ????? 110 ????? 11000 11", bltu, B,
            dnpc += (uint32_t)src1 < (uint32_t)src2 ? imm - 4 : 0);
    INSTPAT("??????? ????? ????? 101 ????? 11000 11", bge, B,
            dnpc += (int32_t)src1 >= (int32_t)src2 ? imm - 4 : 0);
    INSTPAT("??????? ????? ????? 111 ????? 11000 11", bgeu, B,
            dnpc += src1 >= src2 ? imm - 4 : 0;);
    INSTPAT("??????? ????? ????? 000 ????? 11000 11", beq, B,
            dnpc += src1 == src2 ? imm - 4 : 0;);
    INSTPAT("??????? ????? ????? 001 ????? 11000 11", bne, B,
            dnpc += src1 != src2 ? imm - 4 : 0;);
    INSTPAT("0100000 ????? ????? 101 ????? 01100 11", sra, R,
            R(rd) = (uint32_t)((int32_t)src1 >> (src2 & 0x1f)));
    INSTPAT("0000000 ????? ????? 101 ????? 01100 11", srl, R,
            R(rd) = src1 >> (src2 & 0x1f));
    INSTPAT("0000001 ????? ????? 110 ????? 01100 11", rem, R,
            R(rd) = rem_signed((int32_t)src1, (int32_t)src2));
    INSTPAT("0000001 ????? ????? 111 ????? 01100 11", remu, R,
            R(rd) = rem_unsigned(src1, src2));
    INSTPAT("0000001 ????? ????? 101 ????? 01100 11", divu, R,
            R(rd) = div_unsigned(src1, src2));
    INSTPAT("0000001 ????? ????? 100 ????? 01100 11", div, R,
            R(rd) = div_signed((int32_t)src1, (int32_t)src2));
    INSTPAT("0000001 ????? ????? 000 ????? 01100 11", mul, R,
            R(rd) = src1 * src2);
    INSTPAT("0000001 ????? ????? 001 ????? 01100 11", mulh, R, int32_t a = src1;
            int32_t b = src2; int64_t tmp = (int64_t)a * (int64_t)b;
            R(rd) = (tmp >> 32) & 0xffff'ffff);
    INSTPAT("0000001 ????? ????? 011 ????? 01100 11", mulhu, R,
            uint64_t tmp = (uint64_t)src1 * (uint64_t)src2;
            R(rd) = (tmp >> 32) & 0xffff'ffff);
    INSTPAT("0000000 ????? ????? 111 ????? 01100 11", and, R,
            R(rd) = src1 & src2);
    INSTPAT("0000000 ????? ????? 001 ????? 01100 11", sll, R,
            R(rd) = src1 << (src2 & 0x1f));
    INSTPAT("0000000 ????? ????? 000 ????? 01100 11", add, R,
            R(rd) = src1 + src2);
    INSTPAT("0100000 ????? ????? 000 ????? 01100 11", sub, R,
            R(rd) = src1 - src2);
    INSTPAT("0000000 ????? ????? 011 ????? 01100 11", sltu, R,
            R(rd) = (uint32_t)src1 < (uint32_t)src2 ? 1 : 0;);
    INSTPAT("??????? ????? ????? 011 ????? 00100 11", sltiu, I,
            R(rd) = (uint32_t)src1 < (uint32_t)imm ? 1 : 0);
    INSTPAT("??????? ????? ????? 010 ????? 00100 11", slti, I,
            R(rd) = (int32_t)src1 < (int32_t)imm ? 1 : 0);
    INSTPAT("0000000 ????? ????? 010 ????? 01100 11", slt, R,
            R(rd) = (int32_t)src1 < (int32_t)src2 ? 1 : 0);
    INSTPAT("0000000 ????? ????? 100 ????? 01100 11", xor, R,
            R(rd) = src1 ^ src2);
    INSTPAT("0000000 ????? ????? 110 ????? 01100 11", or, R,
            R(rd) = src1 | src2);
    INSTPAT("0000000 00001 00000 000 00000 11100 11", ebreak, N,
            set_nemu_state(this, CPU_STOP, this->pc, R(10))); // R(10) is $a0

    INSTPAT_END()

    R(0) = 0; // reset $zero to 0
    this->pc = dnpc;

    if (this->trace_on) {
        // Only R/I/U/J instructions write a destination register; S/B/N
        // (stores, branches, ebreak) do not.
        const bool writes_rd = (inst_type == TYPE_I || inst_type == TYPE_U ||
                                inst_type == TYPE_J || inst_type == TYPE_R);

        if (writes_rd) {
            fprintf(stderr, "0x%08x: %08x  %-8s %-4s <- 0x%08x\n",
                    (unsigned)trace_pc, (unsigned)ins, inst_name, reg_name(rd),
                    (unsigned)this->reg[rd]);
        } else {
            fprintf(stderr, "0x%08x: %08x  %-8s\n", (unsigned)trace_pc,
                    (unsigned)ins, inst_name);
        }
    }
};

void CPU::debug_reg(void) const { reg_display(this->reg.data()); }
