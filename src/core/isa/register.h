#ifndef __REGISTER_H__
#define __REGISTER_H__

#include <cstdint>
#include "cstdint"

// Return the ABI name of a general-purpose register (0..31).
const char *reg_name(uint32_t idx);

void reg_display(const uint32_t *reg_ptr);

#endif //__REGISTER_H__