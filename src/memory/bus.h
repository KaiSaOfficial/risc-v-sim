#ifndef __BUS_H__
#define __BUS_H__

#include <memory>
#include <vector>

#include "device/device.h"
#include "device/dma.h"
#include "device/ram.h"
#include "device/rom.h"
#include "device/uart.h"
#include "memory/cache.h"

class Bus : public BusMaster {
private:
    // One entry per memory-mapped region: [base, base + size).
    struct DeviceEntry {
        uint64_t base;
        uint64_t size;
        Device *dev;
    };

    std::unique_ptr<ROM> rom;
    std::unique_ptr<RAM> ram;
    std::unique_ptr<D_Cache> dcache;
    std::unique_ptr<UART> uart;
    std::unique_ptr<DMA> dma;

    std::vector<DeviceEntry> devices;

    Device *find(uint64_t addr) const;

public:
    Bus();

    // Returns OK on success, IOError if the image cannot be loaded.
    uint64_t init(const char *filename);

    ROM *get_rom(void) { return rom.get(); }

    const CacheStats &get_dcache_stats(void) const {
        return this->dcache->get_stats();
    }

    uint64_t read(const uint64_t addr, const uint8_t size,
                  uint64_t *values) override;

    uint64_t write(const uint64_t addr, const uint8_t size,
                   const uint64_t values) override;

    // True when any device on the bus is asserting its interrupt line.
    bool irq_pending(void) const;

    ~Bus() = default;
};

#endif //__BUS_H__