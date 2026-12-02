# Convenience targets (the real build is CMake)
BUILD ?= build

.PHONY: all test riscv-tests dpi-smoke clean
all:
	cmake -S . -B $(BUILD) -DCMAKE_BUILD_TYPE=Release
	cmake --build $(BUILD) -j

test: all
	ctest --test-dir $(BUILD) --output-on-failure

# Official rv32ui + rv32mi suites, executed by the model (self-checking via tohost)
riscv-tests: all
	./scripts/build_riscv_tests.sh $(BUILD)/riscv-tests
	@pass=0; fail=0; for t in $(BUILD)/riscv-tests/rv32*; do \
	  if ./$(BUILD)/rvgm-run $$t; then pass=$$((pass+1)); else fail=$$((fail+1)); fi; \
	done; echo "riscv-tests on rvgm: $$pass passed, $$fail failed"; test $$fail -eq 0

clean:
	rm -rf $(BUILD)

# Pure-SystemVerilog DPI smoke test (Verilator): model driven entirely from SV
dpi-smoke: riscv-tests
	verilator --binary -Wno-fatal --top-module tb_dpi_smoke -Mdir $(BUILD)/dpi \
	  -CFLAGS "-I$(abspath include) -std=c++17" \
	  sv/rvgm_dpi_pkg.sv sv/test/tb_dpi_smoke.sv \
	  $(abspath src/rv32i_model.cc src/disasm.cc src/elf_loader.cc dpi/rvgm_dpi.cc) -o tb > /dev/null
	./$(BUILD)/dpi/tb +elf=$(BUILD)/riscv-tests/rv32ui-p-jalr
