#pragma once

#include <cstdint>

extern "C" {
#include "softfloat.h"
}

#include "fp_state.hpp"

namespace fp {

constexpr inline uint32_t CANONICAL_NAN = 0x7FC00000u;
constexpr inline uint32_t SIGN_BIT = 0x80000000u;
constexpr inline uint32_t MAGNITUDE_MASK = 0x7FFFFFFFu;

inline float32_t toSoft(uint32_t bits) {
    float32_t value;
    value.v = bits;
    return value;
}

inline bool isNaN(uint32_t bits) {
    return (bits & 0x7F800000u) == 0x7F800000u &&
           (bits & 0x007FFFFFu) != 0;
}

inline bool isSigNaN(uint32_t bits) {
    return (bits & 0x7FC00000u) == 0x7F800000u &&
           (bits & 0x003FFFFFu) != 0;
}

inline bool isZero(uint32_t bits) {
    return (bits & MAGNITUDE_MASK) == 0;
}

inline bool resolveRm(uint32_t rm, const FpState& state, uint_fast8_t& mode) {
    uint32_t resolved = (rm == 7u) ? state.frm() : rm;
    if (resolved > 4u) return false;
    mode = static_cast<uint_fast8_t>(resolved);
    return true;
}

inline bool beginRounded(FpState& state, uint32_t rm, uint_fast8_t& mode) {
    if (!resolveRm(rm, state, mode)) return false;
    softfloat_roundingMode = mode;
    softfloat_detectTininess = softfloat_tininess_afterRounding;
    softfloat_exceptionFlags = 0;
    return true;
}

inline void beginFlags() {
    softfloat_exceptionFlags = 0;
}

inline void finishFlags(FpState& state) {
    state.raise(softfloat_exceptionFlags);
    softfloat_exceptionFlags = 0;
}

// Runs one SoftFloat operation through the common begin/call/finish lifecycle.
// Rounded operations resolve and install the rounding mode first; flags-only
// operations (comparisons, min/max) only need the exception-flag handoff.
template <bool Rounded, class Fn>
bool softfloatOp(FpState& state, uint32_t rm, uint32_t& out, Fn&& fn) {
    uint_fast8_t mode = 0;

    if constexpr (Rounded) {
        if (!beginRounded(state, rm, mode)) return false;
    } else {
        beginFlags();
    }

    out = fn(mode);
    finishFlags(state);
    return true;
}

inline bool add(FpState& state, uint32_t a, uint32_t b, uint32_t rm, uint32_t& out) {
    return softfloatOp<true>(state, rm, out, [&](uint_fast8_t) {
        return f32_add(toSoft(a), toSoft(b)).v;
    });
}

inline bool sub(FpState& state, uint32_t a, uint32_t b, uint32_t rm, uint32_t& out) {
    return softfloatOp<true>(state, rm, out, [&](uint_fast8_t) {
        return f32_sub(toSoft(a), toSoft(b)).v;
    });
}

inline bool mul(FpState& state, uint32_t a, uint32_t b, uint32_t rm, uint32_t& out) {
    return softfloatOp<true>(state, rm, out, [&](uint_fast8_t) {
        return f32_mul(toSoft(a), toSoft(b)).v;
    });
}

inline bool div(FpState& state, uint32_t a, uint32_t b, uint32_t rm, uint32_t& out) {
    return softfloatOp<true>(state, rm, out, [&](uint_fast8_t) {
        return f32_div(toSoft(a), toSoft(b)).v;
    });
}

inline bool sqrt(FpState& state, uint32_t a, uint32_t, uint32_t rm, uint32_t& out) {
    return softfloatOp<true>(state, rm, out, [&](uint_fast8_t) {
        return f32_sqrt(toSoft(a)).v;
    });
}

inline bool fmadd(FpState& state, uint32_t a, uint32_t b, uint32_t c,
                  uint32_t rm, uint32_t& out) {
    return softfloatOp<true>(state, rm, out, [&](uint_fast8_t) {
        return f32_mulAdd(toSoft(a), toSoft(b), toSoft(c)).v;
    });
}

inline bool fmsub(FpState& state, uint32_t a, uint32_t b, uint32_t c,
                  uint32_t rm, uint32_t& out) {
    return fmadd(state, a, b, c ^ SIGN_BIT, rm, out);
}

inline bool fnmsub(FpState& state, uint32_t a, uint32_t b, uint32_t c,
                   uint32_t rm, uint32_t& out) {
    return fmadd(state, a ^ SIGN_BIT, b, c, rm, out);
}

inline bool fnmadd(FpState& state, uint32_t a, uint32_t b, uint32_t c,
                   uint32_t rm, uint32_t& out) {
    return fmadd(state, a ^ SIGN_BIT, b, c ^ SIGN_BIT, rm, out);
}

inline bool fcvtWS(FpState& state, uint32_t a, uint32_t rm, uint32_t& out) {
    return softfloatOp<true>(state, rm, out, [&](uint_fast8_t mode) {
        return static_cast<uint32_t>(f32_to_i32(toSoft(a), mode, true));
    });
}

inline bool fcvtWUS(FpState& state, uint32_t a, uint32_t rm, uint32_t& out) {
    return softfloatOp<true>(state, rm, out, [&](uint_fast8_t mode) {
        return static_cast<uint32_t>(f32_to_ui32(toSoft(a), mode, true));
    });
}

inline bool fcvtSW(FpState& state, uint32_t a, uint32_t rm, uint32_t& out) {
    return softfloatOp<true>(state, rm, out, [&](uint_fast8_t) {
        return i32_to_f32(static_cast<int32_t>(a)).v;
    });
}

inline bool fcvtSWU(FpState& state, uint32_t a, uint32_t rm, uint32_t& out) {
    return softfloatOp<true>(state, rm, out, [&](uint_fast8_t) {
        return ui32_to_f32(a).v;
    });
}

inline uint32_t eq(FpState& state, uint32_t a, uint32_t b) {
    uint32_t out = 0;
    softfloatOp<false>(state, 0, out, [&](uint_fast8_t) {
        return f32_eq(toSoft(a), toSoft(b)) ? 1u : 0u;
    });
    return out;
}

inline uint32_t lt(FpState& state, uint32_t a, uint32_t b) {
    uint32_t out = 0;
    softfloatOp<false>(state, 0, out, [&](uint_fast8_t) {
        return f32_lt_quiet(toSoft(a), toSoft(b)) ? 1u : 0u;
    });
    return out;
}

inline uint32_t le(FpState& state, uint32_t a, uint32_t b) {
    uint32_t out = 0;
    softfloatOp<false>(state, 0, out, [&](uint_fast8_t) {
        return f32_le_quiet(toSoft(a), toSoft(b)) ? 1u : 0u;
    });
    return out;
}

inline uint32_t min(FpState& state, uint32_t a, uint32_t b) {
    uint32_t out = 0;
    softfloatOp<false>(state, 0, out, [&](uint_fast8_t) {
        if (isSigNaN(a) || isSigNaN(b)) {
            softfloat_raiseFlags(softfloat_flag_invalid);
        }

        bool a_nan = isNaN(a);
        bool b_nan = isNaN(b);

        if (a_nan && b_nan) return CANONICAL_NAN;
        if (a_nan) return b;
        if (b_nan) return a;
        if (isZero(a) && isZero(b)) return (a | b) & SIGN_BIT;
        return f32_lt_quiet(toSoft(a), toSoft(b)) ? a : b;
    });
    return out;
}

inline uint32_t max(FpState& state, uint32_t a, uint32_t b) {
    uint32_t out = 0;
    softfloatOp<false>(state, 0, out, [&](uint_fast8_t) {
        if (isSigNaN(a) || isSigNaN(b)) {
            softfloat_raiseFlags(softfloat_flag_invalid);
        }

        bool a_nan = isNaN(a);
        bool b_nan = isNaN(b);

        if (a_nan && b_nan) return CANONICAL_NAN;
        if (a_nan) return b;
        if (b_nan) return a;
        if (isZero(a) && isZero(b)) return (a & b) & SIGN_BIT;
        return f32_lt_quiet(toSoft(a), toSoft(b)) ? b : a;
    });
    return out;
}

inline uint32_t sgnj(uint32_t a, uint32_t b) {
    return (a & MAGNITUDE_MASK) | (b & SIGN_BIT);
}

inline uint32_t sgnjn(uint32_t a, uint32_t b) {
    return (a & MAGNITUDE_MASK) | (~b & SIGN_BIT);
}

inline uint32_t sgnjx(uint32_t a, uint32_t b) {
    return (a & MAGNITUDE_MASK) | ((a ^ b) & SIGN_BIT);
}

inline uint32_t classify(uint32_t bits) {
    bool sign = (bits & SIGN_BIT) != 0;
    uint32_t exponent = (bits >> 23) & 0xFFu;
    uint32_t fraction = bits & 0x007FFFFFu;

    if (exponent == 0xFFu) {
        if (fraction == 0) return sign ? (1u << 0) : (1u << 7);
        if (fraction & 0x00400000u) return 1u << 9;  // quiet NaN
        return 1u << 8;                              // signaling NaN
    }

    if (exponent == 0) {
        if (fraction == 0) return sign ? (1u << 3) : (1u << 4);
        return sign ? (1u << 2) : (1u << 5);
    }

    return sign ? (1u << 1) : (1u << 6);
}

} // namespace fp
