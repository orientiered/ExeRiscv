#pragma once

#include <cstdint>
#include <tuple>
#include <utility>

// =========== R TYPE INSTRUCTIONS ===================
#define DECLARE_INSTR_R(Name_, op_, f3_, f7_, ... ) \
    struct Name_ : InstructionBase<Name_, RType> {  \
        static constexpr uint32_t opcode = op_;     \
        static constexpr uint32_t funct3 = f3_;     \
        static constexpr uint32_t funct7 = f7_;     \
        static uint32_t compute(uint32_t a, uint32_t b) { __VA_ARGS__ } \
    }

// =========== I TYPE INSTRUCTIONS ===================
#define DECLARE_INSTR_I(Name_, op_, f3_, ... ) \
    struct Name_ : InstructionBase<Name_, IType> {  \
        static constexpr uint32_t opcode = op_;     \
        static constexpr uint32_t funct3 = f3_;     \
        static uint32_t compute(uint32_t r, uint32_t imm) { __VA_ARGS__ } \
    }

// =========== S TYPE INSTRUCTIONS ===================
#define DECLARE_INSTR_S(Name_, op_, f3_, ... ) \
    struct Name_ : InstructionBase<Name_, SType> {  \
        static constexpr uint32_t opcode = op_;     \
        static constexpr uint32_t funct3 = f3_;     \
        static void store(InterpreterState &s, uint32_t r1, uint32_t r2, uint32_t imm) { __VA_ARGS__ } \
    }

// =========== B TYPE INSTRUCTIONS ===================
#define DECLARE_INSTR_B(Name_, op_, f3_, ... ) \
    struct Name_ : InstructionBase<Name_, BType> {  \
        static constexpr uint32_t opcode = op_;     \
        static constexpr uint32_t funct3 = f3_;     \
        static bool test(uint32_t r1, uint32_t r2) { __VA_ARGS__ } \
    }

#define CAT_TUPLE_DEF(T1, T2) \
    decltype(std::tuple_cat(std::declval<T1>(), std::declval<T2>()))
