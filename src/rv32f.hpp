#pragma once

#include <cstdint>
#include <tuple>

#include "model.hpp"
#include "instr_decode.hpp"
#include "fp_softfloat.hpp"

// RISC-V single-precision floating-point extension (RV32F).
// Opcodes and encodings:
// https://github.com/riscv/riscv-opcodes/blob/master/extensions/rv_f
namespace RV32F {

// =========== Instruction base classes ===================

template <class D>
struct FpArithBase {
    static constexpr uint32_t opcode = 0x53;
    static bool matches(const Instr& raw) {
        RType i = FromRaw<RType>(raw);
        if (i.opcode != 0x53 || i.funct7 != D::funct7) return false;
        if constexpr (requires { D::rs2; }) {
            if (i.rs2 != D::rs2) return false;
        }
        return true;
    }

    static int execute(InterpreterState& s, const Instr& raw) {
        RType i = FromRaw<RType>(raw);
        uint32_t out;
        if (!D::compute(s.fp, s.fp.regs[i.rs1], s.fp.regs[i.rs2], i.funct3, out))
            return ILLEGAL_INSTR;
        s.fp.regs[i.rd] = out;
        return 0;
    }
};

template <class D>
struct FpSelectBase {
    static constexpr uint32_t opcode = 0x53;
    static bool matches(const Instr& raw) {
        RType i = FromRaw<RType>(raw);
        return i.opcode == 0x53 && i.funct7 == D::funct7 && i.funct3 == D::funct3;
    }

    static int execute(InterpreterState& s, const Instr& raw) {
        RType i = FromRaw<RType>(raw);
        s.fp.regs[i.rd] = D::compute(s.fp, s.fp.regs[i.rs1], s.fp.regs[i.rs2]);
        return 0;
    }
};

template <class D>
struct FpCompareBase {
    static constexpr uint32_t opcode = 0x53;
    static bool matches(const Instr& raw) {
        RType i = FromRaw<RType>(raw);
        return i.opcode == 0x53 && i.funct7 == D::funct7 && i.funct3 == D::funct3;
    }

    static int execute(InterpreterState& s, const Instr& raw) {
        RType i = FromRaw<RType>(raw);
        s.setReg(i.rd, D::compare(s.fp, s.fp.regs[i.rs1], s.fp.regs[i.rs2]));
        return 0;
    }
};

template <class D>
struct FpCvtToIntBase {
    static constexpr uint32_t opcode = 0x53;
    static bool matches(const Instr& raw) {
        RType i = FromRaw<RType>(raw);
        if (i.opcode != 0x53 || i.funct7 != D::funct7) return false;
        if constexpr (requires { D::rs2; }) {
            if (i.rs2 != D::rs2) return false;
        }
        return true;
    }

    static int execute(InterpreterState& s, const Instr& raw) {
        RType i = FromRaw<RType>(raw);
        uint32_t out;
        if (!D::compute(s.fp, s.fp.regs[i.rs1], i.funct3, out))
            return ILLEGAL_INSTR;
        s.setReg(i.rd, out);
        return 0;
    }
};

template <class D>
struct FpCvtToFpBase {
    static constexpr uint32_t opcode = 0x53;
    static bool matches(const Instr& raw) {
        RType i = FromRaw<RType>(raw);
        if (i.opcode != 0x53 || i.funct7 != D::funct7) return false;
        if constexpr (requires { D::rs2; }) {
            if (i.rs2 != D::rs2) return false;
        }
        return true;
    }

    static int execute(InterpreterState& s, const Instr& raw) {
        RType i = FromRaw<RType>(raw);
        uint32_t out;
        if (!D::compute(s.fp, s.regs[i.rs1], i.funct3, out))
            return ILLEGAL_INSTR;
        s.fp.regs[i.rd] = out;
        return 0;
    }
};

template <class D>
struct FpFusedBase {
    static bool matches(const Instr& raw) {
        R4Type i = FromRaw<R4Type>(raw);
        return i.opcode == D::opcode && i.fmt == 0;
    }

