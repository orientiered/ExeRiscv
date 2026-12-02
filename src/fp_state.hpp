#pragma once

#include <array>
#include <cstdint>

constexpr inline uint32_t FREG_COUNT = 32;
constexpr inline uint32_t FFLAGS_MASK = 0x1F;
constexpr inline uint32_t FRM_MASK = 0x7;

struct FpState {
    // Raw IEEE-754 binary32 bit patterns. f0 is a normal writable register.
    std::array<uint32_t, FREG_COUNT> regs{};

    // fcsr[4:0] = fflags, fcsr[7:5] = frm
    uint32_t fcsr = 0;

    uint32_t fflags() const { return fcsr & FFLAGS_MASK; }
    uint32_t frm() const { return (fcsr >> 5) & FRM_MASK; }

    void setFrm(uint32_t value) {
        fcsr = (fcsr & ~(FRM_MASK << 5)) | ((value & FRM_MASK) << 5);
    }

    void setFflags(uint32_t value) {
        fcsr = (fcsr & ~FFLAGS_MASK) | (value & FFLAGS_MASK);
    }

    void raise(uint32_t flags) {
        fcsr |= flags & FFLAGS_MASK;
    }
};
