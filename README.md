# ExeRiscV

A small RV32 interpreter written in C++20. It loads a statically linked RISC-V ELF executable, sets up a flat virtual memory image and stack, and executes instructions through a compile-time generated dispatch table.

## 1. Building and running tests

### Prerequisites

- CMake 3.26 or newer
- A C++20 host compiler
- The RISC-V cross toolchain: used by the tests:
  - `gcc-riscv64-unknown-elf` or `riscv-none-elf-gcc` (for systems without apt)
- GNU Make for the test-suite Makefile

*Note*: change makefile in `riscv-interpeter-task` if your toolchain is not `gcc-riscv64-unknown-elf` 
```make
# riscv-interpreter-task/Makefile
# Example with riscv-none-elf on fedora
CC = riscv-none-elf-gcc
AS = riscv-none-elf-as
```

The SoftFloat submodule is required for RV32F:

```bash
git submodule update --init --recursive
```

### Build

```bash
# Release
cmake --preset release
cmake --build --preset release
# Interpreter: build/release/interp

# Debug
cmake --preset debug
cmake --build --preset debug

# AddressSanitizer
cmake -S . -B build/asan -DCMAKE_BUILD_TYPE=Debug -DENABLE_ASAN=ON
cmake --build build/asan -j
```

`ENABLE_ASAN` adds compiler sanitizer flags. The optional interpreter-side address checks are controlled separately by the `ASAN` constant in `src/model.hpp`.

SoftFloat is built automatically with its RISC-V specialization into the CMake build directory and linked into the interpreter.

### Run a single ELF

```bash
./build/release/interp path/to/program.elf arg1 arg2
```

The program's exit code becomes the interpreter's exit code.

### Tests

```bash
cd riscv-interpreter-task
make test INTERPRETER="$(realpath ../build/release/interp)"
```

`make test` builds the test programs and runs them. See `riscv-interpreter-task/README.md` for further test-suite details.

## 2. Architecture

### 2.1 ELF loader

The loader is implemented in `src/read_elf.{hpp,cpp}`.

`ElfReader::parseElf()`:

1. Reads the ELF32 header and validates:
   - ELF magic
   - `e_machine == EM_RISCV`
   - `e_type == ET_EXEC`
2. Walks the program headers and collects every `PT_LOAD` segment.
3. Computes one contiguous virtual-memory range:
   - `base_addr = min(p_vaddr)` over all `PT_LOAD` segments
   - `vmem.resize(max(p_vaddr + p_memsz) - base_addr)`
4. Copies `p_filesz` bytes from each `PT_LOAD` segment into the image at:
   ```text
   vmem[p_vaddr - base_addr]
   ```
   The rest of each segment up to `p_memsz` remains zero, which covers BSS.
5. Searches `SHT_SYMTAB` for `__global_pointer$` and stores its value in `ParsedElf::global_ptr`.

There is no paging or MMU. All interpreter virtual addresses use the same translation offset:

```text
physical address = virtual address - base_addr
virtual address  = physical address + base_addr
```

`ParsedElf` contains:

```cpp
struct ParsedElf {
    uint32_t base_addr;
    uint32_t entry_point;
    uint32_t global_ptr;
    std::vector<uint8_t> vmem;
};
```

`InterpreterState` then builds the final flat memory image:

```text
low addresses
+---------------------------+  base_addr
| ELF PT_LOAD image         |
| (including zeroed BSS)    |
+---------------------------+  base_addr + data_boundary
| stack region              |  512 KiB, grows downward
+---------------------------+  sp
| argc                      |
| argv[0] ... argv[argc-1]  |
| argv strings              |
+---------------------------+
high addresses
```

Initial state setup:

- `pc = elf.entry_point`
- `regs[REG_GP] = elf.global_ptr`
- `regs[REG_SP] = VirtAddr(data_boundary + STACK_SIZE)`
- `argc` and `argv` are written at the top of the stack region, followed by the argument strings.
- The stack region is `STACK_SIZE = 512 KiB` and starts after the aligned ELF image.

The ELF image is copied into the beginning of `memory`; the vector is zero-initialized, so BSS bytes not present in the file are zero.

### 2.2 Interpreter state

`InterpreterState` is defined in `src/model.hpp`:

```cpp
class InterpreterState {
public:
    std::array<uint32_t, REG_COUNT> regs;
    FpState fp;
    uint32_t pc;
    uint32_t next_pc;
    uint32_t base_addr;
    std::vector<uint8_t> memory;
    std::optional<int> return_code;
};
```

