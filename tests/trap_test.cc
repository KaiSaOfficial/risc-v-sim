#include "test_framework.h"
#include "isa_test_helper.h"

#include "core/isa/csr.h"

// ---------------------------------------------------------------------------
// Helper: build a program, run it, and return a fresh CPU for inspection.
// ---------------------------------------------------------------------------
#define RUN_PROGRAM(prog) \
    CPU cpu;              \
    IsaHarness h;         \
    h.execute(prog, cpu);

// ---------------------------------------------------------------------------
// CSR access instructions
// ---------------------------------------------------------------------------
TEST(csr_read_write) {
    std::vector<uint32_t> prog = {
        addi(T0, ZERO, 0x123),
        csrrw(ZERO, CSR_MSCRATCH, T0), // mscratch = 0x123
        csrrs(A0, CSR_MSCRATCH, ZERO), // a0 = mscratch
        enc_ebreak(),
    };
    RUN_PROGRAM(prog);
    EXPECT_EQ(cpu.get_reg(A0), 0x123u);
    EXPECT_EQ(cpu.get_csr(CSR_MSCRATCH), 0x123u);
}

TEST(csr_set_and_clear_bits) {
    std::vector<uint32_t> prog = {
        addi(T0, ZERO, 0x0f),
        csrrw(ZERO, CSR_MSCRATCH, T0),
        addi(T1, ZERO, 0x30),
        csrrs(A0, CSR_MSCRATCH, T1), // a0 = old (0x0f), mscratch = 0x3f
        addi(T2, ZERO, 0x03),
        csrrc(A1, CSR_MSCRATCH, T2), // a1 = old (0x3f), mscratch = 0x3c
        csrrs(A2, CSR_MSCRATCH, ZERO),
        enc_ebreak(),
    };
    RUN_PROGRAM(prog);
    EXPECT_EQ(cpu.get_reg(A0), 0x0fu);
    EXPECT_EQ(cpu.get_reg(A1), 0x3fu);
    EXPECT_EQ(cpu.get_reg(A2), 0x3cu);
}

TEST(csr_immediate_forms) {
    std::vector<uint32_t> prog = {
        csrrwi(ZERO, CSR_MSCRATCH, 5), // mscratch = 5
        csrrsi(A0, CSR_MSCRATCH, 2),   // a0 = 5, mscratch = 7
        csrrci(A1, CSR_MSCRATCH, 1),   // a1 = 7, mscratch = 6
        csrrsi(A2, CSR_MSCRATCH, 0),   // a2 = 6, no write (rs1 == 0)
        enc_ebreak(),
    };
    RUN_PROGRAM(prog);
    EXPECT_EQ(cpu.get_reg(A0), 5u);
    EXPECT_EQ(cpu.get_reg(A1), 7u);
    EXPECT_EQ(cpu.get_reg(A2), 6u);
    EXPECT_EQ(cpu.get_csr(CSR_MSCRATCH), 6u);
}

TEST(csr_mepc_is_4byte_aligned) {
    std::vector<uint32_t> prog = {
        addi(T0, ZERO, 0x123),
        csrrw(ZERO, CSR_MEPC, T0),
        csrrs(A0, CSR_MEPC, ZERO),
        enc_ebreak(),
    };
    RUN_PROGRAM(prog);
    EXPECT_EQ(cpu.get_reg(A0), 0x120u); // low two bits masked off
}

TEST(misa_reports_rv32im) {
    std::vector<uint32_t> prog = {
        csrrs(A0, CSR_MISA, ZERO),
        enc_ebreak(),
    };
    RUN_PROGRAM(prog);
    uint32_t misa = cpu.get_reg(A0);
    EXPECT_EQ((misa >> 30) & 0x3u, 1u); // MXL = 1 -> 32-bit
    EXPECT_TRUE(misa & (1u << 8));      // 'I' extension
    EXPECT_TRUE(misa & (1u << 12));     // 'M' extension
}

TEST(unknown_csr_reads_zero) {
    std::vector<uint32_t> prog = {
        addi(T0, ZERO, 0x55),
        csrrw(ZERO, 0x7c0, T0), // not implemented -> ignored
        csrrs(A0, 0x7c0, ZERO), // reads back as zero
        enc_ebreak(),
    };
    RUN_PROGRAM(prog);
    EXPECT_EQ(cpu.get_reg(A0), 0u);
}

