// -----------------------------------------------------------------------------
// rvgm-run - standalone runner for the golden model
//
//   rvgm-run [--trace] [--max-insns N] program.elf
//
// Executes until the program writes the `tohost` symbol (riscv-tests
// convention: 1 = PASS, (n << 1) | 1 = FAIL in test n) or N instructions.
// --trace prints a Spike-style commit log, one line per instruction.
// -----------------------------------------------------------------------------
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

#include "rvgm/rv32i_model.h"

int main(int argc, char** argv) {
  bool trace = false;
  uint64_t max_insns = 10'000'000;
  const char* elf = nullptr;
  for (int i = 1; i < argc; ++i) {
    if (!std::strcmp(argv[i], "--trace")) trace = true;
    else if (!std::strcmp(argv[i], "--max-insns") && i + 1 < argc) max_insns = std::strtoull(argv[++i], nullptr, 0);
    else elf = argv[i];
  }
  if (!elf) {
    std::fprintf(stderr, "usage: %s [--trace] [--max-insns N] program.elf\n", argv[0]);
    return 2;
  }

  rvgm::Rv32iModel m;
  uint32_t tohost = 0;
  uint32_t entry;
  try {
    entry = rvgm::load_elf(m.mem(), elf, &tohost);
  } catch (const std::exception& e) {
    std::fprintf(stderr, "error: %s\n", e.what());
    return 2;
  }
  if (!tohost) {
    std::fprintf(stderr, "error: no 'tohost' symbol in %s\n", elf);
    return 2;
  }
  m.reset(entry);

  const auto t0 = std::chrono::steady_clock::now();
  uint64_t n = 0;
  int rc = 3;  // timeout
  for (; n < max_insns; ++n) {
    const rvgm::Retire r = m.step();
    if (trace) {
      std::printf("core   0: 0x%08x (0x%08x) %-32s", r.pc, r.insn, rvgm::disasm(r.insn, r.pc).c_str());
      if (r.trap) std::printf(" trap cause=%u", r.trap_cause);
      if (r.rd_addr) std::printf(" x%-2u 0x%08x", r.rd_addr, r.rd_wdata);
      if (r.mem_rmask) std::printf(" mem 0x%08x rd 0x%08x", r.mem_addr, r.mem_rdata);
      if (r.mem_wmask) std::printf(" mem 0x%08x wr 0x%08x/%x", r.mem_addr, r.mem_wdata, r.mem_wmask);
      std::printf("\n");
    }
    if (r.mem_wmask && r.mem_addr == (tohost & ~3u)) {
      const uint32_t v = m.mem().read32(tohost & ~3u);
      if (v != 0) {
        ++n;
        rc = (v == 1) ? 0 : 1;
        if (rc) std::fprintf(stderr, "FAIL: test %u\n", v >> 1);
        break;
      }
    }
  }
  const double s = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
  std::fprintf(stderr, "%s: %s after %llu instructions (%.1f MIPS)\n", elf,
               rc == 0 ? "PASS" : rc == 1 ? "FAIL" : "TIMEOUT",
               static_cast<unsigned long long>(n), s > 0 ? n / s / 1e6 : 0.0);
  return rc;
}
