#ifndef __DMA_H__
#define __DMA_H__

#include <cstdint>

#include "device/device.h"

// Register offsets inside the DMA MMIO window (byte offsets from DMA_Base).
#define DMA_REG_CTRL 0x00u    // WO: bit 0 start, bit 1 interrupt enable
#define DMA_REG_STATUS 0x04u  // RO: bit 0 busy, bit 1 done, bit 2 error
#define DMA_REG_SRC 0x08u     // RW: source address
#define DMA_REG_DST 0x0Cu     // RW: destination address
#define DMA_REG_LEN 0x10u     // RW: transfer length in bytes

#define DMA_STATUS_BUSY 0x01u
#define DMA_STATUS_DONE 0x02u
#define DMA_STATUS_ERROR 0x04u

#define DMA_CTRL_START 0x01u
#define DMA_CTRL_IRQ_EN 0x02u

// Memory-to-memory DMA controller.
//
// The transfer is performed synchronously when START is written: the controller
// reads every byte from SRC through the bus master and writes it to DST. The
// bus master is the Bus, so the D-cache is in the path and CPU/DMA see the
// same data.
//
// Addresses that fall inside the DMA's own MMIO window are rejected: serving
// them would re-enter the controller from inside a transfer.
//
// When CTRL.IRQ_EN is set, a completed transfer raises the controller's
// level-triggered interrupt line (mip.MEIP). The line drops when STATUS is
// read or the controller is re-armed, so the handler must clear STATUS.
class DMA : public Device {
private:
    constexpr static uint64_t DMA_BASE = DMA_Base;
    constexpr static uint64_t DMA_SIZE = DMA_Size;

    BusMaster *const master;

    uint64_t src;
    uint64_t dst;
    uint64_t len;
    uint8_t status;
    bool irq_en;
    bool irq_line;

    bool in_dma_range(uint64_t addr, uint64_t nbytes) const;
    void start_transfer(void);

public:
    explicit DMA(BusMaster *master);

    uint64_t read(const uint64_t addr, const uint8_t size,
                  uint64_t *values) override;

    uint64_t write(const uint64_t addr, const uint8_t size,
                   const uint64_t values) override;

    bool irq_pending(void) const override { return this->irq_line; }

    ~DMA() override = default;
};

#endif //__DMA_H__