// ---------------------------------------------------------------------------
// Trap entry and return
// ---------------------------------------------------------------------------
TEST(ecall_traps_to_mtvec_and_returns) {
    // The handler must advance mepc past the ecall, otherwise mret would
    // re-execute it and loop forever.
    std::vector<uint32_t> prog = {
        enc_u(0, T0, 0x17u),         // 0: auipc t0, 0
        addi(T0, T0, 20),            // 1: t0 = FLASH_Base + 20 (word 5)
        csrrw(ZERO, CSR_MTVEC, T0),  // 2: mtvec = handler
        enc_ecall(),                 // 3: ecall -> mepc = FLASH_Base + 12
        enc_ebreak(),                // 4: return target
        // handler (word 5):
        addi(A1, ZERO, 1),           // 5: a1 = 1 (proves handler ran)
        csrrs(A2, CSR_MCAUSE, ZERO), // 6: a2 = mcause
        csrrs(T2, CSR_MEPC, ZERO),   // 7: t2 = mepc
        addi(T2, T2, 4),             // 8: t2 = mepc + 4
        csrrw(ZERO, CSR_MEPC, T2),   // 9: mepc = next instruction
        enc_mret(),                  // 10: return to word 4
    };
    RUN_PROGRAM(prog);
    EXPECT_EQ(cpu.get_reg(A1), 1u);
    EXPECT_EQ(cpu.get_reg(A2), (uint32_t)CAUSE_ECALL_M);
    EXPECT_EQ(cpu.state.state, CPU_STOP);
    EXPECT_EQ(cpu.state.halt_pc, FLASH_Base + 16); // ebreak at word 4
}

TEST(ecall_without_mtvec_aborts) {
    // No handler installed: keep the legacy abort behaviour.
    std::vector<uint32_t> prog = {
        enc_ecall(),
        enc_ebreak(),
    };
    RUN_PROGRAM(prog);
    EXPECT_EQ(cpu.state.state, CPU_ABORT);
    EXPECT_EQ(cpu.state.halt_ret, (uint32_t)CAUSE_ECALL_M);
}

TEST(illegal_instruction_traps) {
    // 0x0000_0000 is not a valid instruction; with mtvec set it must trap.
    std::vector<uint32_t> prog = {
        enc_u(0, T0, 0x17u),        // 0: auipc t0, 0
        addi(T0, T0, 16),           // 1: handler at word 4
        csrrw(ZERO, CSR_MTVEC, T0), // 2: mtvec = handler
        0x00000000u,                // 3: illegal instruction
        csrrs(A0, CSR_MCAUSE, ZERO),// 4: handler: a0 = mcause
        enc_ebreak(),               // 5: stop
    };
    RUN_PROGRAM(prog);
    EXPECT_EQ(cpu.get_reg(A0), (uint32_t)CAUSE_ILLEGAL_INST);
    EXPECT_EQ(cpu.state.state, CPU_STOP);
}

TEST(trap_saves_mepc_mcause_and_mtval) {
    // A load fault should record the faulting pc, cause 5 and the bad address.
    std::vector<uint32_t> prog = {
        enc_u(0, T0, 0x17u),         // 0: auipc t0, 0
        addi(T0, T0, 20),            // 1: handler at word 5
        csrrw(ZERO, CSR_MTVEC, T0),  // 2: mtvec = handler
        lw(A1, ZERO, 0),             // 3: load fault at address 0
        enc_ebreak(),                // 4: not reached
        // handler (word 5):
        csrrs(A0, CSR_MCAUSE, ZERO), // 5: mcause
        csrrs(A2, CSR_MEPC, ZERO),   // 6: mepc
        csrrs(A3, CSR_MTVAL, ZERO),  // 7: mtval
        enc_ebreak(),                // 8: stop
    };
    RUN_PROGRAM(prog);
    EXPECT_EQ(cpu.get_reg(A0), (uint32_t)CAUSE_LOAD_ACCESS_FAULT);
    EXPECT_EQ(cpu.get_reg(A2), FLASH_Base + 12); // pc of the lw
    EXPECT_EQ(cpu.get_reg(A3), 0u);              // faulting address
    EXPECT_EQ(cpu.state.state, CPU_STOP);
}

