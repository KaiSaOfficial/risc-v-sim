#include "core/simulator.h"
#include "utils/debug.h"
#include "utils/utils.h"

#include <cstring>

int main(int argc, const char *argv[]) {
    const char *program = nullptr;
    bool trace = false;

    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--trace") == 0) {
            trace = true;
        } else if (argv[i][0] == '-') {
            Error("Unknown option: %s", argv[i]);
            return 1;
        } else if (program == nullptr) {
            program = argv[i];
        } else {
            Error("Unexpected argument: %s", argv[i]);
            return 1;
        }
    }

    if (program == nullptr) {
        Error("No correct input, Please type: RISC_EMU [--trace] program.bin");
        return 1;
    }

    Simulator sim;
    if (sim.load(program) != OK) {
        Error("Failed to load program: %s", program);
        return 1;
    }
    sim.set_trace(trace);
    sim.run();
    sim.dump_regs();

    return 0;
}
