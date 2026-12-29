#ifndef __CSR_H__
#define __CSR_H__

#include <cstdint>

// ---------------------------------------------------------------------------
// Privilege levels (RISC-V spec encoding).
// ---------------------------------------------------------------------------
enum Privilege {
    PRIV_U = 0, // user
    PRIV_S = 1, // supervisor
    PRIV_M = 3, // machine
};

// ---------------------------------------------------------------------------
// Machine-mode CSR addresses.
// ---------------------------------------------------------------------------
#define CSR_MSTATUS 0x300u
#define CSR_MISA 0x301u
#define CSR_MIE 0x304u
#define CSR_MTVEC 0x305u
#define CSR_MSCRATCH 0x340u
#define CSR_MEPC 0x341u
#define CSR_MCAUSE 0x342u
#define CSR_MTVAL 0x343u
#define CSR_MIP 0x344u
#define CSR_MHARTID 0xf14u

// mstatus fields implemented by this core.
#define MSTATUS_MIE (1u << 3)
#define MSTATUS_MPIE (1u << 7)
#define MSTATUS_MPP_SHIFT 11
#define MSTATUS_MPP_MASK (3u << MSTATUS_MPP_SHIFT)

// mie / mip bits.
#define IRQ_MSIP (1u << 3)  // machine software interrupt (writable in mip)
#define IRQ_MTIP (1u << 7)  // machine timer interrupt (reserved for a timer)
#define IRQ_MEIP (1u << 11) // machine external interrupt (driven by devices)

// Top bit of mcause marks an asynchronous interrupt.
#define MCAUSE_INTERRUPT (1u << 31)

// Exception cause codes (mcause without the interrupt bit).
#define CAUSE_INST_ADDR_MISALIGNED 0u
#define CAUSE_INST_ACCESS_FAULT 1u
#define CAUSE_ILLEGAL_INST 2u
#define CAUSE_BREAKPOINT 3u
#define CAUSE_LOAD_ADDR_MISALIGNED 4u
#define CAUSE_LOAD_ACCESS_FAULT 5u
#define CAUSE_STORE_ADDR_MISALIGNED 6u
#define CAUSE_STORE_ACCESS_FAULT 7u
#define CAUSE_ECALL_U 8u
#define CAUSE_ECALL_S 9u
#define CAUSE_ECALL_M 11u

// Interrupt cause codes (mcause with the interrupt bit set).
#define CAUSE_IRQ_MSI 3u  // machine software interrupt
#define CAUSE_IRQ_MTI 7u  // machine timer interrupt
#define CAUSE_IRQ_MEI 11u // machine external interrupt

// mtvec mode field.
#define MTVEC_MODE_MASK 0x3u
#define MTVEC_MODE_DIRECT 0x0u
#define MTVEC_MODE_VECTORED 0x1u

#endif //__CSR_H__
