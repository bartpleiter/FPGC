"""b32emu against b32sim, the reference model.

Each program runs on both. The retire traces must be the same byte for byte, and so
must the registers at the end, the error and the bytes sent to the UART. b32emu then
runs the program again without a trace, on its fast path, and must end the same way.

The programs are the CPU's and the devices' test programs, in strict and in hardware
mode, b32emu's own programs in programs/, and random programs.

Comments in a program set up its run, as in Tests/cpu/iss_comparison.py. b32sim has
no clock, so a time is counted in instructions retired: `at cycle C` means after
C // CYCLES_PER_STEP instructions, and `at step S` after S. At one step, a reset comes
first, then the interrupts, then the UART's input. The devices are the UART, the cycle
counter, the timer and the board, at devices 0 to 3, with the timer on interrupt 1
and the UART on 2.
"""

import ast
import re
import subprocess
from dataclasses import dataclass, field
from pathlib import Path

import pytest

from b32asm.assembler import assemble
from b32sim.devices import Board, CycleCounter, DeviceBridge, Timer, Uart
from b32sim.sim import (
    ROM_BASE,
    ROM_SIZE,
    SDRAM_BASE,
    Device,
    IllegalError,
    Machine,
    NullIo,
    SimError,
)
from fpgc.config import CONFIG

from ..cpu.iss_comparison import BOOT_ROM, SDRAM_COMMENT
from ..cpu.random_program import generate

TESTS = Path(__file__).parents[1]
B32EMU = CONFIG.c.emu_dir / "b32emu"
PROGRAMS = [
    *sorted((TESTS / "cpu").glob("[aeic]*/*.asm")),
    *sorted((TESTS / "io/programs").glob("*.asm")),
    *sorted((Path(__file__).parent / "programs").glob("*.asm")),
]
# b32emu has no SPI buses and no FSX
LEFT_OUT = {"spi_flash", "fsx_access"}

MAX_STEPS = 1_000_000
CYCLES_PER_STEP = 16  # a guess, good enough to put a time in the same place on both
TIME = r"at (?P<unit>cycle|step) (?P<n>\d+)"
INTERRUPT_COMMENT = re.compile(
    rf"^\s*; interrupt (?P<number>[1-6]) {TIME}", re.MULTILINE
)
RESET_COMMENT = re.compile(rf"^\s*; reset {TIME}", re.MULTILINE)
DEVICES_COMMENT = re.compile(r"^\s*; devices\s*$", re.MULTILINE)
UART_INPUT_COMMENT = re.compile(
    rf'^\s*; uart input (?P<text>".*") {TIME}', re.MULTILINE
)


def step(m: re.Match[str]) -> int:
    n = int(m["n"])
    return n // CYCLES_PER_STEP if m["unit"] == "cycle" else n


@dataclass
class Setup:
    """What the comments of a program ask for, with the times in steps."""

    interrupts: list[tuple[int, int]] = field(default_factory=list)  # (step, number)
    resets: list[int] = field(default_factory=list)
    devices: bool = False
    uart_input: list[tuple[int, bytes]] = field(default_factory=list)

    @staticmethod
    def of(source: str) -> "Setup":
        return Setup(
            sorted(
                (step(m), int(m["number"])) for m in INTERRUPT_COMMENT.finditer(source)
            ),
            sorted(step(m) for m in RESET_COMMENT.finditer(source)),
            DEVICES_COMMENT.search(source) is not None,
            [
                (step(m), ast.literal_eval(m["text"]).encode("latin-1"))
                for m in UART_INPUT_COMMENT.finditer(source)
            ],
        )


@dataclass
class Run:
    """How a run ended, as b32sim's command prints it."""

    stdout: str
    error: str  # the kind of error and its pc, if any
    trace: str
    uart: bytes


def images(source: str, name: str) -> tuple[bytes, bytes | None]:
    """The ROM and SDRAM images, laid out as in Tests/cpu/iss_comparison.py."""
    if SDRAM_COMMENT in source or INTERRUPT_COMMENT.search(source):
        rom = assemble(BOOT_ROM, ROM_BASE).to_bytes()
        return rom, assemble(source, SDRAM_BASE, name).to_bytes()
    rom = assemble(source, ROM_BASE, name).to_bytes()
    assert len(rom) <= ROM_SIZE, "the program doesn't fit in the ROM"
    return rom, None


def error_key(text: str) -> str:
    """The part of an error that must be the same: its kind and its pc, if any."""
    m = re.match(r"(?:error: )?(\w+)(: pc [0-9a-f]{8})?", text)
    return m[0].removeprefix("error: ") if m else text