TEST(mret_restores_mstatus_and_privilege) {
    // Take an ecall from M-mode with MIE set, then check that the handler
    // sees MPIE=1, MIE=0, MPP=M, and that mret restores MIE and privilege.
    std::vector<uint32_t> prog = {
        enc_u(0, T0, 0x17u),           // 0: auipc t0, 0
        addi(T0, T0, 28),              // 1: handler at word 7
        csrrw(ZERO, CSR_MTVEC, T0),    // 2: mtvec
        addi(T1, ZERO, 8),             // 3: t1 = MSTATUS_MIE
        csrrs(ZERO, CSR_MSTATUS, T1),  // 4: MIE = 1
        enc_ecall(),                   // 5: trap (mepc = word 5)
        enc_ebreak(),                  // 6: return target
        // handler (word 7):
        csrrs(A0, CSR_MSTATUS, ZERO),  // 7: a0 = mstatus inside handler
        csrrs(A1, CSR_MCAUSE, ZERO),   // 8: a1 = mcause
        csrrs(T2, CSR_MEPC, ZERO),     // 9: t2 = mepc
        addi(T2, T2, 4),               // 10: t2 = mepc + 4
        csrrw(ZERO, CSR_MEPC, T2),     // 11: mepc = next instruction
        enc_mret(),                    // 12: return, restores MIE
    };
    RUN_PROGRAM(prog);
    uint32_t handler_status = cpu.get_reg(A0);
    EXPECT_EQ(handler_status & MSTATUS_MIE, 0u); // MIE cleared on entry
    EXPECT_TRUE(handler_status & MSTATUS_MPIE);  // old MIE saved
    EXPECT_EQ((handler_status & MSTATUS_MPP_MASK) >> MSTATUS_MPP_SHIFT,
              (uint32_t)PRIV_M);
    EXPECT_EQ(cpu.get_reg(A1), (uint32_t)CAUSE_ECALL_M);
    // mret restored MIE (a0 was read before mret, so read mstatus via CSR).
    EXPECT_TRUE(cpu.get_csr(CSR_MSTATUS) & MSTATUS_MIE);
    EXPECT_EQ(cpu.get_priv(), (uint32_t)PRIV_M);
    EXPECT_EQ(cpu.state.state, CPU_STOP);
}

// ---------------------------------------------------------------------------
// Interrupts
// ---------------------------------------------------------------------------
TEST(software_interrupt_is_taken_when_enabled) {
    // Enable MSI in mie, then set mip.MSIP; the interrupt must be taken at
    // the next instruction boundary and vector to mtvec. The interrupt is
    // taken before the fetch of word 7, so mepc = word 7; that slot holds an
    // ebreak so mret stops the program instead of re-entering the handler.
    std::vector<uint32_t> prog = {
        enc_u(0, T0, 0x17u),           // 0: auipc t0, 0
        addi(T0, T0, 32),              // 1: handler at word 8
        csrrw(ZERO, CSR_MTVEC, T0),    // 2: mtvec
        addi(T1, ZERO, 8),             // 3: t1 = IRQ_MSIP (bit 3)
        csrrw(ZERO, CSR_MIE, T1),      // 4: mie = MSIP
        csrrw(ZERO, CSR_MIP, T1),      // 5: mip = MSIP (pending)
        csrrs(ZERO, CSR_MSTATUS, T1),  // 6: MIE = 1 -> interrupt fires
        enc_ebreak(),                  // 7: return target (mepc)
        // handler (word 8):
        csrrs(A1, CSR_MCAUSE, ZERO),   // 8: a1 = mcause
        addi(A2, ZERO, 7),             // 9: a2 = 7 (proves handler ran)
        enc_mret(),                    // 10: return to word 7
    };
    RUN_PROGRAM(prog);
    EXPECT_EQ(cpu.get_reg(A2), 7u);
    EXPECT_EQ(cpu.get_reg(A1),
              (uint32_t)(MCAUSE_INTERRUPT | CAUSE_IRQ_MSI));
    EXPECT_EQ(cpu.state.state, CPU_STOP);
    EXPECT_EQ(cpu.state.halt_pc, FLASH_Base + 28); // ebreak at word 7
}

