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
    EXPECT_EQ(cpu.state.halt_ret, (uint32_t)CAUSE_LOAD_ACCESS_FAULT);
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
    EXPECT_EQ(cpu.state.halt_ret, (uint32_t)CAUSE_STORE_ACCESS_FAULT);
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

// -------------------------------------------------------------------------
// Unaligned and cache-line-straddling data accesses
// -------------------------------------------------------------------------

TEST(unaligned_word_access) {
    // Word accesses at offsets 1 and 13 inside a cache line.
    std::vector<uint32_t> prog = {
        lui(T0, 0x10000),    // t0 = RAM_Base
        lui(T1, 0x12345),    // t1 = 0x1234_5000
        addi(T1, T1, 0x678), // t1 = 0x1234_5678
        sw(T1, T0, 1),       // sw at +1 (unaligned)
        lw(A0, T0, 1),       // lw back -> 0x1234_5678
        sw(T1, T0, 13),      // sw at +13 (unaligned)
        lw(A1, T0, 13),      // lw back -> 0x1234_5678
        enc_ebreak(),
    };
    RUN_PROGRAM(prog);
    EXPECT_EQ(cpu.get_reg(A0), 0x12345678u);
    EXPECT_EQ(cpu.get_reg(A1), 0x12345678u);
}

TEST(unaligned_access_does_not_clobber_neighbours) {
    // An unaligned byte write must not touch the bytes around it.
    std::vector<uint32_t> prog = {
        lui(T0, 0x10000),     // t0 = RAM_Base
        addi(T1, ZERO, 0x7f), // t1 = 0x7f
        sw(T1, T0, 0),        // word 0 = 0x0000_007f
        addi(T2, ZERO, 0x11), // t2 = 0x11
        sw(T2, T0, 4),        // word 4 = 0x0000_0011
        addi(T3, ZERO, 0x55), // t3 = 0x55
        sb(T3, T0, 2),        // byte 2 = 0x55 -> word 0 = 0x0055_007f
        lw(A0, T0, 0),        // word 0
        lw(A1, T0, 4),        // word 4 untouched
        enc_ebreak(),
    };
    RUN_PROGRAM(prog);
    EXPECT_EQ(cpu.get_reg(A0), 0x0055007fu);
    EXPECT_EQ(cpu.get_reg(A1), 0x11u);
}

TEST(access_straddling_cache_lines) {
    // Offset 30 of a 32-byte line: a word access spans two cache lines.
    std::vector<uint32_t> prog = {
        lui(T0, 0x10000),    // t0 = RAM_Base
        lui(T1, 0x12345),    // t1 = 0x1234_5000
        addi(T1, T1, 0x678), // t1 = 0x1234_5678
        sw(T1, T0, 30),      // straddles line 0 and line 1
        lw(A0, T0, 30),      // read back
        lw(A1, T0, 28),      // neighbouring word, same two lines
        enc_ebreak(),
    };
    RUN_PROGRAM(prog);
    EXPECT_EQ(cpu.get_reg(A0), 0x12345678u);
    // Bytes 28..29 are still zero, 30..31 hold the low half of t1.
    EXPECT_EQ(cpu.get_reg(A1), 0x56780000u);
}

TEST(write_back_to_ram_after_eviction) {
    // Fill the D-cache past its capacity so dirty lines are written back, then
    // verify the stored value survived the eviction.
    std::vector<uint32_t> prog = {
        lui(T0, 0x10000),        // t0 = RAM_Base
        addi(T1, ZERO, 0x2a),    // t1 = 0x2a
        sw(T1, T0, 0),           // store at RAM_Base
        addi(T2, ZERO, 1023),    // t2 = 1023
        addi(T3, T0, 0),         // t3 = RAM_Base
        enc_i(32, T3, 0, T3),    // loop: t3 += 32
        lw(T4, T3, 0),           // load (miss -> evict)
        addi(T2, T2, -1),        // t2 -= 1
        enc_b(-12, ZERO, T2, 1), // bne t2, x0, loop
        lw(A0, T0, 0),           // read back the first word
        enc_ebreak(),
    };
    RUN_PROGRAM(prog);
    EXPECT_EQ(cpu.get_reg(A0), 0x2au);
}

TEST(unmapped_addresses_fault) {
    // Read and write outside every registered region must fault.
    std::vector<uint32_t> prog = {
        lui(A0, 0x50000), // 0x5000_0000, not mapped
        lw(A1, A0, 0),
        enc_ebreak(),
    };
    RUN_PROGRAM(prog);
    EXPECT_EQ(cpu.state.state, CPU_ABORT);
    EXPECT_EQ(cpu.state.halt_ret, (uint32_t)CAUSE_LOAD_ACCESS_FAULT);
}

// ---------------------------------------------------------------------------
// DMA controller
// ---------------------------------------------------------------------------
TEST(dma_mem_to_mem_copy) {
    // Store a word in RAM, DMA-copy it to RAM_Base + 0x100 and read it back.
    std::vector<uint32_t> prog = {
        lui(T0, 0x10000),        // t0 = RAM_Base
        addi(T1, ZERO, 0x2a),    // t1 = 0x2a
        sw(T1, T0, 0),           // RAM[0] = 0x2a

        lui(T2, 0x40000),        // t2 = DMA_Base
        sw(T0, T2, 0x08),        // SRC = RAM_Base
        addi(T3, T0, 0x100),     // t3 = RAM_Base + 0x100
        sw(T3, T2, 0x0c),        // DST = RAM_Base + 0x100
        addi(T4, ZERO, 4),       // t4 = 4 bytes
        sw(T4, T2, 0x10),        // LEN = 4
        addi(T5, ZERO, 1),       // t5 = START
        sw(T5, T2, 0x00),        // CTRL = START

        lw(A0, T3, 0),           // read the destination
        lw(A1, T2, 0x04),        // read STATUS
        enc_ebreak(),
    };
    RUN_PROGRAM(prog);
    EXPECT_EQ(cpu.get_reg(A0), 0x2au);
    EXPECT_EQ(cpu.get_reg(A1), (uint32_t)DMA_STATUS_DONE);
}