    static int execute(InterpreterState& s, const Instr& raw) {
        R4Type i = FromRaw<R4Type>(raw);
        uint32_t out;
        if (!D::compute(s.fp,
                        s.fp.regs[i.rs1],
                        s.fp.regs[i.rs2],
                        s.fp.regs[i.rs3],
                        i.rm,
                        out))
            return ILLEGAL_INSTR;
        s.fp.regs[i.rd] = out;
        return 0;
    }
};

// =========== Instruction declaration macros ===================

#define DECLARE_FP_ARITH(Name_, f7_, ...) \
    struct Name_ : FpArithBase<Name_> { \
        static constexpr uint32_t funct7 = f7_; \
        static bool compute(FpState& state, uint32_t a, uint32_t b, uint32_t rm, uint32_t& out) { \
            __VA_ARGS__ \
        } \
    }

#define DECLARE_FP_ARITH_RS2(Name_, f7_, rs2_, ...) \
    struct Name_ : FpArithBase<Name_> { \
        static constexpr uint32_t funct7 = f7_; \
        static constexpr uint32_t rs2 = rs2_; \
        static bool compute(FpState& state, uint32_t a, uint32_t b, uint32_t rm, uint32_t& out) { \
            __VA_ARGS__ \
        } \
    }

#define DECLARE_FP_SELECT(Name_, f7_, f3_, ...) \
    struct Name_ : FpSelectBase<Name_> { \
        static constexpr uint32_t funct7 = f7_; \
        static constexpr uint32_t funct3 = f3_; \
        static uint32_t compute(FpState& state, uint32_t a, uint32_t b) { \
            (void)state; \
            __VA_ARGS__ \
        } \
    }

// =========== Loads and stores ===================

struct Flw : InstructionBase<Flw, IType> {
    static constexpr uint32_t opcode = 0b0000111;
    static constexpr uint32_t funct3 = 0b010;

    static int execute(InterpreterState& s, const Instr& raw) {
        IType i = FromRaw<IType>(raw);
        s.fp.regs[i.rd] = s.read<uint32_t>(s.regs[i.rs1] + i.imm());
        return 0;
    }
};

struct Fsw : InstructionBase<Fsw, SType> {
    static constexpr uint32_t opcode = 0b0100111;
    static constexpr uint32_t funct3 = 0b010;

    static int execute(InterpreterState& s, const Instr& raw) {
        SType i = FromRaw<SType>(raw);
        s.write<uint32_t>(s.fp.regs[i.rs2], s.regs[i.rs1] + i.imm());
        return 0;
    }
};

// =========== Arithmetic ===================

DECLARE_FP_ARITH(FaddS, 0x00, return fp::add(state, a, b, rm, out););
DECLARE_FP_ARITH(FsubS, 0x04, return fp::sub(state, a, b, rm, out););
DECLARE_FP_ARITH(FmulS, 0x08, return fp::mul(state, a, b, rm, out););
DECLARE_FP_ARITH(FdivS, 0x0C, return fp::div(state, a, b, rm, out););
DECLARE_FP_ARITH_RS2(FsqrtS, 0x2C, 0, return fp::sqrt(state, a, b, rm, out););

// =========== Sign injection, min, max ===================

DECLARE_FP_SELECT(FsgnjS, 0x10, 0, return fp::sgnj(a, b););
DECLARE_FP_SELECT(FsgnjnS, 0x10, 1, return fp::sgnjn(a, b););
DECLARE_FP_SELECT(FsgnjxS, 0x10, 2, return fp::sgnjx(a, b););
DECLARE_FP_SELECT(FminS, 0x14, 0, return fp::min(state, a, b););
DECLARE_FP_SELECT(FmaxS, 0x14, 1, return fp::max(state, a, b););

// =========== Comparisons ===================

struct FeqS : FpCompareBase<FeqS> {
    static constexpr uint32_t funct7 = 0x50;
    static constexpr uint32_t funct3 = 2;
    static uint32_t compare(FpState& st, uint32_t a, uint32_t b) {
        return fp::eq(st, a, b);
    }
};

struct FltS : FpCompareBase<FltS> {
    static constexpr uint32_t funct7 = 0x50;
    static constexpr uint32_t funct3 = 1;
    static uint32_t compare(FpState& st, uint32_t a, uint32_t b) {
        return fp::lt(st, a, b);
    }
};

struct FleS : FpCompareBase<FleS> {
    static constexpr uint32_t funct7 = 0x50;
    static constexpr uint32_t funct3 = 0;
    static uint32_t compare(FpState& st, uint32_t a, uint32_t b) {
        return fp::le(st, a, b);
    }
};

// =========== Conversions ===================

struct FcvtWS : FpCvtToIntBase<FcvtWS> {
    static constexpr uint32_t funct7 = 0x60;
    static constexpr uint32_t rs2 = 0;
    static bool compute(FpState& st, uint32_t a, uint32_t rm, uint32_t& out) {
        return fp::fcvtWS(st, a, rm, out);
    }
};

struct FcvtWUS : FpCvtToIntBase<FcvtWUS> {
    static constexpr uint32_t funct7 = 0x60;
    static constexpr uint32_t rs2 = 1;
    static bool compute(FpState& st, uint32_t a, uint32_t rm, uint32_t& out) {
        return fp::fcvtWUS(st, a, rm, out);
    }
};

struct FcvtSW : FpCvtToFpBase<FcvtSW> {
    static constexpr uint32_t funct7 = 0x68;
    static constexpr uint32_t rs2 = 0;
    static bool compute(FpState& st, uint32_t a, uint32_t rm, uint32_t& out) {
        return fp::fcvtSW(st, a, rm, out);
    }
};

struct FcvtSWU : FpCvtToFpBase<FcvtSWU> {
    static constexpr uint32_t funct7 = 0x68;
    static constexpr uint32_t rs2 = 1;
    static bool compute(FpState& st, uint32_t a, uint32_t rm, uint32_t& out) {
        return fp::fcvtSWU(st, a, rm, out);
    }
};

// =========== Moves and class ===================

struct FmvXW : InstructionBase<FmvXW, RType> {
    static constexpr uint32_t opcode = 0x53;
    static constexpr uint32_t funct3 = 0;
    static constexpr uint32_t funct7 = 0x70;
    static constexpr uint32_t rs2 = 0;

