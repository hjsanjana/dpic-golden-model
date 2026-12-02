// Unit tests for the rvgm RV32I golden model.
#include <gtest/gtest.h>

#include <initializer_list>

#include "asm.h"
#include "rvgm/rv32i_model.h"

using namespace asmr;
using rvgm::Retire;
using rvgm::Rv32iModel;

namespace {

class ModelTest : public ::testing::Test {
 protected:
  Rv32iModel m{0};
  void load(std::initializer_list<uint32_t> prog, uint32_t at = 0) {
    uint32_t a = at;
    for (uint32_t w : prog) { m.mem().write32(a, w); a += 4; }
  }
  Retire step() { return m.step(); }
  void run(int n) { for (int k = 0; k < n; ++k) m.step(); }
};

// -------------------------------------------------------------------------- ALU
TEST_F(ModelTest, AddiAndX0IsHardwiredZero) {
  load({li(1, 5), addi(0, 1, 7), addi(2, 0, -1)});
  Retire r = step();
  EXPECT_EQ(r.rd_addr, 1u);
  EXPECT_EQ(r.rd_wdata, 5u);
  r = step();
  EXPECT_EQ(r.rd_addr, 0u) << "writes to x0 must not be reported";
  EXPECT_EQ(m.reg(0), 0u);
  step();
  EXPECT_EQ(m.reg(2), 0xFFFFFFFFu);
}

TEST_F(ModelTest, SignedVersusUnsignedCompare) {
  load({li(1, -1), li(2, 1), slt(3, 1, 2), sltu(4, 1, 2)});
  run(4);
  EXPECT_EQ(m.reg(3), 1u);
  EXPECT_EQ(m.reg(4), 0u);
}

TEST_F(ModelTest, ArithmeticShiftsKeepSign) {
  load({lui(1, 0x80000), srai(2, 1, 4), li(3, 31), sra(4, 1, 3)});
  run(4);
  EXPECT_EQ(m.reg(2), 0xF8000000u);
  EXPECT_EQ(m.reg(4), 0xFFFFFFFFu);
}

TEST_F(ModelTest, ShiftAmountUsesOnlyLow5Bits) {
  load({li(1, 1), li(2, 33), r(0, 2, 1, 1, 3, 0x33)});  // sll x3, x1, x2
  run(3);
  EXPECT_EQ(m.reg(3), 2u);
}

// ------------------------------------------------------------------ control flow
TEST_F(ModelTest, BranchTakenAndNotTaken) {
  load({li(1, 1), beq(1, 0, 8), bne(1, 0, 8), kNop, li(5, 9)});
  run(2);
  EXPECT_EQ(m.pc(), 8u) << "beq not taken -> fall through";
  Retire r = step();
  EXPECT_EQ(r.next_pc, 16u);
  step();
  EXPECT_EQ(m.reg(5), 9u);
}

TEST_F(ModelTest, JalLinksAndJumps) {
  load({jal(1, 12)});
  Retire r = step();
  EXPECT_EQ(r.rd_addr, 1u);
  EXPECT_EQ(r.rd_wdata, 4u);
  EXPECT_EQ(r.next_pc, 12u);
}

TEST_F(ModelTest, JalrClearsBitZero) {
  load({li(1, 0x21), jalr(2, 1, 0)});
  run(1);
  Retire r = step();
  EXPECT_FALSE(r.trap);
  EXPECT_EQ(r.next_pc, 0x20u);
  EXPECT_EQ(r.rd_wdata, 8u);
}

TEST_F(ModelTest, MisalignedJumpTargetTrapsOnTheJump) {
  load({li(1, 0x100), csrrw(0, Rv32iModel::kMtvec, 1), li(2, 0x22), jalr(3, 2, 0)});
  run(3);
  Retire r = step();
  EXPECT_TRUE(r.trap);
  EXPECT_EQ(r.trap_cause, Rv32iModel::kExcInsnMisaligned);
  EXPECT_EQ(r.rd_addr, 0u) << "trapping instruction must not write rd";
  EXPECT_EQ(r.next_pc, 0x100u);
  uint32_t v;
  m.read_csr(Rv32iModel::kMepc, v);  EXPECT_EQ(v, 12u);
  m.read_csr(Rv32iModel::kMtval, v); EXPECT_EQ(v, 0x22u);
}

TEST_F(ModelTest, MisalignedTakenBranchTraps) {
  // Branch offset 6 is a legal encoding but the target is not 4-byte aligned.
  load({beq(0, 0, 6)});
  Retire r = step();
  EXPECT_TRUE(r.trap);
  EXPECT_EQ(r.trap_cause, Rv32iModel::kExcInsnMisaligned);
}

TEST_F(ModelTest, MisalignedNotTakenBranchDoesNotTrap) {
  load({bne(0, 0, 6)});
  EXPECT_FALSE(step().trap);
}

// ------------------------------------------------------------------- memory
TEST_F(ModelTest, StoreByteLaneMasksAndLoadSignExtension) {
  load({lui(1, 0x1), li(2, -128), sb(2, 1, 3), lb(3, 1, 3), lbu(4, 1, 3), lw(5, 1, 0)});
  run(2);
  Retire st = step();
  EXPECT_EQ(st.mem_addr, 0x1000u);
  EXPECT_EQ(st.mem_wmask, 0x8u);
  EXPECT_EQ(st.mem_wdata, 0x80000000u) << "unwritten lanes must be zero";
  Retire ld = step();
  EXPECT_EQ(ld.mem_rmask, 0x8u);
  EXPECT_EQ(m.reg(3), 0xFFFFFF80u);
  step();
  EXPECT_EQ(m.reg(4), 0x80u);
  step();
  EXPECT_EQ(m.reg(5), 0x80000000u);
}

TEST_F(ModelTest, HalfwordAccesses) {
  load({lui(1, 0x1), lui(2, 0x8001), addi(2, 2, 0x234), sh(2, 1, 2), lh(3, 1, 2), lhu(4, 1, 2)});
  run(4);
  Retire r = step();
  EXPECT_EQ(r.mem_rmask, 0xCu);
  EXPECT_EQ(m.reg(3), 0x00001234u);
  step();
  EXPECT_EQ(m.reg(4), 0x00001234u);
}

TEST_F(ModelTest, MisalignedLoadAndStoreTrapWithAddressInMtval) {
  load({li(1, 0x200), csrrw(0, Rv32iModel::kMtvec, 1), li(2, 0x101), lw(3, 2, 0)});
  run(3);
  Retire r = step();
  EXPECT_TRUE(r.trap);
  EXPECT_EQ(r.trap_cause, Rv32iModel::kExcLoadMisaligned);
  EXPECT_EQ(r.mem_rmask, 0u) << "faulting access must not touch memory";
  uint32_t v;
  m.read_csr(Rv32iModel::kMtval, v);
  EXPECT_EQ(v, 0x101u);

  load({sh(0, 2, 0)}, 0x200);
  r = step();
  EXPECT_TRUE(r.trap);
  EXPECT_EQ(r.trap_cause, Rv32iModel::kExcStoreMisaligned);
  EXPECT_EQ(r.mem_wmask, 0u);
}

// --------------------------------------------------------------- exceptions
TEST_F(ModelTest, IllegalEncodingsTrapWithInstructionInMtval) {
  const uint32_t bad[] = {
      0x00000000u,                 // all-zero (compressed space)
      r(0x01, 2, 1, 0, 3, 0x33),   // MUL: M extension not implemented
      r(0x20, 2, 1, 1, 3, 0x33),   // SLL with funct7 = 0x20
      i(0, 1, 3, 3, 0x03),         // LD on RV32
      i(0, 0, 1, 0, 0x0F),         // FENCE.I (Zifencei absent)
      0x10500073u,                 // WFI
      csrrs(1, 0xC00, 0),          // cycle CSR not implemented
      csrrw(0, Rv32iModel::kMhartid, 1),  // write to read-only CSR
  };
  for (uint32_t insn : bad) {
    m.reset(0);
    load({insn});
    Retire r = step();
    EXPECT_TRUE(r.trap) << std::hex << insn;
    EXPECT_EQ(r.trap_cause, Rv32iModel::kExcIllegalInsn) << std::hex << insn;
    uint32_t v;
    m.read_csr(Rv32iModel::kMtval, v);
    EXPECT_EQ(v, insn);
  }
}

TEST_F(ModelTest, EcallEbreakAndMretRoundTrip) {
  // main @0: enable MIE, set mtvec=0x40, ecall, then li x9,1
  load({li(1, 0x40), csrrw(0, Rv32iModel::kMtvec, 1), csrrsi(0, Rv32iModel::kMstatus, 8),
        kEcall, li(9, 1)});
  // handler @0x40: mepc += 4; mret
  load({csrrs(5, Rv32iModel::kMepc, 0), addi(5, 5, 4), csrrw(0, Rv32iModel::kMepc, 5), kMret},
       0x40);
  run(3);
  Retire r = step();
  EXPECT_TRUE(r.trap);
  EXPECT_EQ(r.trap_cause, Rv32iModel::kExcEcallM);
  uint32_t ms;
  m.read_csr(Rv32iModel::kMstatus, ms);
  EXPECT_EQ(ms & 0x88u, 0x80u) << "trap: MPIE <- MIE, MIE <- 0";
  run(3);
  r = step();  // mret
  EXPECT_EQ(r.next_pc, 16u);
  m.read_csr(Rv32iModel::kMstatus, ms);
  EXPECT_EQ(ms & 0x88u, 0x88u) << "mret: MIE <- MPIE, MPIE <- 1";
  step();
  EXPECT_EQ(m.reg(9), 1u);

  m.reset(0);
  load({kEbreak});
  EXPECT_EQ(step().trap_cause, Rv32iModel::kExcBreakpoint);
}

// ---------------------------------------------------------------------- CSRs
TEST_F(ModelTest, CsrWarlBehaviour) {
  load({li(1, -1),
        csrrw(0, Rv32iModel::kMtvec, 1), csrrs(2, Rv32iModel::kMtvec, 0),
        csrrw(0, Rv32iModel::kMepc, 1), csrrs(3, Rv32iModel::kMepc, 0),
        csrrw(0, Rv32iModel::kMisa, 0), csrrs(4, Rv32iModel::kMisa, 0),
        csrrw(0, Rv32iModel::kMstatus, 1), csrrs(5, Rv32iModel::kMstatus, 0)});
  run(9);
  EXPECT_EQ(m.reg(2), 0xFFFFFFFCu);
  EXPECT_EQ(m.reg(3), 0xFFFFFFFCu);
  EXPECT_EQ(m.reg(4), Rv32iModel::kMisaValue) << "misa writes are ignored";
  EXPECT_EQ(m.reg(5), 0x1888u) << "only MIE/MPIE writable, MPP reads as M";
}

TEST_F(ModelTest, CsrReadOnlyAccessWithX0IsLegal) {
  load({csrrs(1, Rv32iModel::kMhartid, 0), csrrsi(2, Rv32iModel::kMvendorid, 0)});
  EXPECT_FALSE(step().trap);
  EXPECT_FALSE(step().trap);
}

TEST_F(ModelTest, CsrSetClearReturnOldValue) {
  load({li(1, 0xF0), csrrw(0, Rv32iModel::kMscratch, 1), li(2, 0x3C),
        csrrc(3, Rv32iModel::kMscratch, 2), csrrs(4, Rv32iModel::kMscratch, 0)});
  run(5);
  EXPECT_EQ(m.reg(3), 0xF0u);
  EXPECT_EQ(m.reg(4), 0xC0u);
}

// --------------------------------------------------------------- disassembler
TEST(Disasm, CommonForms) {
  EXPECT_EQ(rvgm::disasm(addi(10, 2, -16)), "addi a0, sp, -16");
  EXPECT_EQ(rvgm::disasm(li(5, 42)), "li t0, 42");
  EXPECT_EQ(rvgm::disasm(sw(1, 2, 12)), "sw ra, 12(sp)");
  EXPECT_EQ(rvgm::disasm(jal(0, 8), 0x100), "j 0x108");
  EXPECT_EQ(rvgm::disasm(0x00008067u), "ret");
  EXPECT_EQ(rvgm::disasm(csrrs(5, 0x342, 0)), "csrr t0, mcause");
  EXPECT_EQ(rvgm::disasm(kMret), "mret");
  EXPECT_EQ(rvgm::disasm(0xFFFFFFFFu), ".word 0xffffffff");
}

TEST(SparseMemory, UnwrittenReadsZeroAndStrobesMerge) {
  rvgm::SparseMemory mem;
  EXPECT_EQ(mem.read32(0x12345670), 0u);
  mem.write32(0x80000000, 0xAABBCCDD);
  mem.write32(0x80000000, 0x11223344, 0x5);
  EXPECT_EQ(mem.read32(0x80000000), 0xAA22CC44u);
  EXPECT_EQ(mem.page_count(), 1u);
}

}  // namespace
