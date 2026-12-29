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

// Map the emulator's internal bus error codes onto RISC-V exception causes.
static inline uint32_t fault_to_cause(uint64_t err) {
    // The bus error codes are negative ints; compare through explicit casts.
    if (err == static_cast<uint64_t>(LoadAccessFault)) {
        return CAUSE_LOAD_ACCESS_FAULT;
    }
    if (err == static_cast<uint64_t>(StoreAMOAccessFault)) {
        return CAUSE_STORE_ACCESS_FAULT;
    }
    if (err == static_cast<uint64_t>(IllegalInstruction)) {
        return CAUSE_ILLEGAL_INST;
    }
    return CAUSE_LOAD_ACCESS_FAULT;
}

void CPU::raise_fault(uint64_t err, uint32_t tval) {
    take_trap(fault_to_cause(err), tval, false);
}

void CPU::raise_illegal(uint32_t ins) {
    take_trap(CAUSE_ILLEGAL_INST, ins, false);
}

uint32_t CPU::read_csr(uint32_t addr) const {
    switch (addr) {
        case CSR_MSTATUS:
            return this->mstatus;
        case CSR_MISA:
            return this->misa;
        case CSR_MIE:
            return this->mie;
        case CSR_MTVEC:
            return this->mtvec;
        case CSR_MSCRATCH:
            return this->mscratch;
        case CSR_MEPC:
            return this->mepc;
        case CSR_MCAUSE:
            return this->mcause;
        case CSR_MTVAL:
            return this->mtval;
        case CSR_MIP:
            return this->mip;
        case CSR_MHARTID:
            return 0;
        default:
            return 0;
    }
}

void CPU::write_csr(uint32_t addr, uint32_t value) {
    switch (addr) {
        case CSR_MSTATUS:
            // Only MIE, MPIE and MPP are implemented.
            this->mstatus = value & (MSTATUS_MIE | MSTATUS_MPIE |
                                     MSTATUS_MPP_MASK);
            break;
        case CSR_MISA:
            // Read-only.
            break;
        case CSR_MIE:
            this->mie = value & (IRQ_MSIP | IRQ_MTIP | IRQ_MEIP);
            break;
        case CSR_MTVEC: {
            // Modes 2 and 3 are reserved; keep only the supported bits.
            uint32_t mode = value & MTVEC_MODE_MASK;
            if (mode != MTVEC_MODE_DIRECT && mode != MTVEC_MODE_VECTORED) {
                mode = MTVEC_MODE_DIRECT;
            }
            this->mtvec = (value & ~MTVEC_MODE_MASK) | mode;
            break;
        }
        case CSR_MSCRATCH:
            this->mscratch = value;
            break;
        case CSR_MEPC:
            this->mepc = value & ~0x3u; // RV32I instructions are 4-byte aligned
            break;
        case CSR_MCAUSE:
            this->mcause = value;
            break;
        case CSR_MTVAL:
            this->mtval = value;
            break;
        case CSR_MIP:
            // Only the software-interrupt pending bit is writable; MTIP and
            // MEIP are driven by hardware (timer / external devices).
            this->mip = (this->mip & ~IRQ_MSIP) | (value & IRQ_MSIP);
            break;
        default:
            break;
    }
}

void CPU::take_trap(uint32_t cause, uint32_t tval, bool is_interrupt) {
    uint32_t base = this->mtvec & ~MTVEC_MODE_MASK;
    uint32_t mode = this->mtvec & MTVEC_MODE_MASK;

    if (base == 0) {
        // No handler installed: keep the emulator's original behaviour and
        // abort so the failure is visible from the host.
        set_nemu_state(this, CPU_ABORT, this->pc, cause);
        this->trap_taken = true;
        return;
    }

    this->mepc = this->pc;
    this->mcause = (is_interrupt ? MCAUSE_INTERRUPT : 0u) | cause;
    this->mtval = tval;

    // Save MIE into MPIE, record the interrupted privilege, then enter M-mode
    // with interrupts globally disabled.
    if (this->mstatus & MSTATUS_MIE) {
        this->mstatus |= MSTATUS_MPIE;
    } else {
        this->mstatus &= ~MSTATUS_MPIE;
    }
    this->mstatus &= ~MSTATUS_MIE;
    this->mstatus = (this->mstatus & ~MSTATUS_MPP_MASK) |
                    (this->priv << MSTATUS_MPP_SHIFT);
    this->priv = PRIV_M;

    if (is_interrupt && mode == MTVEC_MODE_VECTORED) {
        this->pc = base + 4 * cause;
    } else {
        this->pc = base;
    }
    this->trap_taken = true;
}