TEST(interrupt_masked_when_mie_clear) {
    // Same pending MSIP but with MIE = 0: the handler must not run.
    std::vector<uint32_t> prog = {
        enc_u(0, T0, 0x17u),           // 0: auipc t0, 0
        addi(T0, T0, 24),              // 1: handler at word 6
        csrrw(ZERO, CSR_MTVEC, T0),    // 2: mtvec
        addi(T1, ZERO, 8),             // 3: t1 = IRQ_MSIP
        csrrw(ZERO, CSR_MIE, T1),      // 4: mie = MSIP
        csrrw(ZERO, CSR_MIP, T1),      // 5: mip = MSIP pending, MIE = 0
        addi(A0, ZERO, 5),             // 6: handler slot, but must not run
        addi(A0, A0, 1),               // 7: a0 = 6
        enc_ebreak(),                  // 8: stop
    };
    RUN_PROGRAM(prog);
    EXPECT_EQ(cpu.get_reg(A0), 6u);
    EXPECT_EQ(cpu.state.state, CPU_STOP);
}

TEST(vectored_mtvec_offsets_by_cause) {
    // With mtvec mode 1 the handler address is base + 4 * cause.
    // base = word 8 (offset 32), mode = 1, so the MSI vector is 32 + 12 = 44.
    std::vector<uint32_t> prog = {
        enc_u(0, T0, 0x17u),           // 0: auipc t0, 0
        addi(T0, T0, 32),              // 1: t0 = FLASH_Base + 32 (base)
        addi(T0, T0, 1),               // 2: t0 = base | 1 (vectored)
        csrrw(ZERO, CSR_MTVEC, T0),    // 3: mtvec
        addi(T1, ZERO, 8),             // 4: t1 = IRQ_MSIP
        csrrw(ZERO, CSR_MIE, T1),      // 5: mie = MSIP
        csrrw(ZERO, CSR_MIP, T1),      // 6: mip = MSIP
        csrrs(ZERO, CSR_MSTATUS, T1),  // 7: MIE = 1
        enc_ebreak(),                  // 8: base+0 (unused)
        enc_nop(),                     // 9: base+4 (unused)
        enc_nop(),                     // 10: base+8 (unused)
        addi(A0, ZERO, 0x33),          // 11: base+12 = MSI vector
        enc_ebreak(),                  // 12: stop
    };
    RUN_PROGRAM(prog);
    EXPECT_EQ(cpu.get_reg(A0), 0x33u);
    EXPECT_EQ(cpu.state.state, CPU_STOP);
}

TEST(dma_completion_raises_external_interrupt) {
    // Arm the DMA with IRQ_EN and let it complete; the interrupt must fire and
    // the handler must observe MEIP via mcause = (1<<31)|11.
    // Handler at word 13, return target at word 12.
    std::vector<uint32_t> prog = {
        enc_u(0, T0, 0x17u),           // 0: auipc t0, 0
        addi(T0, T0, 52),              // 1: handler at word 13
        csrrw(ZERO, CSR_MTVEC, T0),    // 2: mtvec
        addi(T1, ZERO, 0x800),         // 3: t1 = IRQ_MEIP (bit 11)
        csrrw(ZERO, CSR_MIE, T1),      // 4: mie = MEIP
        addi(T5, ZERO, 8),             // 5: t5 = MSTATUS_MIE (bit 3)
        csrrs(ZERO, CSR_MSTATUS, T5),  // 6: MIE = 1
        lui(T2, 0x40000),              // 7: t2 = DMA_Base
        addi(T3, ZERO, 0),             // 8: len = 0
        sw(T3, T2, 0x10),              // 9: LEN = 0
        addi(T4, ZERO, 3),             // 10: START | IRQ_EN
        sw(T4, T2, 0x00),              // 11: CTRL -> DMA done, IRQ up
        enc_ebreak(),                  // 12: return target
        // handler (word 13):
        csrrs(A0, CSR_MCAUSE, ZERO),   // 13: a0 = mcause
        lw(A1, T2, 0x04),              // 14: read STATUS (acks the IRQ)
        enc_mret(),                    // 15: return to word 12
    };
    RUN_PROGRAM(prog);
    EXPECT_EQ(cpu.get_reg(A0),
              (uint32_t)(MCAUSE_INTERRUPT | CAUSE_IRQ_MEI));
    EXPECT_EQ(cpu.get_reg(A1), (uint32_t)DMA_STATUS_DONE);
    EXPECT_EQ(cpu.state.state, CPU_STOP);
}

