"""b32emu's cycle model against the RTL.

Each program runs in the CPU's testbench (Tests/cpu/modules/tb_b32p4.v), with the bus
model, 128 lines in each L1 cache and the SDRAM line model at latency 7. It writes a
line per retired instruction: the cycle the instruction retired in, then its record.
b32emu runs the same program with --cycles and must write the same lines, and end with
`halted after C cycles`, as the testbench does. Its --io-ram makes the I/O region
RAM that starts at 0, as the bus model has it.

The programs are laid out as in Tests/cpu/iss_comparison.py, and the times in their
comments are cycles, as b32emu counts them with --cycles. Programs with devices are
left out, as are b32emu's own programs, whose times are in steps.
"""

import re
import subprocess
from pathlib import Path

import pytest

from b32asm.assembler import assemble
from b32sim.sim import ROM_BASE, ROM_SIZE, SDRAM_BASE

from ..cpu.iss_comparison import (
    BOOT_ROM,
    DEVICES_COMMENT,
    INTERRUPT_COMMENT,
    RESET_COMMENT,
    SDRAM_CODE_SIZE,
    SDRAM_COMMENT,
    compile_b32p4,
    interrupt_schedule,
)
from ..cpu.random_program import generate
from ..cpu.verilog import run_vvp
from .test_iss import B32EMU

TESTS = Path(__file__).parents[1]
PROGRAMS = [
    *sorted((TESTS / "cpu").glob("[aeic]*/*.asm")),
    *sorted((Path(__file__).parent / "cycles").glob("*.asm")),
]
LINES = 128
SDRAM_LATENCY = 7
MAX_CYCLES = 200_000
MAX_STEPS = 1_000_000


def words_hex(words: list[int], size: int = 0) -> str:
    return "".join(f"{w:08x}\n" for w in words + [0] * (size // 4 - len(words)))


def compare(source: str, name: str, work: Path) -> None:
    schedule = interrupt_schedule(source)
    reset = RESET_COMMENT.search(source)
    if schedule or SDRAM_COMMENT in source:
        rom = assemble(BOOT_ROM, ROM_BASE).words
        sdram = assemble(source, SDRAM_BASE, name).words
        assert len(sdram) * 4 <= SDRAM_CODE_SIZE, "the program is too long"
    else:
        rom, sdram = assemble(source, ROM_BASE, name).words, []
        assert len(rom) * 4 <= ROM_SIZE, "the program doesn't fit in the ROM"

    (work / "rom.hex").write_text(words_hex(rom, ROM_SIZE))
    plusargs: dict[str, object] = {
        "rom": work / "rom.hex",
        "trace": work / "rtl.trace",
        "sdram_log": work / "sdram.log",
        "max_cycles": MAX_CYCLES,
        "sdram_latency": SDRAM_LATENCY,
        "seed": 0,
    }
    (work / "rom.bin").write_bytes(b"".join(w.to_bytes(4, "little") for w in rom))
    cmd: list[str | Path] = [
        B32EMU,
        "--rom",
        work / "rom.bin",
        "--hardware",
        "--io-ram",
    ]
    cmd += ["--cycles", "--trace", work / "emu.trace", "--max-steps", str(MAX_STEPS)]
    if sdram:
        (work / "sdram.hex").write_text(words_hex(sdram))
        (work / "sdram.bin").write_bytes(
            b"".join(w.to_bytes(4, "little") for w in sdram)
        )
        plusargs["sdram"] = work / "sdram.hex"
        cmd += ["--sdram", work / "sdram.bin"]
    if schedule:
        (work / "interrupts.txt").write_text(
            "".join(f"{c} {n} {v}\n" for c, n, v in schedule)
        )
        plusargs["interrupts"] = work / "interrupts.txt"
        for n, c in INTERRUPT_COMMENT.findall(source):
            cmd += ["--interrupt", f"{n}@{c}"]
    if reset:
        plusargs["reset_at"] = reset[1]
        cmd += ["--reset-at", reset[1]]

    ending = run_vvp(compile_b32p4(LINES), **plusargs).strip().splitlines()[-1]
    halted = re.match(r"halted after \d+ cycles", ending)
    assert halted, f"the RTL: {ending}"
    result = subprocess.run(
        cmd, capture_output=True, text=True, timeout=60, check=False
    )
    assert (work / "emu.trace").is_file(), result.stderr
    rtl = (work / "rtl.trace").read_text().splitlines()
    emu = (work / "emu.trace").read_text().splitlines()
    assert emu == rtl
    assert result.stdout.strip().splitlines()[-1] == halted[0]


@pytest.mark.parametrize(
    "program",
    [p for p in PROGRAMS if not DEVICES_COMMENT.search(p.read_text())],
    ids=lambda p: f"{p.parent.name}/{p.stem}",
)
def test_program(program: Path, tmp_path: Path) -> None:
    compare(program.read_text(), str(program), tmp_path)


@pytest.mark.parametrize("seed", range(20))
def test_random_program(seed: int, tmp_path: Path) -> None:
    """From the ROM, without SDRAM, so the caches are left out."""
    source = generate(seed, regions=frozenset({"rom", "io", "cpu_io"}))
    compare(source, f"random {seed}", tmp_path)


@pytest.mark.parametrize("seed", range(20))
def test_random_program_with_interrupts(seed: int, tmp_path: Path) -> None:
    """From SDRAM, through the caches, with interrupts."""
    compare(generate(seed, interrupts=True), f"random {seed} with interrupts", tmp_path)
