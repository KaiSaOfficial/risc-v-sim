#include "test_framework.h"
#include "isa_test_helper.h"

// ---------------------------------------------------------------------------
// Helper: build a program, run it, and return a fresh CPU for inspection.
// ---------------------------------------------------------------------------
#define RUN_PROGRAM(prog) \
    CPU cpu;              \
    IsaHarness h;         \
    h.execute(prog, cpu);

// ---------------------------------------------------------------------------
// Basic ALU
// ---------------------------------------------------------------------------
TEST(addi_add_sub) {
    std::vector<uint32_t> prog = {
        addi(T0, ZERO, 10),
        addi(T1, ZERO, 3),
        enc_r(0x00, T1, T0, 0, A0), // add a0, t0, t1  -> 13
        enc_r(0x20, T1, T0, 0, A1), // sub a1, t0, t1  -> 7
        enc_ebreak(),
    };
    RUN_PROGRAM(prog);
    EXPECT_EQ(cpu.get_reg(A0), 13u);
    EXPECT_EQ(cpu.get_reg(A1), 7u);
}

TEST(logical_ops) {
    std::vector<uint32_t> prog = {
        addi(T0, ZERO, 0x0f),
        addi(T1, ZERO, 0x03),
        enc_r(0x00, T1, T0, 7, A0), // and -> 0x03
        enc_r(0x00, T1, T0, 6, A1), // or  -> 0x0f
        enc_r(0x00, T1, T0, 4, A2), // xor -> 0x0c
        enc_i(0x0f, T0, 7, A3),     // andi -> 0x0f
        enc_i(0x00, T0, 6, A4),     // ori  -> 0x0f
        enc_i(0x0f, T0, 4, A5),     // xori -> 0x00
        enc_ebreak(),
    };
    RUN_PROGRAM(prog);
    EXPECT_EQ(cpu.get_reg(A0), 0x03u);
    EXPECT_EQ(cpu.get_reg(A1), 0x0fu);
    EXPECT_EQ(cpu.get_reg(A2), 0x0cu);
    EXPECT_EQ(cpu.get_reg(A3), 0x0fu);
    EXPECT_EQ(cpu.get_reg(A4), 0x0fu);
    EXPECT_EQ(cpu.get_reg(A5), 0x00u);
}

TEST(shifts_register) {
    std::vector<uint32_t> prog = {
        addi(T0, ZERO, 1),
        addi(T1, ZERO, 4),
        enc_r(0x00, T1, T0, 1, A0), // sll -> 16
        lui(T2, 0x80000),           // t2 = 0x80000000
        enc_r(0x00, T1, T2, 5, A1), // srl -> 0x08000000
        enc_r(0x20, T1, T2, 5, A2), // sra -> 0xf8000000
        enc_ebreak(),
    };
    RUN_PROGRAM(prog);
    EXPECT_EQ(cpu.get_reg(A0), 16u);
    EXPECT_EQ(cpu.get_reg(A1), 0x08000000u);
    EXPECT_EQ(cpu.get_reg(A2), 0xf8000000u);
}

TEST(shift_amount_masked_to_5_bits) {
    std::vector<uint32_t> prog = {
        addi(T0, ZERO, 1),
        addi(T1, ZERO, 33),         // 33 & 31 == 1
        enc_r(0x00, T1, T0, 1, A0), // sll -> 2
        lui(T2, 0x80000),
        enc_r(0x00, T1, T2, 5, A1), // srl -> 0x40000000
        enc_ebreak(),
    };
    RUN_PROGRAM(prog);
    EXPECT_EQ(cpu.get_reg(A0), 2u);
    EXPECT_EQ(cpu.get_reg(A1), 0x40000000u);
}

TEST(shifts_immediate) {
    std::vector<uint32_t> prog = {
        addi(T0, ZERO, 1),
        enc_i(4, T0, 1, A0),     // slli -> 16
        lui(T1, 0x80000),        // t1 = 0x80000000
        enc_i(4, T1, 5, A1),     // srli -> 0x08000000
        enc_i(0x404, T1, 5, A2), // srai (funct7=0x20) -> 0xf8000000
        enc_ebreak(),
    };
    RUN_PROGRAM(prog);
    EXPECT_EQ(cpu.get_reg(A0), 16u);
    EXPECT_EQ(cpu.get_reg(A1), 0x08000000u);
    EXPECT_EQ(cpu.get_reg(A2), 0xf8000000u);
}

