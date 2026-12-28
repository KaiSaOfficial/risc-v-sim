#include "memory/bus.h"
#include "memory/cache.h"
#include "utils/debug.h"

ROM* Bus::rom = nullptr;
D_Cache* Bus::dcache = nullptr;
UART* Bus::uart = nullptr;

Bus::Bus() {
    rom = new ROM();
    dcache = new D_Cache();
    uart = new UART();

    Log("Bus");
}

void Bus::init(const char* filename) { rom->load_bin(filename); }

// Now: ROM, RAM, UART only
uint64_t Bus::read(const uint64_t addr, const uint8_t size, uint64_t* values) {
    if (FLASH_Base <= addr && addr < FLASH_Base + FLASH_Size) {
        return rom->read(addr, size, values);
    } else if (RAM_Base <= addr && addr < RAM_Base + RAM_Size) {
        return dcache->D_cache_read(addr, size, values);
    } else if (UART_Base <= addr && addr < UART_Base + UART_Size) {
        return uart->read(addr, size, values);
    } else {
        return LoadAccessFault;
    }
}

uint64_t Bus::write(const uint64_t addr, const uint8_t size, uint64_t values) {
    if (FLASH_Base <= addr && addr < FLASH_Base + FLASH_Size) {
        return rom->write(addr, size, values);
    } else if (RAM_Base <= addr && addr < RAM_Base + RAM_Size) {
        return dcache->D_cache_write(addr, size, values);
    } else if (UART_Base <= addr && addr < UART_Base + UART_Size) {
        return uart->write(addr, size, values);
    } else {
        return LoadAccessFault;
    }
}

Bus::~Bus() {
    delete rom;
    delete dcache;
    delete uart;
}