    static int execute(InterpreterState& s, const Instr& raw) {
        RType i = FromRaw<RType>(raw);
        s.setReg(i.rd, s.fp.regs[i.rs1]);
        return 0;
    }
};

struct FclassS : InstructionBase<FclassS, RType> {
    static constexpr uint32_t opcode = 0x53;
    static constexpr uint32_t funct3 = 1;
    static constexpr uint32_t funct7 = 0x70;
    static constexpr uint32_t rs2 = 0;

    static int execute(InterpreterState& s, const Instr& raw) {
        RType i = FromRaw<RType>(raw);
        s.setReg(i.rd, fp::classify(s.fp.regs[i.rs1]));
        return 0;
    }
};

struct FmvWX : InstructionBase<FmvWX, RType> {
    static constexpr uint32_t opcode = 0x53;
    static constexpr uint32_t funct3 = 0;
    static constexpr uint32_t funct7 = 0x78;
    static constexpr uint32_t rs2 = 0;

    static int execute(InterpreterState& s, const Instr& raw) {
        RType i = FromRaw<RType>(raw);
        s.fp.regs[i.rd] = s.regs[i.rs1];
        return 0;
    }
};

// =========== Fused multiply-add ===================

struct FmaddS : FpFusedBase<FmaddS> {
    static constexpr uint32_t opcode = 0x43;
    static bool compute(FpState& st, uint32_t a, uint32_t b, uint32_t c,
                        uint32_t rm, uint32_t& out) {
        return fp::fmadd(st, a, b, c, rm, out);
    }
};

struct FmsubS : FpFusedBase<FmsubS> {
    static constexpr uint32_t opcode = 0x47;
    static bool compute(FpState& st, uint32_t a, uint32_t b, uint32_t c,
                        uint32_t rm, uint32_t& out) {
        return fp::fmsub(st, a, b, c, rm, out);
    }
};

struct FnmsubS : FpFusedBase<FnmsubS> {
    static constexpr uint32_t opcode = 0x4B;
    static bool compute(FpState& st, uint32_t a, uint32_t b, uint32_t c,
                        uint32_t rm, uint32_t& out) {
        return fp::fnmsub(st, a, b, c, rm, out);
    }
};

struct FnmaddS : FpFusedBase<FnmaddS> {
    static constexpr uint32_t opcode = 0x4F;
    static bool compute(FpState& st, uint32_t a, uint32_t b, uint32_t c,
                        uint32_t rm, uint32_t& out) {
        return fp::fnmadd(st, a, b, c, rm, out);
    }
};

using set = std::tuple<
    Flw, Fsw,
    FaddS, FsubS, FmulS, FdivS, FsqrtS,
    FsgnjS, FsgnjnS, FsgnjxS,
    FminS, FmaxS,
    FeqS, FltS, FleS,
    FcvtWS, FcvtWUS, FcvtSW, FcvtSWU,
    FmvXW, FclassS, FmvWX,
    FmaddS, FmsubS, FnmsubS, FnmaddS
>;

} // namespace RV32F
