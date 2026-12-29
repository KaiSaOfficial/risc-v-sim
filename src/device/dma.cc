#include "device/dma.h"

#include "utils/debug.h"

DMA::DMA(BusMaster *master)
    : master(master), src(0), dst(0), len(0), status(0), irq_en(false),
      irq_line(false) {
    if (this->master == nullptr) {
        Error("DMA: null bus master");
    }

    Log("device name: %s", "DMA");
    Log("DMA MMIO area [0x%08x, 0x%08x)",
        static_cast<unsigned>(DMA_BASE),
        static_cast<unsigned>(DMA_BASE + DMA_SIZE));
}

bool DMA::in_dma_range(uint64_t addr, uint64_t nbytes) const {
    // Any overlap between [addr, addr + nbytes) and the DMA window is refused.
    return addr < DMA_BASE + DMA_SIZE && addr + nbytes > DMA_BASE;
}

void DMA::start_transfer(void) {
    if (this->len == 0) {
        this->status = DMA_STATUS_DONE;
        return;
    }

    // Serving an address that maps back to this controller would re-enter it
    // while we are inside the transfer, so reject those ranges up front.
    if (this->in_dma_range(this->src, this->len) ||
        this->in_dma_range(this->dst, this->len)) {
        this->status = DMA_STATUS_ERROR;
        return;
    }

    for (uint64_t i = 0; i < this->len; i++) {
        uint64_t value = 0;
        uint64_t err = this->master->read(this->src + i, 8, &value);
        if (err != OK) {
            this->status = DMA_STATUS_ERROR;
            return;
        }
        err = this->master->write(this->dst + i, 8, value & 0xff);
        if (err != OK) {
            this->status = DMA_STATUS_ERROR;
            return;
        }
    }

    this->status = DMA_STATUS_DONE;
}

uint64_t DMA::read(const uint64_t addr, const uint8_t size, uint64_t *values) {
    if (size != 8 && size != 16 && size != 32 && size != 64) {
        *values = 0;
        return LoadAccessFault;
    }

    uint64_t offset = addr - DMA_BASE;
    uint64_t value = 0;

    switch (offset) {
        case DMA_REG_STATUS:
            value = this->status;
            // Reading STATUS acknowledges the interrupt so the line drops.
            this->irq_line = false;
            break;
        case DMA_REG_SRC:
            value = this->src;
            break;
        case DMA_REG_DST:
            value = this->dst;
            break;
        case DMA_REG_LEN:
            value = this->len;
            break;
        default:
            // CTRL is write-only and unused offsets read as zero.
            value = 0;
            break;
    }

    *values = value;
    return OK;
}

uint64_t DMA::write(const uint64_t addr, const uint8_t size,
                    const uint64_t values) {
    if (size != 8 && size != 16 && size != 32 && size != 64) {
        return StoreAMOAccessFault;
    }

    uint64_t offset = addr - DMA_BASE;

    switch (offset) {
        case DMA_REG_CTRL:
            this->irq_en = (values & DMA_CTRL_IRQ_EN) != 0;
            if (values & DMA_CTRL_START) {
                this->status = DMA_STATUS_BUSY;
                this->irq_line = false;
                this->start_transfer();
                if (this->irq_en) {
                    this->irq_line = true;
                }
            }
            break;
        case DMA_REG_SRC:
            this->src = values;
            break;
        case DMA_REG_DST:
            this->dst = values;
            break;
        case DMA_REG_LEN:
            this->len = values;
            break;
        default:
            // Read-only registers (STATUS) ignore writes.
            break;
    }

    return OK;
}