TEST(dma_irq_disabled_does_not_fire) {
    // Same as above but without DMA_CTRL_IRQ_EN: no interrupt is taken.
    std::vector<uint32_t> prog = {
        enc_u(0, T0, 0x17u),           // 0: auipc t0, 0
        addi(T0, T0, 52),              // 1: handler at word 13 (unused)
        csrrw(ZERO, CSR_MTVEC, T0),    // 2: mtvec
        addi(T1, ZERO, 0x800),         // 3: t1 = IRQ_MEIP
        csrrw(ZERO, CSR_MIE, T1),      // 4: mie = MEIP
        addi(T5, ZERO, 8),             // 5: t5 = MSTATUS_MIE (bit 3)
        csrrs(ZERO, CSR_MSTATUS, T5),  // 6: MIE = 1
        lui(T2, 0x40000),              // 7: t2 = DMA_Base
        addi(T3, ZERO, 0),             // 8: len = 0
        sw(T3, T2, 0x10),              // 9: LEN = 0
        addi(T4, ZERO, 1),             // 10: START only (no IRQ_EN)
        sw(T4, T2, 0x00),              // 11: CTRL
        addi(A0, ZERO, 0x77),          // 12: executed
        enc_ebreak(),                  // 13: handler slot (unused)
    };
    RUN_PROGRAM(prog);
    EXPECT_EQ(cpu.get_reg(A0), 0x77u);
    EXPECT_EQ(cpu.state.state, CPU_STOP);
}

TEST(interrupt_priority_prefers_external) {
    // Both MSIP and a pending external IRQ are enabled: MEI (11) wins over
    // MSI (3). Use a zero-length DMA transfer to raise MEIP.
    std::vector<uint32_t> prog = {
        enc_u(0, T0, 0x17u),           // 0: auipc t0, 0
        addi(T0, T0, 60),              // 1: handler at word 15
        csrrw(ZERO, CSR_MTVEC, T0),    // 2: mtvec
        addi(T1, ZERO, 0x808),         // 3: t1 = MEIP | MSIP
        csrrw(ZERO, CSR_MIE, T1),      // 4: mie = both
        csrrw(ZERO, CSR_MIP, T1),      // 5: mip = both pending
        addi(T5, ZERO, 8),             // 6: t5 = MSTATUS_MIE (bit 3)
        lui(T2, 0x40000),              // 7: t2 = DMA_Base
        addi(T3, ZERO, 0),             // 8: len = 0
        sw(T3, T2, 0x10),              // 9: LEN = 0
        addi(T4, ZERO, 3),             // 10: START | IRQ_EN
        sw(T4, T2, 0x00),              // 11: CTRL -> MEIP up
        csrrs(ZERO, CSR_MSTATUS, T5),  // 12: MIE = 1 -> take MEI
        addi(A0, ZERO, 0),             // 13: after handler returns
        enc_ebreak(),                  // 14: stop
        // handler (word 15):
        csrrs(A1, CSR_MCAUSE, ZERO),   // 15: a1 = mcause (expect MEI)
        csrrw(ZERO, CSR_MIP, ZERO),    // 16: drop MSIP so it cannot refire
        lw(A2, T2, 0x04),              // 17: ack DMA IRQ
        enc_mret(),                    // 18: return
    };
    RUN_PROGRAM(prog);
    EXPECT_EQ(cpu.get_reg(A1),
              (uint32_t)(MCAUSE_INTERRUPT | CAUSE_IRQ_MEI));
    EXPECT_EQ(cpu.state.state, CPU_STOP);
}
