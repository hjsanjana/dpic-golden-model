// Tiny RV32I encoder used by the unit tests.
#pragma once
#include <cstdint>
#include <vector>

namespace asmr {

inline uint32_t r(uint32_t f7, uint32_t rs2, uint32_t rs1, uint32_t f3, uint32_t rd, uint32_t op) {
  return (f7 << 25) | (rs2 << 20) | (rs1 << 15) | (f3 << 12) | (rd << 7) | op;
}
inline uint32_t i(int32_t imm, uint32_t rs1, uint32_t f3, uint32_t rd, uint32_t op) {
  return (uint32_t(imm & 0xFFF) << 20) | (rs1 << 15) | (f3 << 12) | (rd << 7) | op;
}
inline uint32_t s(int32_t imm, uint32_t rs2, uint32_t rs1, uint32_t f3) {
  const uint32_t u = uint32_t(imm) & 0xFFF;
  return ((u >> 5) << 25) | (rs2 << 20) | (rs1 << 15) | (f3 << 12) | ((u & 31) << 7) | 0x23;
}
inline uint32_t b(int32_t off, uint32_t rs2, uint32_t rs1, uint32_t f3) {
  const uint32_t u = uint32_t(off);
  return (((u >> 12) & 1) << 31) | (((u >> 5) & 63) << 25) | (rs2 << 20) | (rs1 << 15) |
         (f3 << 12) | (((u >> 1) & 15) << 8) | (((u >> 11) & 1) << 7) | 0x63;
}
inline uint32_t j(int32_t off, uint32_t rd) {
  const uint32_t u = uint32_t(off);
  return (((u >> 20) & 1) << 31) | (((u >> 1) & 1023) << 21) | (((u >> 11) & 1) << 20) |
         (((u >> 12) & 255) << 12) | (rd << 7) | 0x6F;
}

inline uint32_t addi(uint32_t rd, uint32_t rs1, int32_t imm) { return i(imm, rs1, 0, rd, 0x13); }
inline uint32_t li(uint32_t rd, int32_t imm) { return addi(rd, 0, imm); }
inline uint32_t lui(uint32_t rd, uint32_t imm20) { return (imm20 << 12) | (rd << 7) | 0x37; }
inline uint32_t add(uint32_t rd, uint32_t a, uint32_t b2) { return r(0, b2, a, 0, rd, 0x33); }
inline uint32_t sub(uint32_t rd, uint32_t a, uint32_t b2) { return r(0x20, b2, a, 0, rd, 0x33); }
inline uint32_t sra(uint32_t rd, uint32_t a, uint32_t b2) { return r(0x20, b2, a, 5, rd, 0x33); }
inline uint32_t slt(uint32_t rd, uint32_t a, uint32_t b2) { return r(0, b2, a, 2, rd, 0x33); }
inline uint32_t sltu(uint32_t rd, uint32_t a, uint32_t b2) { return r(0, b2, a, 3, rd, 0x33); }
inline uint32_t srai(uint32_t rd, uint32_t a, uint32_t sh) { return r(0x20, sh, a, 5, rd, 0x13); }
inline uint32_t lw(uint32_t rd, uint32_t rs1, int32_t o) { return i(o, rs1, 2, rd, 0x03); }
inline uint32_t lh(uint32_t rd, uint32_t rs1, int32_t o) { return i(o, rs1, 1, rd, 0x03); }
inline uint32_t lb(uint32_t rd, uint32_t rs1, int32_t o) { return i(o, rs1, 0, rd, 0x03); }
inline uint32_t lbu(uint32_t rd, uint32_t rs1, int32_t o) { return i(o, rs1, 4, rd, 0x03); }
inline uint32_t lhu(uint32_t rd, uint32_t rs1, int32_t o) { return i(o, rs1, 5, rd, 0x03); }
inline uint32_t sw(uint32_t rs2, uint32_t rs1, int32_t o) { return s(o, rs2, rs1, 2); }
inline uint32_t sh(uint32_t rs2, uint32_t rs1, int32_t o) { return s(o, rs2, rs1, 1); }
inline uint32_t sb(uint32_t rs2, uint32_t rs1, int32_t o) { return s(o, rs2, rs1, 0); }
inline uint32_t beq(uint32_t a, uint32_t b2, int32_t o) { return b(o, b2, a, 0); }
inline uint32_t bne(uint32_t a, uint32_t b2, int32_t o) { return b(o, b2, a, 1); }
inline uint32_t blt(uint32_t a, uint32_t b2, int32_t o) { return b(o, b2, a, 4); }
inline uint32_t jal(uint32_t rd, int32_t o) { return j(o, rd); }
inline uint32_t jalr(uint32_t rd, uint32_t rs1, int32_t o) { return i(o, rs1, 0, rd, 0x67); }
inline uint32_t csrrw(uint32_t rd, uint32_t csr, uint32_t rs1) { return (csr << 20) | (rs1 << 15) | (1 << 12) | (rd << 7) | 0x73; }
inline uint32_t csrrs(uint32_t rd, uint32_t csr, uint32_t rs1) { return (csr << 20) | (rs1 << 15) | (2 << 12) | (rd << 7) | 0x73; }
inline uint32_t csrrc(uint32_t rd, uint32_t csr, uint32_t rs1) { return (csr << 20) | (rs1 << 15) | (3 << 12) | (rd << 7) | 0x73; }
inline uint32_t csrrwi(uint32_t rd, uint32_t csr, uint32_t z) { return (csr << 20) | (z << 15) | (5 << 12) | (rd << 7) | 0x73; }
inline uint32_t csrrsi(uint32_t rd, uint32_t csr, uint32_t z) { return (csr << 20) | (z << 15) | (6 << 12) | (rd << 7) | 0x73; }
constexpr uint32_t kEcall = 0x00000073, kEbreak = 0x00100073, kMret = 0x30200073, kNop = 0x00000013;

}  // namespace asmr