- `regs[0]` is the architectural zero register. `setReg()` ignores writes to it.
- `fp` holds the 32 FP registers as raw binary32 bit patterns, plus `fcsr` (`fflags` and `frm`). `f0` is writable.
- `pc` is the address of the current instruction.
- `next_pc` is the default fall-through address and is modified by branches and jumps.
- `base_addr` is the single virtual-to-physical translation offset.
- `memory` holds the ELF image, stack, and argv data in one contiguous buffer.
- `return_code` stores the value passed to the `exit` syscall.

Helpers:

```cpp
uint32_t PhysAddr(uint32_t virt);
uint32_t VirtAddr(uint32_t phys);
void*    MemAddr(uint32_t virt);

template <typename T> T    read(uint32_t virt);
template <typename T> void write(T value, uint32_t virt);

void setReg(uint32_t reg, uint32_t value);
uint32_t fetch();
int execute();
```

`read()` and `write()` reinterpret the flat memory buffer at the translated address. An optional bounds check can be enabled with the `ASAN` constant in `src/model.hpp`.

The execution loop in `src/model.cpp` is:

```text
fetch instruction at pc
next_pc = pc + 4
dispatch(instruction)
if illegal -> stop with ILLEGAL_INSTR
if halt    -> stop with return_code
pc = next_pc
```

### 2.3 Instruction definitions: CRTP and tuples

Instruction decoding is in `src/instr_decode.hpp`. The raw instruction is a `uint32_t`, decoded through packed bitfield structs:

- `RType`
- `IType`
- `SType`
- `BType`
- `UType`
- `JType`
- `R4Type` for the fused multiply-add family

`FromRaw<Format>(raw)` converts the raw word into one of these formats. `ImmSlice()` and `SignExtend()` provide immediate extraction and sign extension.

Instructions use CRTP through `InstructionBase<Derived, Format>`. The base class is specialized per format:

```cpp
template <class D> struct InstructionBase<D, RType>;
template <class D> struct InstructionBase<D, IType>;
template <class D> struct InstructionBase<D, SType>;
template <class D> struct InstructionBase<D, BType>;
template <class D> struct InstructionBase<D, UType>;
template <class D> struct InstructionBase<D, JType>;
```

Each specialization provides `matches()` and `execute()`. An instruction can override either when its encoding is special, such as loads, stores, jumps, syscalls, or instructions with extra selector fields.

The common instruction macros are in `src/instr_macros.hpp`:

| Macro | Generates |
|---|---|
| `DECLARE_INSTR_R(Name, opcode, funct3, funct7, body)` | `opcode`, `funct3`, `funct7`, and `compute(a, b)` |
| `DECLARE_INSTR_I(Name, opcode, funct3, body)` | `opcode`, `funct3`, and `compute(r, imm)` |
| `DECLARE_INSTR_S(Name, opcode, funct3, body)` | `opcode`, `funct3`, and `store(state, r1, r2, imm)` |
| `DECLARE_INSTR_B(Name, opcode, funct3, body)` | `opcode`, `funct3`, and `test(r1, r2)` |

Custom instruction structs define `matches()` themselves when the generic fields are not enough.

The generic matchers also support optional compile-time selectors, detected with `if constexpr (requires { ... })`:

- R-type optional `static constexpr uint32_t rs2;`
- I-type optional `static constexpr uint32_t funct7;` for `imm[11:5]`
- I-type optional `static constexpr uint32_t imm12;` for an exact 12-bit immediate

This allows Zbb instructions such as `zext.h`, `rori`, `clz`, `ctz`, `cpop`, `sext.b`, `sext.h`, `orc.b`, and `rev8` to reuse the generic bases without adding separate template specializations.

Instructions are grouped into per-extension tuples:

```cpp
namespace RV32I {
    using set = std::tuple<Add, Sub, ..., Ecall, Ebreak>;
}

namespace RV32ext_M {
    using set = std::tuple<Mul, Mulh, ..., Rem, Remu>;
}

namespace RV32F {
    using set = std::tuple<Flw, Fsw, FaddS, ..., FnmaddS>;
}

namespace RV32Zbb {
    using set = std::tuple<Andn, Orn, ..., OrcB, Rev8>;
}
```

`src/isa.hpp` composes them:

```cpp
namespace ISA {
    using set = CAT_TUPLE_DEF(
        CAT_TUPLE_DEF(RV32IM::set, RV32F::set),
        RV32Zbb::set);
}
```