void CPU::check_interrupt(void) {
    // MEIP is level-triggered by the external devices on the bus.
    if (this->bus->irq_pending()) {
        this->mip |= IRQ_MEIP;
    } else {
        this->mip &= ~IRQ_MEIP;
    }

    uint32_t pending = this->mip & this->mie &
                       (IRQ_MSIP | IRQ_MTIP | IRQ_MEIP);
    if (pending == 0) {
        return;
    }

    // Interrupts are enabled when MIE is set, or when running below M-mode
    // (where M-mode interrupts are always enabled).
    bool enabled = (this->mstatus & MSTATUS_MIE) || (this->priv < PRIV_M);
    if (!enabled) {
        return;
    }

    // Standard priority: MEI > MSI > MTI.
    if (pending & IRQ_MEIP) {
        this->mip &= ~IRQ_MEIP;
        take_trap(CAUSE_IRQ_MEI, 0, true);
    } else if (pending & IRQ_MSIP) {
        this->mip &= ~IRQ_MSIP;
        take_trap(CAUSE_IRQ_MSI, 0, true);
    } else if (pending & IRQ_MTIP) {
        this->mip &= ~IRQ_MTIP;
        take_trap(CAUSE_IRQ_MTI, 0, true);
    }
}

void CPU::exec_csr(uint32_t ins, uint32_t funct3, uint32_t rd, uint32_t src1) {
    uint32_t addr = (ins >> 20) & 0xfffu;
    uint32_t rs1_field = (ins >> 15) & 0x1fu;
    uint32_t old = read_csr(addr);

    // funct3 bit 2 selects the immediate (zimm) form, where the 5-bit rs1
    // field is the operand rather than a register number.
    uint32_t operand = (funct3 & 4u) ? rs1_field : src1;

    switch (funct3 & 3u) {
        case 1: // csrrw / csrrwi
            write_csr(addr, operand);
            break;
        case 2: // csrrs / csrrsi
            if (rs1_field != 0) {
                write_csr(addr, old | operand);
            }
            break;
        case 3: // csrrc / csrrci
            if (rs1_field != 0) {
                write_csr(addr, old & ~operand);
            }
            break;
        default:
            break;
    }

    if (rd != 0) {
        R(rd) = old;
    }
}

CPU::CPU(void)
    : bus(std::make_unique<Bus>()),
      icache(std::make_unique<I_Cache>(bus->get_rom())),
      reg(),
      mstatus(0),
      misa((1u << 30) | (1u << 8) | (1u << 12)), // RV32IM
      mie(0),
      mtvec(0),
      mscratch(0),
      mepc(0),
      mcause(0),
      mtval(0),
      mip(0),
      priv(PRIV_M),
      trap_taken(false),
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

    // Reset the CSR file and start in machine mode.
    this->mstatus = 0;
    this->misa = (1u << 30) | (1u << 8) | (1u << 12); // RV32IM
    this->mie = 0;
    this->mtvec = 0;
    this->mscratch = 0;
    this->mepc = 0;
    this->mcause = 0;
    this->mtval = 0;
    this->mip = 0;
    this->priv = PRIV_M;
    this->trap_taken = false;
    this->pc = 0x0800'0000;

    set_nemu_state(this, CPU_RUNNING, 0x0800'0000, 0x8000'0000);
    return OK;
}

void CPU::ifetch(uint32_t *ins) {
    // Interrupts are taken at instruction boundaries, before the fetch.
    check_interrupt();
    if (this->state.state != CPU_RUNNING) {
        return;
    }
    icache->fetch_instruction(pc, ins);
}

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
    // An interrupt may already have been taken at the fetch boundary.
    if (this->trap_taken) {
        this->trap_taken = false;
        return;
    }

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
    bool matched = false;

