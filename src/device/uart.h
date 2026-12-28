#ifndef __UART_H__
#define __UART_H__

#include <array>
#include <cstdint>

#include "device/device.h"

// UART Construction
class UART : public Device {
private:
    constexpr static uint64_t UART_SIZE = UART_Size; // DRAM_SIZE of UART
    constexpr static uint64_t UART_BASE = UART_Base;
    constexpr static uint64_t UART_END = UART_SIZE + UART_BASE - 1;

    std::array<uint8_t, UART_SIZE> mem; // backing storage of UART

public:
    UART(void);

    uint64_t read(const uint64_t addr, const uint8_t size,
                  uint64_t *values) override;

    uint64_t write(const uint64_t addr, const uint8_t size,
                   const uint64_t values) override;
    ~UART() override = default;
};

#endif //__UART_H__
