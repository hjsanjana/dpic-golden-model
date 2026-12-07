# rvgm: C++ golden reference model with DPI-C integration

[![ci](https://github.com/hjsanjana/dpic-golden-model/actions/workflows/ci.yml/badge.svg)](https://github.com/hjsanjana/dpic-golden-model/actions/workflows/ci.yml)
![C++17](https://img.shields.io/badge/C%2B%2B-17-blue)
![riscv-tests](https://img.shields.io/badge/riscv--tests-47%2F47-brightgreen)

An instruction-accurate **RV32I + Zicsr** reference model in C++17, with a
**SystemVerilog DPI-C bridge**. It is the scoreboard reference in
[riscv-uvm-pipeline](https://github.com/hjsanjana/riscv-uvm-pipeline): for
every instruction the RTL retires, the UVM scoreboard calls `rvgm_step()` and
compares 12 architectural fields. A wrong result is reported at the
instruction that caused it, with a disassembled trace. No waveform needed.

```
UVM_ERROR [LOCKSTEP] RTL/model mismatch at retire #459 (cycle 545), pc=00000648 slti tp, s1, 260
    rd_wdata   expected 0         actual 1
  last 12 retired:
       #456 pc=0000063c lb s5, 34(t5)            x21<=00000000 LD[00010820/0100]=00000000
       #457 pc=00000640 lb s1, 32(t5)            x9<=00000000  LD[00010820/0001]=00000000
       #458 pc=00000644 jalr s1, 20(s11)         x9<=00000648
    >> #459 pc=00000648 slti tp, s1, 260         x4<=00000001
```
<sub>A real catch: an injected forwarding-priority bug made `slti` read the older
`lb` result (in WB) instead of the newer `jalr` link value (in MEM).</sub>

## What is in the box

| | |
|---|---|
| `src/rv32i_model.cc` | The ISA model. Every WARL field, trap cause, `mtval`, byte-lane mask and `mstatus` side effect is specified to match the RTL exactly. |
| `src/disasm.cc` | objdump-style disassembler with ABI register names (`addi a0, sp, -16`), used in every trace and error message. |
| `src/elf_loader.cc` | ELF32 loader (PT_LOAD segments and the `tohost` symbol). |
| `dpi/rvgm_dpi.cc` + `sv/rvgm_dpi_pkg.sv` | The DPI-C bridge. Instances are opaque `chandle`s, so several models can coexist (one per hart, or one per checker). |
| `tools/rvgm_run.cc` | Standalone runner with a Spike-style commit log (`--trace`), about 60-100 MIPS. |
| `tests/` | 20 GoogleTest unit tests: ALU corner cases, sign extension, byte lanes, misaligned traps, illegal encodings, CSR WARL, `ecall`/`mret` round trip, disassembly. |
| `riscv-tests-env/` | A minimal M-mode environment for running the **official riscv-tests** on a hart that implements only the CSRs listed below. |
| `sv/test/tb_dpi_smoke.sv` | A pure-SystemVerilog test: loads an ELF and steps the model through DPI. |

## Verification of the verifier

A reference model is only useful if it is right, so it is checked
independently of the RTL:

* **Official riscv-tests: 47/47 pass** (40 rv32ui + 7 rv32mi).
  `fence_i` (Zifencei is not implemented) and `ma_data` (this hart traps on
  misaligned accesses rather than completing them) are excluded by design.
* 20 unit tests for corners that the official suite does not pin down
  (`mtval` contents, WARL masking, read-only CSR writes, x0 writes).
* Built with `-Wall -Wextra -Werror`, and CI also runs the tests under
  AddressSanitizer and UndefinedBehaviorSanitizer.

```bash
make test          # CMake build + GoogleTest
make riscv-tests   # fetch (pinned), build and run rv32ui + rv32mi on the model
make dpi-smoke     # drive the model from SystemVerilog via DPI (Verilator)
```

## DPI-C API

```systemverilog
import rvgm_dpi_pkg::*;

chandle m = rvgm_new(32'h0);                         // reset PC
void'(rvgm_load_elf(m, "prog.elf", entry, tohost));  // or rvgm_mem_write() per word
rvgm_reset(m, entry);

rvgm_step(m, pc, insn, next_pc, trap, cause,          // one instruction, all effects
          rd, rd_wdata, mem_addr, rmask, wmask, rdata, wdata);
$display("%s", rvgm_disasm(insn, pc));
rvgm_get_reg(m, 10); rvgm_get_csr(m, 12'h342); rvgm_mem_read(m, addr);
rvgm_free(m);
```

The retirement record has the same fields as the RTL's RVFI-style trace:
`pc`, `insn`, `next_pc`, `trap`, `trap_cause`, `rd_addr`, `rd_wdata`,
`mem_addr` (word aligned), `mem_rmask`, `mem_wmask`, `mem_rdata` (full word)
and `mem_wdata` (lane aligned, unwritten lanes zero). Canonical forms mean the
comparison is a plain equality per field, with no special cases in the
scoreboard.

For VCS, Questa and Xcelium, link `librvgm_dpi.so` (built by CMake) with
`-sv_lib`. Verilator compiles the sources directly.

## Architectural specification

| Item | Behaviour |
|---|---|
| ISA | RV32I + Zicsr, M-mode only, no interrupts |
| CSRs | `mstatus` (MIE/MPIE writable, MPP reads 11), `misa` (RO value, writes ignored), `mtvec` (direct mode, [1:0]=0), `mscratch`, `mepc` ([1:0]=0), `mcause`, `mtval`, `mvendorid`/`marchid`/`mimpid`/`mhartid` (read-only 0) |
| Illegal | non-RV32I encodings, reserved funct3/funct7, unknown CSRs, writes to read-only CSRs, `FENCE.I`, `WFI`; `mtval` = instruction bits |
| Misaligned | loads/stores trap (cause 4/6, `mtval` = address); taken branches/jumps to a non-4-byte-aligned target trap on the branch (cause 0, `mtval` = target) |
| `ecall`/`ebreak` | cause 11 / 3, `mtval` = 0 |
| Trap entry | `mepc` <- pc, `MPIE` <- `MIE`, `MIE` <- 0, pc <- `mtvec` |
| `mret` | pc <- `mepc`, `MIE` <- `MPIE`, `MPIE` <- 1 |

## License

MIT. The riscv-tests and riscv-test-env are fetched at build time at pinned
revisions (BSD licensed).
