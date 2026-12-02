#pragma once

#include "instructions.hpp"
#include "rv32zbb.hpp"

namespace ISA {
    using set = CAT_TUPLE_DEF(RV32IM::set, RV32Zbb::set);
}
