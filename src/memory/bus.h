#ifndef __BUS_H__
#define __BUS_H__

#include <memory>

#include "device/device.h"
#include "device/rom.h"
#include "device/ram.h"
#include "device/uart.h"
#include "memory/cache.h"

class Bus {
private:
    std::unique_ptr<ROM> rom;
    std::unique_ptr<RAM> ram;
    std::unique_ptr<D_Cache> dcache;
    std::unique_ptr<UART> uart;

public:
    Bus();

    void init(const char *filename);

    ROM *get_rom(void) { return rom.get(); }

    uint64_t read(const uint64_t addr, const uint8_t size, uint64_t *values);

    uint64_t write(const uint64_t addr, const uint8_t size,
                   const uint64_t values);

    ~Bus() = default;
};

#endif //__BUS_H__