#define INSTPAT_MATCH(ins, name, type, ... /* execute body */) \
    {                                                          \
        matched = true;                                        \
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
            this->raise_fault(err, src1 + imm);
        } else { R(rd) = (tmp & 0xffff'ffff); });
    INSTPAT(
        "??????? ????? ????? 100 ????? 00000 11", lbu, I,
        uint64_t tmp = 0x0000'0000;
        uint64_t err = Mr(src1 + imm, 8, &tmp); if (err != OK) {
            this->raise_fault(err, src1 + imm);
        } else { R(rd) = (tmp & 0xffff'ffff); });
    INSTPAT(
        "??????? ????? ????? 000 ????? 00000 11", lb, I, uint64_t tmp = 0;
        uint64_t err = Mr(src1 + imm, 8, &tmp); if (err != OK) {
            this->raise_fault(err, src1 + imm);
        } else { R(rd) = (int32_t)(int8_t)(tmp & 0xff); });
    INSTPAT(
        "??????? ????? ????? 001 ????? 00000 11", lh, I, uint64_t tmp = 0;
        uint64_t err = Mr(src1 + imm, 16, &tmp); if (err != OK) {
            this->raise_fault(err, src1 + imm);
        } else { R(rd) = (int32_t)(int16_t)(tmp & 0xffff); });
    INSTPAT(
        "??????? ????? ????? 101 ????? 00000 11", lhu, I, uint64_t tmp = 0;
        uint64_t err = Mr(src1 + imm, 16, &tmp); if (err != OK) {
            this->raise_fault(err, src1 + imm);
        } else { R(rd) = (tmp & 0xffff); });
    INSTPAT("??????? ????? ????? 111 ????? 00100 11", andi, I,
            R(rd) = imm & src1);
    INSTPAT(
        "??????? ????? ????? 000 ????? 01000 11", sb, S,
        uint64_t err = Mw(src1 + imm, 8, src2);
        if (err != OK) { this->raise_fault(err, src1 + imm); });
    INSTPAT(
        "??????? ????? ????? 010 ????? 01000 11", sw, S,
        uint64_t err = Mw(src1 + imm, 32, src2);
        if (err != OK) { this->raise_fault(err, src1 + imm); });
    INSTPAT(
        "??????? ????? ????? 001 ????? 01000 11", sh, S,
        uint64_t err = Mw(src1 + imm, 16, src2);
        if (err != OK) { this->raise_fault(err, src1 + imm); });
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

    // --- Zicsr (opcode 1110011) ---
    INSTPAT("??????? ????? ????? 001 ????? 11100 11", csrrw, I,
            exec_csr(ins, 1, rd, src1));
    INSTPAT("??????? ????? ????? 010 ????? 11100 11", csrrs, I,
            exec_csr(ins, 2, rd, src1));
    INSTPAT("??????? ????? ????? 011 ????? 11100 11", csrrc, I,
            exec_csr(ins, 3, rd, src1));
    INSTPAT("??????? ????? ????? 101 ????? 11100 11", csrrwi, I,
            exec_csr(ins, 5, rd, src1));
    INSTPAT("??????? ????? ????? 110 ????? 11100 11", csrrsi, I,
            exec_csr(ins, 6, rd, src1));
    INSTPAT("??????? ????? ????? 111 ????? 11100 11", csrrci, I,
            exec_csr(ins, 7, rd, src1));

    // --- Environment / trap instructions ---
    INSTPAT("0000000 00000 00000 000 00000 11100 11", ecall, N,
            uint32_t cause = (this->priv == PRIV_U)  ? CAUSE_ECALL_U
                             : (this->priv == PRIV_S) ? CAUSE_ECALL_S
                                                      : CAUSE_ECALL_M;
            take_trap(cause, 0, false));
    INSTPAT("0011000 00010 00000 000 00000 11100 11", mret, N,
            uint32_t mpp = (this->mstatus & MSTATUS_MPP_MASK) >>
                           MSTATUS_MPP_SHIFT;
            this->priv = mpp;
            if (this->mstatus & MSTATUS_MPIE) {
                this->mstatus |= MSTATUS_MIE;
            } else {
                this->mstatus &= ~MSTATUS_MIE;
            }
            this->mstatus |= MSTATUS_MPIE;
            this->mstatus &= ~MSTATUS_MPP_MASK; // MPP = U (least privileged)
            dnpc = this->mepc;);
    INSTPAT("0000000 00001 00000 000 00000 11100 11", ebreak, N,
            set_nemu_state(this, CPU_STOP, this->pc, R(10))); // R(10) is $a0

    INSTPAT_END()

    if (!matched) {
        this->raise_illegal(ins);
    }

    R(0) = 0; // reset $zero to 0

    if (!this->trap_taken) {
        this->pc = dnpc;
    } else {
        this->trap_taken = false;
    }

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
