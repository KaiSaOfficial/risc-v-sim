# risc-v-sim

This repo is a simple and friendly project of RISC-V Emulator.  It can run compiled machine code and analyze how the CPU works. In some sense, it can be viewed as microcontroller with no OS(Operating System).

For now, We finished the RISCV-IM ISA implementation and an easy BootLoader. Here is an example:

## Machine Code Part
```C
void start_kernel(void) {
    uint16_t sum = 0;
    uint8_t i = 0;
    for (i = 0; i < 100; i++) {
        sum = sum + i * i;
    }

    while (1) {
    }; // stop here!
}
```
The program calculates the total of squares from 1 to 100. You may feel confused because there is no main function. However, the ASM program resets the SP pointer and redirects the PC to the start_kernel Function. Here is the reference link for this part: https://gitee.com/lizhanpeng2022/riscv_os.

```ASM
#include "inc/platform.h"
        # size of stack is 256 bytes
        .equ    STACK_SIZE, 256
        .global _start
        .text
_start:
        la      sp, MEM + STACK_SIZE     # set the initial stack pointer
        j       start_kernel             # jump to kernel
        .end                             # end of file
```
## Emulator
After compiling, the emulator loads the bin file into its own memory and starts to fetch instructions, execute instructions and update the PC. When cpu fetches $ebreak$ instruction, it will exit the loop. Usually, an embedded program contains a while(1)-loop, so if you want to quit, you can add the $ebreak$ ins to force it to quit. In this part, some codes are from nemu prj, Here is the reference of nemu: https://github.com/NJU-ProjectN/nemu

```c
while (cpu.state.state == CPU_RUNNING) {
    cpu.ifetch(&ins);
    cpu.decode_exec(ins);
}
```
## How to build
This project is managed and compiled using xmake, so xmake, g++, and other tools need to be installed. To compile the machine code, a riscv64-unknown-elf-gcc toolchain is also required.

## Instruction trace
Pass `--trace` to print one line per executed instruction (NEMU-style itrace):

```sh
xmake run RISC_EMU --trace program.bin
```

Each line goes to stderr and shows the pc, the raw instruction word, the decoded mnemonic, and (for instructions that write a register) the destination register and its new value:

```
0x08000000: 00500513  addi     a0   <- 0x00000005
0x08000004: 00750593  addi     a1   <- 0x0000000c
0x08000008: 00b50633  add      a2   <- 0x00000011
```

## Memory map

| Region | Base | Size | Notes |
|---|---|---|---|
| FLASH | `0x0800_0000` | 1 MB | ROM, PC starts here |
| RAM | `0x1000_0000` | 32 KB | behind the write-back D-cache |
| UART | `0x2000_0000` | 32 KB | CTRL +0x0, TX +0x4, RX +0xC |
| GPIO | `0x3000_0000` | 32 KB | reserved, not implemented |
| DMA | `0x4000_0000` | 32 KB | memory-to-memory controller |

## DMA controller

A simple memory-to-memory DMA controller at `0x4000_0000`.

| Offset | Name | Access | Meaning |
|---|---|---|---|
| `+0x00` | `CTRL` | WO | bit 0 start a transfer, bit 1 enable completion IRQ |
| `+0x04` | `STATUS` | RO | bit 0 busy, bit 1 done, bit 2 error; reading acks the IRQ |
| `+0x08` | `SRC` | RW | source address |
| `+0x0C` | `DST` | RW | destination address |
| `+0x10` | `LEN` | RW | transfer length in bytes |

A transfer runs synchronously when `CTRL` is written with `START`: the controller
reads every byte from `SRC` and writes it to `DST` through the bus, so the
write-back D-cache stays coherent and the CPU sees the same data.

```c
#define DMA_CTRL    (DMA + 0x00)
#define DMA_STATUS  (DMA + 0x04)
#define DMA_SRC     (DMA + 0x08)
#define DMA_DST     (DMA + 0x0C)
#define DMA_LEN     (DMA + 0x10)

*(volatile uint32_t *)DMA_SRC = src;
*(volatile uint32_t *)DMA_DST = dst;
*(volatile uint32_t *)DMA_LEN = nbytes;
*(volatile uint32_t *)DMA_CTRL = 1;  // start
while (*(volatile uint32_t *)DMA_STATUS & 1) { }
```

`LEN == 0` completes immediately with `STATUS = DONE`. A bus fault on either
address, or an address inside the DMA's own MMIO window, sets the `ERROR` bit
instead of trapping the CPU.

## Traps, interrupts and privilege

The core implements machine mode (`M`), with supervisor/user modes present in
`mstatus.MPP` only. Privilege level is tracked in `priv` (reset to `M`).

CSRs implemented (unimplemented addresses read as zero and ignore writes):

| CSR | Address | Notes |
|---|---|---|
| `mstatus` | `0x300` | only `MIE` (bit 3), `MPIE` (bit 7), `MPP` (bits 11:12) |
| `misa` | `0x301` | read-only, reports `RV32IM` |
| `mie` | `0x304` | `MSIP`, `MTIP`, `MEIP` enable bits |
| `mtvec` | `0x305` | direct (mode 0) or vectored (mode 1) |
| `mscratch` | `0x340` | general scratch register |
| `mepc` | `0x341` | trap return pc (low two bits masked) |
| `mcause` | `0x342` | cause code; bit 31 set for interrupts |
| `mtval` | `0x343` | faulting address / instruction word |
| `mip` | `0x344` | `MSIP` writable; `MTIP`/`MEIP` driven by hardware |

Instructions: `csrrw/csrrs/csrrc/csrrwi/csrrsi/csrrci`, `ecall`, `mret`
(plus the existing `ebreak`).

### Trap flow

On an exception or interrupt the CPU:

1. writes the faulting `pc` to `mepc`, the cause to `mcause`, and the extra
   value to `mtval`;
2. copies `mstatus.MIE` into `MPIE`, clears `MIE`, records the previous
   privilege in `MPP`, and switches to `M`;
3. jumps to `mtvec` (direct mode) or `mtvec + 4 * cause` (vectored mode).

`mret` restores `MIE` from `MPIE`, returns to `MPP`, and jumps to `mepc`.
If `mtvec` is still zero when a trap occurs, the emulator keeps the legacy
behaviour and aborts (`CPU_ABORT`) with the cause in `halt_ret`.

Exception causes follow the spec: `0` misaligned fetch, `2` illegal
instruction, `5` load access fault, `7` store access fault, `8/9/11`
`ecall` from U/S/M. Interrupts are sampled at every instruction boundary and
prioritised as `MEI` (11) > `MSI` (3) > `MTI` (7). An interrupt is enabled
when `mstatus.MIE` is set (or when running below `M` mode).

### Interrupt sources

- **Machine software interrupt** (`mip.MSIP`, bit 3): raised by writing
  `mip` with bit 3 set. The handler clears it by writing `mip` with bit 3
  clear.
- **Machine external interrupt** (`mip.MEIP`, bit 11): level-triggered OR of
  all device `irq_pending()` lines. The DMA controller raises it when a
  transfer completes with `CTRL.IRQ_EN` set; reading `STATUS` acknowledges
  the line. (A timer/`MTIP` source is reserved but not implemented.)

```c
// enable MEIP, then start a DMA transfer with IRQ_EN
*(volatile uint32_t *)DMA_CTRL = 0x3;  // START | IRQ_EN
```

## Todo!
We want to optimize the BootLoader and add a timer interrupt source (`MTIP`). After that, we may implement more peripherals like GPIO, Serial, SPI and IIC.

