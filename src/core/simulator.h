#ifndef __SIMULATOR_H__
#define __SIMULATOR_H__

#include <cstdint>

#include "core/cpu.h"

// Owns a CPU and drives the fetch/decode/execute loop.
class Simulator {
private:
    CPU cpu;

public:
    Simulator();

    uint64_t load(const char *filename);

    void run(void);

    void dump_regs(void) const;

    void set_trace(bool on) { cpu.set_trace(on); }

    CPU &get_cpu(void) { return cpu; }
    const CPU &get_cpu(void) const { return cpu; }

    ~Simulator();
};

#endif //__SIMULATOR_H__
