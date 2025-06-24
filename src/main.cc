#include "cpu.h"
#include "utils.h"
#include "debug.h"

extern uint32_t hits;
extern uint32_t misses;

int main(int argc, const char *argv[]) {
    // if (argc < 2) {
    //     Error("No correct input, Please type: RISC_EMU program.bin");
    //     return 1;
    // }

    Cpu cpu;
    cpu.cpu_init("/home/fpga/sbd/riscv_sim/risc-v-sim/Rom_pro/os.bin");

    uint32_t ins;

    while (cpu.state.state == CPU_RUNNING) {
        cpu.ifetch(&ins);
        cpu.decode_exec(ins);
    }

    cpu.debug_reg();
    Log("hits: %u, misses: %u", hits, misses);

    return 0;
}
