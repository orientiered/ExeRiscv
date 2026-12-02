#pragma once

#include <bit>
#include <cstdint>

#include "model.hpp"
#include "instr_macros.hpp"

// RISC-V Bit-Manipulation extension, basic subset (Zbb), RV32 encodings.
// Encodings and semantics:
// https://github.com/riscv/riscv-opcodes/blob/master/extensions/rv_zbb
// https://github.com/riscv/riscv-opcodes/blob/master/extensions/rv32_zbb
namespace RV32Zbb {

// =========== R TYPE INSTRUCTIONS ===================
DECLARE_INSTR_R(Andn, 0b0110011, 0x7, 0x20, return a & ~b;);
DECLARE_INSTR_R(Orn,  0b0110011, 0x6, 0x20, return a | ~b;);
DECLARE_INSTR_R(Xnor, 0b0110011, 0x4, 0x20, return ~(a ^ b););

DECLARE_INSTR_R(Min,  0b0110011, 0x4, 0x05,
    return static_cast<int32_t>(a) < static_cast<int32_t>(b) ? a : b;
);
DECLARE_INSTR_R(Minu, 0b0110011, 0x5, 0x05, return a < b ? a : b;);
DECLARE_INSTR_R(Max,  0b0110011, 0x6, 0x05,
    return static_cast<int32_t>(a) > static_cast<int32_t>(b) ? a : b;
);
DECLARE_INSTR_R(Maxu, 0b0110011, 0x7, 0x05, return a > b ? a : b;);

DECLARE_INSTR_R(Rol, 0b0110011, 0x1, 0x30,
    return std::rotl(a, static_cast<int>(b & 31));
);
DECLARE_INSTR_R(Ror, 0b0110011, 0x5, 0x30,
    return std::rotr(a, static_cast<int>(b & 31));
);

// zext.h is encoded as pack rd, rs1, x0 on RV32.
struct ZextH : InstructionBase<ZextH, RType> {
    static constexpr uint32_t opcode = 0b0110011;
    static constexpr uint32_t funct3 = 0x4;
    static constexpr uint32_t funct7 = 0x04;
    static constexpr uint32_t rs2    = 0;

    static uint32_t compute(uint32_t a, uint32_t) {
        return a & 0xFFFFu;
    }
};

// =========== I TYPE INSTRUCTIONS ===================
// clz/ctz/cpop/sext.b/sext.h use imm[11:5] = 0x30 and imm[4:0] as selector.
struct Clz : InstructionBase<Clz, IType> {
    static constexpr uint32_t opcode = 0b0010011;
    static constexpr uint32_t funct3 = 0x1;
    static constexpr uint32_t imm12  = 0x600;

    static uint32_t compute(uint32_t a, uint32_t) {
        return std::countl_zero(a);
    }
};

struct Ctz : InstructionBase<Ctz, IType> {
    static constexpr uint32_t opcode = 0b0010011;
    static constexpr uint32_t funct3 = 0x1;
    static constexpr uint32_t imm12  = 0x601;

    static uint32_t compute(uint32_t a, uint32_t) {
        return std::countr_zero(a);
    }
};

struct Cpop : InstructionBase<Cpop, IType> {
    static constexpr uint32_t opcode = 0b0010011;
    static constexpr uint32_t funct3 = 0x1;
    static constexpr uint32_t imm12  = 0x602;

    static uint32_t compute(uint32_t a, uint32_t) {
        return std::popcount(a);
    }
};

struct SextB : InstructionBase<SextB, IType> {
    static constexpr uint32_t opcode = 0b0010011;
    static constexpr uint32_t funct3 = 0x1;
    static constexpr uint32_t imm12  = 0x604;

    static uint32_t compute(uint32_t a, uint32_t) {
        return (a & 0x80u) ? (a | 0xFFFFFF00u) : (a & 0xFFu);
    }
};

struct SextH : InstructionBase<SextH, IType> {
    static constexpr uint32_t opcode = 0b0010011;
    static constexpr uint32_t funct3 = 0x1;
    static constexpr uint32_t imm12  = 0x605;

    static uint32_t compute(uint32_t a, uint32_t) {
        return (a & 0x8000u) ? (a | 0xFFFF0000u) : (a & 0xFFFFu);
    }
};

struct Rori : InstructionBase<Rori, IType> {
    static constexpr uint32_t opcode = 0b0010011;
    static constexpr uint32_t funct3 = 0x5;
    static constexpr uint32_t funct7 = 0x30;  // imm[11:5]

    static uint32_t compute(uint32_t a, uint32_t imm) {
        return std::rotr(a, static_cast<int>(ImmSlice(imm, 0, 4)));
    }
};

struct OrcB : InstructionBase<OrcB, IType> {
    static constexpr uint32_t opcode = 0b0010011;
    static constexpr uint32_t funct3 = 0x5;
    static constexpr uint32_t imm12  = 0x287;

    static uint32_t compute(uint32_t a, uint32_t) {
        uint32_t t = a | (a >> 8) | (a >> 16) | (a >> 24);
        return (t & 0xFFu) * 0x01010101u;
    }
};

struct Rev8 : InstructionBase<Rev8, IType> {
    static constexpr uint32_t opcode = 0b0010011;
    static constexpr uint32_t funct3 = 0x5;
    static constexpr uint32_t imm12  = 0x698;

    static uint32_t compute(uint32_t a, uint32_t) {
        return __builtin_bswap32(a);
    }
};

using set = std::tuple<
    Andn, Orn, Xnor,
    Clz, Ctz, Cpop,
    Min, Minu, Max, Maxu,
    SextB, SextH,
    Rol, Ror, ZextH,
    Rori, OrcB, Rev8
>;

} // namespace RV32Zbb