TEST(set_less_than) {
    std::vector<uint32_t> prog = {
        addi(T0, ZERO, -1), // 0xffffffff
        addi(T1, ZERO, 1),
        enc_r(0x00, T1, T0, 2, A0), // slt  (-1 < 1)   -> 1
        enc_r(0x00, T1, T0, 3, A1), // sltu (max < 1)  -> 0
        enc_i(0, T0, 2, A2),        // slti  (-1 < 0)  -> 1
        enc_i(0, T0, 3, A3),        // sltiu (max < 0) -> 0
        enc_ebreak(),
    };
    RUN_PROGRAM(prog);
    EXPECT_EQ(cpu.get_reg(A0), 1u);
    EXPECT_EQ(cpu.get_reg(A1), 0u);
    EXPECT_EQ(cpu.get_reg(A2), 1u);
    EXPECT_EQ(cpu.get_reg(A3), 0u);
}

TEST(lui_and_auipc) {
    std::vector<uint32_t> prog = {
        lui(A0, 0x12345),
        enc_u(0x00000, A1, 0x17u), // auipc a1, 0 -> pc of this instruction
        enc_ebreak(),
    };
    RUN_PROGRAM(prog);
    EXPECT_EQ(cpu.get_reg(A0), 0x12345000u);
    EXPECT_EQ(cpu.get_reg(A1), FLASH_Base + 4);
}

TEST(x0_always_zero) {
    std::vector<uint32_t> prog = {
        addi(ZERO, ZERO, 5),
        addi(A0, ZERO, 1),
        enc_ebreak(),
    };
    RUN_PROGRAM(prog);
    EXPECT_EQ(cpu.get_reg(ZERO), 0u);
    EXPECT_EQ(cpu.get_reg(A0), 1u);
}

// ---------------------------------------------------------------------------
// Multiplication / division
// ---------------------------------------------------------------------------
TEST(mul_and_mulh) {
    std::vector<uint32_t> prog = {
        addi(T0, ZERO, 7),
        addi(T1, ZERO, 6),
        enc_r(0x01, T1, T0, 0, A0), // mul -> 42
        addi(T2, ZERO, -1),
        addi(T3, ZERO, 2),
        enc_r(0x01, T3, T2, 1, A1), // mulh(-1, 2) -> -1 (0xffffffff)
        enc_r(0x01, T2, T2, 3, A2), // mulhu(0xffffffff, 0xffffffff)
        enc_ebreak(),
    };
    RUN_PROGRAM(prog);
    EXPECT_EQ(cpu.get_reg(A0), 42u);
    EXPECT_EQ(cpu.get_reg(A1), 0xffffffffu);
    EXPECT_EQ(cpu.get_reg(A2), 0xfffffffeu);
}

TEST(div_rem_by_zero) {
    std::vector<uint32_t> prog = {
        addi(T0, ZERO, 5),
        enc_r(0x01, ZERO, T0, 4, A0), // div  -> -1 (0xffffffff)
        enc_r(0x01, ZERO, T0, 6, A1), // rem  -> dividend (5)
        enc_r(0x01, ZERO, T0, 5, A2), // divu -> 0xffffffff
        enc_r(0x01, ZERO, T0, 7, A3), // remu -> dividend (5)
        enc_ebreak(),
    };
    RUN_PROGRAM(prog);
    EXPECT_EQ(cpu.get_reg(A0), 0xffffffffu);
    EXPECT_EQ(cpu.get_reg(A1), 5u);
    EXPECT_EQ(cpu.get_reg(A2), 0xffffffffu);
    EXPECT_EQ(cpu.get_reg(A3), 5u);
}

TEST(div_rem_overflow) {
    std::vector<uint32_t> prog = {
        lui(T0, 0x80000), // 0x80000000 (INT_MIN)
        addi(T1, ZERO, -1),
        enc_r(0x01, T1, T0, 4, A0), // div(INT_MIN, -1) -> INT_MIN
        enc_r(0x01, T1, T0, 6, A1), // rem(INT_MIN, -1) -> 0
        enc_ebreak(),
    };
    RUN_PROGRAM(prog);
    EXPECT_EQ(cpu.get_reg(A0), 0x80000000u);
    EXPECT_EQ(cpu.get_reg(A1), 0u);
}

