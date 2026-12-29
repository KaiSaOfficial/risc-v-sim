#include "memory/bus.h"
#include "memory/cache.h"
#include "utils/debug.h"

Bus::Bus()
    : rom(std::make_unique<ROM>()),
      ram(std::make_unique<RAM>()),
      dcache(std::make_unique<D_Cache>(ram.get())),
      uart(std::make_unique<UART>()),
      dma(std::make_unique<DMA>(this)) {
    // Register memory-mapped regions: adding a device is one line.
    this->devices.push_back({FLASH_Base, FLASH_Size, rom.get()});
    this->devices.push_back({RAM_Base, RAM_Size, dcache.get()});
    this->devices.push_back({UART_Base, UART_Size, uart.get()});
    this->devices.push_back({DMA_Base, DMA_Size, dma.get()});

    Log("Bus");
}

uint64_t Bus::init(const char *filename) { return rom->load_bin(filename); }

Device *Bus::find(uint64_t addr) const {
    for (const DeviceEntry &entry : this->devices) {
        if (entry.base <= addr && addr < entry.base + entry.size) {
            return entry.dev;
        }
    }
    return nullptr;
}

uint64_t Bus::read(const uint64_t addr, const uint8_t size, uint64_t *values) {
    Device *dev = find(addr);
    if (dev == nullptr) {
        return LoadAccessFault;
    }
    return dev->read(addr, size, values);
}

uint64_t Bus::write(const uint64_t addr, const uint8_t size,
                    const uint64_t values) {
    Device *dev = find(addr);
    if (dev == nullptr) {
        return StoreAMOAccessFault;
    }
    return dev->write(addr, size, values);
}

bool Bus::irq_pending(void) const {
    for (const DeviceEntry &entry : this->devices) {
        if (entry.dev->irq_pending()) {
            return true;
        }
    }
    return false;
}
