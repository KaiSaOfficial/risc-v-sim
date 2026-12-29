#ifndef __DEVICE_H__
#define __DEVICE_H__

#include "utils/utils.h"

#define FLASH_Base 0x0800'0000u
#define FLASH_Size 0x0010'0000u

#define RAM_Base 0x1000'0000u
#define RAM_Size 0x0000'8000u

#define UART_Base 0x2000'0000u
#define UART_Size 0x0000'8000u

#define UART_CTRL (UART_Base + 0x0000'0000u)
#define UART_TX_DATA_BUF (UART_Base + 0x0000'00004u)
#define UART_RX_DATA_BUF (UART_Base + 0x0000'0000Cu)

#define GPIO_Base 0x3000'0000u
#define GPIO_Size 0x0000'8000u

#define DMA_Base 0x4000'0000u
#define DMA_Size 0x0000'8000u

#define OK 0
#define LoadAccessFault -1
#define StoreAMOAccessFault -2
#define IllegalInstruction -3
#define IOError -4

// A bus master can initiate reads and writes on the bus. It is implemented
// by Bus and injected into devices that need to move data on their own
// (DMA, NPU, ...). Going through Bus (rather than a RAM pointer) is what
// keeps the write-back D-cache coherent.
class BusMaster {
public:
    virtual ~BusMaster(void) = default;

    virtual uint64_t read(uint64_t addr, uint8_t size, uint64_t *values) = 0;

    virtual uint64_t write(uint64_t addr, uint8_t size, uint64_t values) = 0;
};

// Base class for all memory-mapped devices on the bus.
class Device {
public:
    virtual ~Device(void) = default;

    virtual uint64_t read(const uint64_t addr, const uint8_t size,
                          uint64_t *values) = 0;

    virtual uint64_t write(const uint64_t addr, const uint8_t size,
                           const uint64_t values) = 0;

    // Level-triggered interrupt line driven by this device. The bus ORs all
    // lines together and the CPU samples the result into mip.MEIP.
    virtual bool irq_pending(void) const { return false; }

    // Bulk transfers used by the caches to fill or flush a whole line in one
    // call instead of one byte at a time. The default implementation falls
    // back to byte-wide accesses, so devices only override them when they can
    // do better (RAM/ROM copy straight out of their backing array).
    virtual uint64_t read_block(const uint64_t addr, uint8_t *dst,
                                const uint32_t nbytes) {
        for (uint32_t i = 0; i < nbytes; i++) {
            uint64_t value = 0;
            uint64_t err = this->read(addr + i, 8, &value);
            if (err != OK) {
                return err;
            }
            dst[i] = static_cast<uint8_t>(value);
        }
        return OK;
    }

    virtual uint64_t write_block(const uint64_t addr, const uint8_t *src,
                                 const uint32_t nbytes) {
        for (uint32_t i = 0; i < nbytes; i++) {
            uint64_t err = this->write(addr + i, 8, src[i]);
            if (err != OK) {
                return err;
            }
        }
        return OK;
    }
};

#endif //__DEVICE_H__