// ---------------------------------------------------------------------------
// Load / store
// ---------------------------------------------------------------------------
TEST(load_store_word) {
    std::vector<uint32_t> prog = {
        lui(T0, 0x10000),                      // t0 = RAM_Base
        lui(T1, 0x12345), addi(T1, T1, 0x678), // t1 = 0x12345678
        sw(T1, T0, 0),    lw(A0, T0, 0),       enc_ebreak(),
    };
    RUN_PROGRAM(prog);
    EXPECT_EQ(cpu.get_reg(A0), 0x12345678u);
}

TEST(load_store_byte_and_half) {
    std::vector<uint32_t> prog = {
        lui(T0, 0x10000),
        addi(T1, ZERO, 0x80),
        enc_s(0, T1, T0, 0),        // sb t1, 0(t0)
        enc_i(0, T0, 4, A0, 0x03u), // lbu -> 0x80
        enc_i(0, T0, 0, A1, 0x03u), // lb  -> 0xffffff80
        lui(T2, 0x8),               // 0x8000
        enc_s(4, T2, T0, 1),        // sh t2, 4(t0)
        enc_i(4, T0, 5, A2, 0x03u), // lhu -> 0x8000
        enc_i(4, T0, 1, A3, 0x03u), // lh  -> 0xffff8000
        enc_ebreak(),
    };
    RUN_PROGRAM(prog);
    EXPECT_EQ(cpu.get_reg(A0), 0x80u);
    EXPECT_EQ(cpu.get_reg(A1), 0xffffff80u);
    EXPECT_EQ(cpu.get_reg(A2), 0x8000u);
    EXPECT_EQ(cpu.get_reg(A3), 0xffff8000u);
}

// ---------------------------------------------------------------------------
// Branches / jumps
// ---------------------------------------------------------------------------
TEST(branch_taken_skips_next) {
    std::vector<uint32_t> prog = {
        addi(T0, ZERO, 5),   addi(T1, ZERO, 5),
        enc_b(8, T1, T0, 0), // beq taken -> skip next instruction
        addi(A0, ZERO, 1),   // skipped
        addi(A0, ZERO, 2),   enc_ebreak(),
    };
    RUN_PROGRAM(prog);
    EXPECT_EQ(cpu.get_reg(A0), 2u);
}

TEST(branch_not_taken) {
    std::vector<uint32_t> prog = {
        addi(T0, ZERO, 5),   addi(T1, ZERO, 6),
        enc_b(8, T1, T0, 0), // beq not taken
        addi(A0, ZERO, 1),   enc_ebreak(),
    };
    RUN_PROGRAM(prog);
    EXPECT_EQ(cpu.get_reg(A0), 1u);
}

TEST(branch_unsigned_vs_signed) {
    std::vector<uint32_t> prog = {
        addi(T0, ZERO, -1),                       // 0xffffffff
        addi(T1, ZERO, 1),   enc_b(8, T1, T0, 4), // blt(-1, 1) taken -> skip
        addi(A0, ZERO, 1),                        // skipped
        enc_b(8, T1, T0, 6), // bltu(0xffffffff, 1) not taken
        addi(A1, ZERO, 2),   // executed
        enc_b(8, T1, T0, 7), // bgeu(0xffffffff, 1) taken -> skip
        addi(A2, ZERO, 3),   // skipped
        enc_ebreak(),
    };
    RUN_PROGRAM(prog);
    EXPECT_EQ(cpu.get_reg(A0), 0u);
    EXPECT_EQ(cpu.get_reg(A1), 2u);
    EXPECT_EQ(cpu.get_reg(A2), 0u);
}

TEST(jal_skips_and_sets_ra) {
    std::vector<uint32_t> prog = {
        enc_j(8, RA),      // jal ra, +8 -> skip next, ra = pc+4
        addi(A0, ZERO, 1), // skipped
        addi(A0, ZERO, 2),
        enc_ebreak(),
    };
    RUN_PROGRAM(prog);
    EXPECT_EQ(cpu.get_reg(A0), 2u);
    EXPECT_EQ(cpu.get_reg(RA), FLASH_Base + 4);
}

TEST(jalr_jumps_to_target) {
    std::vector<uint32_t> prog = {
        enc_u(0, T0, 0x17u),        // auipc t0, 0 -> t0 = pc (index 0)
        addi(T0, T0, 16),           // t0 = index 4
        enc_i(0, T0, 0, RA, 0x67u), // jalr ra, 0(t0) -> jump to index 4
        addi(A0, ZERO, 1),          // skipped
        addi(A0, ZERO, 2),          enc_ebreak(),
    };
    RUN_PROGRAM(prog);
    EXPECT_EQ(cpu.get_reg(A0), 2u);
}