def run_b32sim(rom: bytes, sdram: bytes | None, hardware: bool, setup: Setup) -> Run:
    uart = Uart()
    io: Device = NullIo()
    if setup.devices:
        timer = Timer()
        io = DeviceBridge([uart, CycleCounter(), timer, Board()], {1: timer, 2: uart})
    machine = Machine(strict=not hardware, io=io)
    machine.load(ROM_BASE, rom)
    if sdram is not None:
        machine.load(SDRAM_BASE, sdram)
    retired, error = [], ""
    try:
        for i in range(MAX_STEPS):
            if i in setup.resets:
                machine.reset()
                if sdram is not None:
                    machine.load(SDRAM_BASE, sdram)
            for at, number in setup.interrupts:
                if at == i:
                    machine.request_interrupt(number)
            for at, data in setup.uart_input:
                if at == i:
                    uart.incoming += data
            retired.append(machine.step())
            if machine.halted:
                break
        else:
            error = f"no HALT within {MAX_STEPS} steps"
    except (IllegalError, SimError) as e:
        error = f"{type(e).__name__}: {e}"
    lines = [
        "  ".join(f"r{n:<2} {machine.regs[n]:08x}" for n in range(i, i + 4))
        for i in range(0, 16, 4)
    ]
    lines.append(
        f"pc  {machine.pc:08x}  sp  {machine.sp:02x}  err {machine.err_status:03x}"
    )
    lines.append(f"{len(retired)} instructions retired")
    return Run(
        "".join(line + "\n" for line in lines),
        error_key(error) if error else "",
        "".join(f"{r}\n" for r in retired),
        bytes(uart.output),
    )


def run_b32emu(
    rom: bytes,
    sdram: bytes | None,
    hardware: bool,
    setup: Setup,
    work: Path,
    trace: bool,
) -> Run:
    (work / "rom.bin").write_bytes(rom)
    cmd: list[str | Path] = [
        B32EMU,
        "--rom",
        work / "rom.bin",
        "--max-steps",
        str(MAX_STEPS),
    ]
    if sdram is not None:
        (work / "sdram.bin").write_bytes(sdram)
        cmd += ["--sdram", work / "sdram.bin"]
    if hardware:
        cmd.append("--hardware")
    for at, number in setup.interrupts:
        cmd += ["--interrupt", f"{number}@{at}"]
    for at in setup.resets:
        cmd += ["--reset-at", str(at)]
    uart = work / "uart_output.bin"
    uart.unlink(missing_ok=True)
    if setup.devices:
        cmd += ["--devices", "--uart-output", uart]
    for k, (at, data) in enumerate(setup.uart_input):
        (work / f"uart_input_{k}.bin").write_bytes(data)
        cmd += ["--uart-input", f"{work / f'uart_input_{k}.bin'}@{at}"]
    trace_file = work / "emu.trace"
    trace_file.unlink(missing_ok=True)
    if trace:
        cmd += ["--trace", trace_file]
    result = subprocess.run(
        cmd, capture_output=True, text=True, timeout=60, check=False
    )
    assert result.returncode >= 0, f"b32emu crashed (signal {-result.returncode})"
    error = result.stderr.strip().partition("\n")[0]
    return Run(
        result.stdout,
        error_key(error) if error else "",
        trace_file.read_text() if trace else "",
        uart.read_bytes() if uart.is_file() else b"",
    )


def compare(source: str, name: str, hardware: bool, work: Path) -> None:
    rom, sdram = images(source, name)
    setup = Setup.of(source)
    want = run_b32sim(rom, sdram, hardware, setup)
    got = run_b32emu(rom, sdram, hardware, setup, work, trace=True)
    assert got.trace.splitlines() == want.trace.splitlines()
    assert (got.stdout, got.error, got.uart) == (want.stdout, want.error, want.uart)
    fast = run_b32emu(rom, sdram, hardware, setup, work, trace=False)
    assert (fast.stdout, fast.error, fast.uart) == (want.stdout, want.error, want.uart)


@pytest.mark.parametrize("hardware", [False, True], ids=["strict", "hardware"])
@pytest.mark.parametrize(
    "program",
    [p for p in PROGRAMS if p.stem not in LEFT_OUT],
    ids=lambda p: f"{p.parent.name}/{p.stem}",
)
def test_program(program: Path, hardware: bool, tmp_path: Path) -> None:
    compare(program.read_text(), str(program), hardware, tmp_path)


def test_random_program(random_seed: int, tmp_path: Path) -> None:
    compare(generate(random_seed), f"random {random_seed}", False, tmp_path)


@pytest.mark.parametrize("seed", range(20))
def test_random_program_with_interrupts(seed: int, tmp_path: Path) -> None:
    source = generate(seed, interrupts=True)
    compare(source, f"random {seed} with interrupts", False, tmp_path)
