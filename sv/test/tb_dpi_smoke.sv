// -----------------------------------------------------------------------------
// tb_dpi_smoke.sv - drives the golden model purely from SystemVerilog via DPI-C
//
// Loads an ELF through the DPI bridge, single-steps the model from SV, prints
// a disassembled trace of the first instructions and checks the program's
// self-test result. This is the same call sequence the UVM scoreboard in
// riscv-uvm-pipeline uses on every retired instruction.
// -----------------------------------------------------------------------------
module tb_dpi_smoke;
  import rvgm_dpi_pkg::*;

  initial begin
    string       elf;
    chandle      m;
    int unsigned entry, tohost, pc, insn, npc, cause, rd, rdv, ma, rm, wm, mr, mw;
    bit          trap;
    longint      n = 0;
    int          result = -1;

    if (!$value$plusargs("elf=%s", elf)) $fatal(1, "usage: +elf=<program>");
    m = rvgm_new(0);
    if (rvgm_load_elf(m, elf, entry, tohost) != 0) $fatal(1, "cannot load %s", elf);
    rvgm_reset(m, entry);

    while (n < 1_000_000 && result < 0) begin
      rvgm_step(m, pc, insn, npc, trap, cause, rd, rdv, ma, rm, wm, mr, mw);
      n++;
      if (n <= 12)
        $display("  %08h  %08h  %-28s%s", pc, insn, rvgm_disasm(insn, pc),
                 rd != 0 ? $sformatf(" x%0d <= %08h", rd, rdv) : "");
      if (wm != 0 && ma == (tohost & ~32'h3) && rvgm_mem_read(m, tohost) != 0)
        result = rvgm_mem_read(m, tohost);
    end
    $display("%s: %0d instructions via DPI, tohost = %0d -> %s", elf, n, result,
             result == 1 ? "PASS" : "FAIL");
    rvgm_free(m);
    if (result != 1) $fatal(1, "program failed");
    $finish;
  end
endmodule