// ---------------------------------------------------------------------------
// Halt / fault behaviour
// ---------------------------------------------------------------------------
TEST(ebreak_stops_and_sets_halt_ret) {
    std::vector<uint32_t> prog = {
        addi(A0, ZERO, 42),
        enc_ebreak(),
    };
    RUN_PROGRAM(prog);
    EXPECT_EQ(cpu.state.state, CPU_STOP);
    EXPECT_EQ(cpu.state.halt_ret, 42u);
    EXPECT_EQ(cpu.state.halt_pc, FLASH_Base + 4);
}

TEST(load_fault_aborts) {
    std::vector<uint32_t> prog = {
        lw(A0, ZERO, 0),    // address 0 is unmapped
        addi(A0, ZERO, 99), // must not execute
        enc_ebreak(),
    };
    RUN_PROGRAM(prog);
    EXPECT_EQ(cpu.state.state, CPU_ABORT);
    EXPECT_EQ(cpu.state.halt_ret, (uint32_t)LoadAccessFault);
    EXPECT_EQ(cpu.get_reg(A0), 0u);
}

TEST(store_fault_aborts) {
    std::vector<uint32_t> prog = {
        addi(A0, ZERO, 7),
        sw(A0, ZERO, 0),    // address 0 is unmapped
        addi(A0, ZERO, 99), // must not execute
        enc_ebreak(),
    };
    RUN_PROGRAM(prog);
    EXPECT_EQ(cpu.state.state, CPU_ABORT);
    EXPECT_EQ(cpu.state.halt_ret, (uint32_t)StoreAMOAccessFault);
    EXPECT_EQ(cpu.get_reg(A0), 7u);
}

// ---------------------------------------------------------------------------
// Instruction trace
// ---------------------------------------------------------------------------
TEST(trace_switch_toggles) {
    CPU cpu;
    EXPECT_TRUE(!cpu.trace_enabled()); // off by default
    cpu.set_trace(true);
    EXPECT_TRUE(cpu.trace_enabled());
    cpu.set_trace(false);
    EXPECT_TRUE(!cpu.trace_enabled());
}

TEST(trace_does_not_affect_execution) {
    // Turning tracing on must not change architectural results.
    std::vector<uint32_t> prog = {
        addi(A0, ZERO, 21),
        addi(A1, ZERO, 2),
        enc_r(0x00, A1, A0, 0, A2), // add a2, a0, a1 -> 23
        enc_ebreak(),
    };
    CPU cpu;
    IsaHarness h;
    cpu.set_trace(true);
    h.execute(prog, cpu);
    EXPECT_EQ(cpu.state.state, CPU_STOP);
    EXPECT_EQ(cpu.get_reg(A2), 23u);
}

// ---------------------------------------------------------------------------
// Error handling / device table
// ---------------------------------------------------------------------------
TEST(load_missing_image_returns_error) {
    CPU cpu;
    EXPECT_EQ(cpu.cpu_init("/tmp/riscv_sim_definitely_missing.bin"),
              (uint64_t)IOError);
    EXPECT_TRUE(cpu.state.state != CPU_RUNNING); // must not start running
}

TEST(cache_stats_track_accesses) {
    std::vector<uint32_t> prog = {
        addi(T0, ZERO, 0x100), lui(A0, 0x10000), // a0 = RAM_Base
        sw(T0, A0, 0), // store to RAM -> D-cache miss then hit
        lw(A1, A0, 0), // load same word -> D-cache hit
        enc_ebreak(),
    };
    RUN_PROGRAM(prog);
    EXPECT_EQ(cpu.get_reg(A1), 0x100u);
    EXPECT_TRUE(cpu.get_icache_stats().misses >= 1);
    EXPECT_TRUE(cpu.get_dcache_stats().hits >= 1);
}

TEST(unmapped_addresses_fault) {
    // Read and write outside every registered region must fault.
    std::vector<uint32_t> prog = {
        lui(A0, 0x40000), // 0x4000_0000, not mapped
        lw(A1, A0, 0),
        enc_ebreak(),
    };
    RUN_PROGRAM(prog);
    EXPECT_EQ(cpu.state.state, CPU_ABORT);
    EXPECT_EQ(cpu.state.halt_ret, (uint32_t)LoadAccessFault);
}