RV32F lives in `src/rv32f.hpp`. It uses F-specific CRTP bases because OP-FP uses `funct3` as the rounding mode and writes to the FP register file. Arithmetic and conversions are delegated to SoftFloat through `src/fp_softfloat.hpp`; no host floating-point operations are used.

Adding a new extension means:

1. Define its instruction structs.
2. Give the extension a `using set = std::tuple<...>`.
3. Add that tuple to `ISA::set`.
4. Implement any extra state or helper behavior it needs.

### 2.4 Compile-time dispatch table

`src/model.cpp` builds the dispatch table at compile time:

```cpp
using InstrExecuteFn = int (*)(InterpreterState&, const Instr&);

struct Handler {
    bool (*matches)(const Instr&);
    int  (*execute)(InterpreterState&, const Instr&);
};

struct OpcodeSlot {
    uint16_t offset;
    uint8_t  count;
};

template <class... Is>
struct DispatchTable {
    std::array<Handler, sizeof...(Is)> flat;
    std::array<OpcodeSlot, 128>        slots;
};
```

`buildDispatch(std::tuple<Is...>)` is `consteval`. It loops over all 7-bit opcode values `0..127` and packs every instruction with the same opcode into a contiguous range of `flat`. The corresponding `slots[opcode]` stores the offset and count.

At runtime:

```text
opcode = instruction & 0x7f
slot   = slots[opcode]
for each handler in flat[slot.offset ... slot.offset + slot.count):
    if handler.matches(instruction):
        return handler.execute(state, instruction)
return ILLEGAL_INSTR
```

The order of instructions inside an extension tuple is therefore the match priority within one opcode. Instructions with overlapping encodings must be ordered appropriately, or must use the optional selector fields described above.

All decoding and table construction happens at compile time; runtime dispatch is a slot lookup plus a small linear scan over instructions sharing that opcode.

## 3. Supported instruction sets

### RV32I

- Integer register-register: `add`, `sub`, `xor`, `or`, `and`, `sll`, `srl`, `sra`, `slt`, `sltu`
- Integer register-immediate: `addi`, `xori`, `ori`, `andi`, `slli`, `srli`, `srai`, `slti`, `sltiu`
- Loads: `lb`, `lh`, `lw`, `lbu`, `lhu`
- Stores: `sb`, `sh`, `sw`
- Branches: `beq`, `bne`, `blt`, `bge`, `bltu`, `bgeu`
- Jumps and upper immediates: `jal`, `jalr`, `lui`, `auipc`
- Environment: `ecall`, `ebreak`

`ecall` currently implements:

- `read` (syscall 63)
- `write` (syscall 64)
- `exit` (syscall 93)

The syscall number is taken from `a7`.

### RV32M

- `mul`
- `mulh`
- `mulhu`
- `mulhsu`
- `div`
- `divu`
- `rem`
- `remu`

### RV32F

Single-precision floating point, implemented with the SoftFloat RISC-V specialization. All five RISC-V rounding modes are supported, including RMM.

- Loads and stores: `flw`, `fsw`
- Arithmetic: `fadd.s`, `fsub.s`, `fmul.s`, `fdiv.s`, `fsqrt.s`
- Sign injection: `fsgnj.s`, `fsgnjn.s`, `fsgnjx.s`
- Min/max: `fmin.s`, `fmax.s`
- Comparisons: `feq.s`, `flt.s`, `fle.s`
- Conversions: `fcvt.w.s`, `fcvt.wu.s`, `fcvt.s.w`, `fcvt.s.wu`
- Moves and classification: `fmv.x.w`, `fmv.w.x`, `fclass.s`
- Fused multiply-add: `fmadd.s`, `fmsub.s`, `fnmsub.s`, `fnmadd.s`

### RV32 Zbb

- `andn`
- `orn`
- `xnor`
- `clz`
- `ctz`
- `cpop`
- `min`
- `minu`
- `max`
- `maxu`
- `sext.b`
- `sext.h`
- `rol`
- `ror`
- `zext.h`
- `rori`
- `orc.b`
- `rev8`

All implemented extensions are always enabled. There is no per-ELF ISA filtering yet, so an ELF is not rejected if its header or instructions target an extension that is not present; unsupported instructions are reported as illegal at execution time.

### Not implemented yet

- RV32D double-precision floating point
- Zicsr / floating-point CSRs
- Other bit-manipulation subsets such as Zba, Zbs, and Zbc
