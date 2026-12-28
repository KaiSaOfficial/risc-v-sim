#ifndef __BUS_H__
#define __BUS_H__

#include "device/device.h"
#include "device/rom.h"
#include "device/ram.h"
#include "device/uart.h"
#include "memory/cache.h"

class Bus {
private:
    ROM *rom;
    RAM *ram;
    D_Cache *dcache;
    UART *uart;

public:
    Bus();

    void init(const char *filename);

    ROM *get_rom(void) { return rom; }

    uint64_t read(const uint64_t addr, const uint8_t size, uint64_t *values);

    uint64_t write(const uint64_t addr, const uint8_t size,
                   const uint64_t values);

    ~Bus();
};

#endif //__BUS_H__