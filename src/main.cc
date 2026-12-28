#include "core/cpu.h"
#include "utils/utils.h"
#include "utils/debug.h"

extern uint32_t I_Cache_Hits;
extern uint32_t I_Cache_Misses;
extern uint32_t D_Cache_Hits;
extern uint32_t D_Cache_Misses;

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
    Log("Ins. Cache Hits: %u, Misses: %u", I_Cache_Hits, I_Cache_Misses);
    Log("Data Cache Hits: %u, Misses: %u", D_Cache_Hits, D_Cache_Misses);
    return 0;
}
