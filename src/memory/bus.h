#ifndef __BUS_H__
#define __BUS_H__

#include "device/device.h"
#include "device/rom.h"
#include "device/uart.h"
#include "memory/cache.h"

class Bus {
private:
    static ROM *rom;
    static D_Cache *dcache;
    static UART *uart;

public:
    Bus();

    void init(const char *filename);

    static uint64_t read(const uint64_t addr, const uint8_t size,
                         uint64_t *values);

    static uint64_t write(const uint64_t addr, const uint8_t size,
                          const uint64_t values);

    ~Bus();
};

#endif //__BUS_H__