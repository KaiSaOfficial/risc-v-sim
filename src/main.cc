#include "core/simulator.h"
#include "utils/debug.h"
#include "utils/utils.h"

int main(int argc, const char *argv[]) {
    if (argc < 2) {
        Error("No correct input, Please type: RISC_EMU program.bin");
        return 1;
    }

    Simulator sim;
    sim.load(argv[1]);
    sim.run();
    sim.dump_regs();

    return 0;
}
