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

#define OK 0
#define LoadAccessFault -1
#define StoreAMOAccessFault -2
#define IllegalInstruction -3
#define IOError -4

// Base class for all memory-mapped devices on the bus.
class Device {
public:
    virtual ~Device(void) = default;

    virtual uint64_t read(const uint64_t addr, const uint8_t size,
                          uint64_t *values) = 0;

    virtual uint64_t write(const uint64_t addr, const uint8_t size,
                           const uint64_t values) = 0;
};

#endif //__DEVICE_H__
