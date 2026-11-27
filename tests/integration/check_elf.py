#!/usr/bin/env python3
"""Check the Cortex-M4 application image against an explicit board contract."""
import argparse
import re
import struct
import subprocess
import tempfile
from pathlib import Path


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("elf", type=Path)
    parser.add_argument("--origin", type=lambda value: int(value, 0), required=True)
    parser.add_argument("--flash-size", type=lambda value: int(value, 0), required=True)
    parser.add_argument("--serial", action="store_true")
    parser.add_argument("--tools", default="arm-none-eabi-")
    args = parser.parse_args()

    def run(tool, *flags):
        return subprocess.check_output([args.tools + tool, *flags, args.elf], text=True)

    for line in run("readelf", "-lW").splitlines():
        fields = line.split()
        if not fields or fields[0] != "LOAD":
            continue
        virtual, physical, file_size, memory_size = (int(value, 16) for value in fields[2:6])
        if file_size:
            assert args.origin <= physical < physical + file_size <= args.origin + args.flash_size
        if virtual >= 0x20000000:
            assert virtual + memory_size <= 0x20020000 - 2048, "MSP stack overlaps static SRAM"

    sections = run("objdump", "-h")
    vector = re.search(r"\s\.isr_vector\s+([0-9a-f]+)\s+([0-9a-f]+)", sections)
    assert vector and int(vector[2], 16) == args.origin, "unexpected vector section"
    assert "VFP registers" in run("readelf", "-A"), "hard-float ABI required"
    with tempfile.TemporaryDirectory() as directory:
        payload = Path(directory) / "vectors"
        subprocess.run([args.tools + "objcopy", "--dump-section",
                        f".isr_vector={payload}", args.elf, Path(directory) / "copy.elf"],
                       check=True)
        data = payload.read_bytes()
    vectors = struct.unpack(f"<{len(data) // 4}I", data)
    assert vectors[0] == 0x20020000, "initial MSP must be top of SRAM"
    symbols = {parts[2]: int(parts[0], 16)
               for line in run("nm", "--defined-only").splitlines()
               if len(parts := line.split()) == 3}
    expected = {1: "Reset_Handler", 11: "SVC_Handler", 14: "PendSV_Handler",
                15: "SysTick_Handler", 16 + 29: "TIM3_IRQHandler"}
    if args.serial:
        assert 0x20000000 <= symbols["tx_buffer"] < 0x20020000, "TX buffer outside DMA SRAM"
        expected.update({16 + 37: "USART1_IRQHandler", 16 + 68: "DMA2_Stream5_IRQHandler",
                         16 + 70: "DMA2_Stream7_IRQHandler"})
    for index, name in expected.items():
        address = vectors[index]
        assert address & 1 and args.origin < address < args.origin + args.flash_size, name
        assert address == symbols[name] | 1, name
        assert symbols[name] != symbols["Default_Handler"], name
    for name in ("main_B300", "Task_Gateway_Init", "WriteBootRequestFlag"):
        assert name not in symbols, name
    print(f"ELF vectors and hard-float ABI verified at {args.origin:#010x}")


if __name__ == "__main__":
    main()