TEST(dma_copies_many_bytes) {
    // Copy 32 bytes (one full cache line) and verify both ends.
    std::vector<uint32_t> prog = {
        lui(T0, 0x10000),        // t0 = RAM_Base
        lui(T2, 0x40000),        // t2 = DMA_Base

        // Write a few words at RAM_Base + 0x200 .. + 0x20c.
        addi(T1, ZERO, 0x11),
        sw(T1, T0, 0x200),
        addi(T1, ZERO, 0x22),
        sw(T1, T0, 0x204),
        addi(T1, ZERO, 0x33),
        sw(T1, T0, 0x208),
        addi(T1, ZERO, 0x44),
        sw(T1, T0, 0x20c),

        addi(T3, T0, 0x200),     // src = RAM_Base + 0x200
        sw(T3, T2, 0x08),        // SRC
        addi(T4, T0, 0x300),     // dst = RAM_Base + 0x300
        sw(T4, T2, 0x0c),        // DST
        addi(T5, ZERO, 16),      // len = 16 bytes
        sw(T5, T2, 0x10),        // LEN
        addi(T6, ZERO, 1),       // start
        sw(T6, T2, 0x00),        // CTRL

        lw(A0, T4, 0),
        lw(A1, T4, 4),
        lw(A2, T4, 8),
        lw(A3, T4, 12),
        lw(A4, T2, 0x04),        // STATUS
        enc_ebreak(),
    };
    RUN_PROGRAM(prog);
    EXPECT_EQ(cpu.get_reg(A0), 0x11u);
    EXPECT_EQ(cpu.get_reg(A1), 0x22u);
    EXPECT_EQ(cpu.get_reg(A2), 0x33u);
    EXPECT_EQ(cpu.get_reg(A3), 0x44u);
    EXPECT_EQ(cpu.get_reg(A4), (uint32_t)DMA_STATUS_DONE);
}

TEST(dma_sees_dirty_cache_line) {
    // The CPU writes into a cache line (dirty in D-cache, not yet in RAM).
    // The DMA must observe that value because it goes through the Bus, not RAM.
    std::vector<uint32_t> prog = {
        lui(T0, 0x10000),        // t0 = RAM_Base
        lui(T1, 0x12345),
        addi(T1, T1, 0x678),     // t1 = 0x1234_5678
        sw(T1, T0, 0),           // dirty line in D-cache
        lui(T2, 0x40000),        // t2 = DMA_Base
        sw(T0, T2, 0x08),        // SRC
        addi(T3, T0, 0x100),
        sw(T3, T2, 0x0c),        // DST
        addi(T4, ZERO, 4),
        sw(T4, T2, 0x10),        // LEN
        addi(T5, ZERO, 1),
        sw(T5, T2, 0x00),        // CTRL = START
        lw(A0, T3, 0),           // should see the dirty CPU value
        enc_ebreak(),
    };
    RUN_PROGRAM(prog);
    EXPECT_EQ(cpu.get_reg(A0), 0x12345678u);
}

TEST(dma_zero_length_completes) {
    // LEN == 0 performs no accesses and still reports DONE.
    std::vector<uint32_t> prog = {
        lui(T2, 0x40000),        // t2 = DMA_Base
        addi(T0, ZERO, 0),
        sw(T0, T2, 0x10),        // LEN = 0
        addi(T1, ZERO, 1),
        sw(T1, T2, 0x00),        // CTRL = START
        lw(A0, T2, 0x04),        // STATUS
        enc_ebreak(),
    };
    RUN_PROGRAM(prog);
    EXPECT_EQ(cpu.get_reg(A0), (uint32_t)DMA_STATUS_DONE);
}

TEST(dma_unmapped_address_sets_error) {
    // SRC in an unmapped region: the bus access faults and the controller
    // reports an error instead of crashing the emulator.
    std::vector<uint32_t> prog = {
        lui(T2, 0x40000),        // t2 = DMA_Base
        lui(T3, 0x50000),        // t3 = 0x5000_0000 (unmapped)
        sw(T3, T2, 0x08),        // SRC
        addi(T4, ZERO, 4),
        sw(T4, T2, 0x10),        // LEN
        addi(T5, ZERO, 1),
        sw(T5, T2, 0x00),        // CTRL = START
        lw(A0, T2, 0x04),        // STATUS
        enc_ebreak(),
    };
    RUN_PROGRAM(prog);
    EXPECT_EQ(cpu.get_reg(A0), (uint32_t)DMA_STATUS_ERROR);
}

TEST(dma_rejects_own_mmio_range) {
    // A source inside the DMA window would re-enter the controller from inside
    // the transfer, so the controller refuses the request.
    std::vector<uint32_t> prog = {
        lui(T2, 0x40000),        // t2 = DMA_Base
        sw(T2, T2, 0x08),        // SRC = DMA_Base
        addi(T3, ZERO, 4),
        sw(T3, T2, 0x10),        // LEN
        addi(T4, ZERO, 1),
        sw(T4, T2, 0x00),        // CTRL = START
        lw(A0, T2, 0x04),        // STATUS
        enc_ebreak(),
    };
    RUN_PROGRAM(prog);
    EXPECT_EQ(cpu.get_reg(A0), (uint32_t)DMA_STATUS_ERROR);
}
