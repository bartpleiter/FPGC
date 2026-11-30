"""GPU (FSX) tests and tools."""

from pathlib import Path

import click

from b32asm.assembler import AsmError, assemble
from b32sim.devices import (
    Board,
    CycleCounter,
    DeviceBridge,
    Timer,
    Uart,
    interrupts,
    spi_buses,
)
from b32sim.fsx import Fsx
from b32sim.sim import ROM_BASE, IllegalError, Machine, SimError
from fpgc.common import lint_rtl, run
from fpgc.config import CONFIG

cfg = CONFIG.gpu


@click.group()
def gpu() -> None:
    """GPU (FSX) tests and tools."""


@gpu.command()
@click.option(
    "-k", "pattern", default="", help="Only run tests matching this pytest pattern."
)
def test(pattern: str) -> None:
    """Run the GPU tests, the model's included."""
    run("pytest", cfg.tests_dir, "Tools/b32sim/tests/test_fsx.py", "-k", pattern)


@gpu.command()
def lint() -> None:
    """Lint the FSX's RTL with Verilator."""
    lint_rtl([*cfg.rtl_files, cfg.ddr_model])


@gpu.command()
@click.argument("module")
def wave(module: str) -> None:
    """Run the demo of MODULE and show it in GTKWave with its preset."""
    presets = list(cfg.tests_dir.rglob(f"{module}.gtkw"))
    if not presets:
        raise click.UsageError(f"there is no {module}.gtkw in {cfg.tests_dir}")
    # The demo test writes the waveform. A failing run still has one, so go on.
    run("pytest", cfg.tests_dir, "-k", f"demo and {module}", "-q", check=False)
    run(
        "gtkwave",
        "-r",
        cfg.gtkwave_rc,
        "-a",
        presets[0],
        cfg.wave_dir / f"{module}.vcd",
    )


def run_program(program: bytes, max_steps: int) -> tuple[Machine, Fsx, Uart]:
    """Run a program in the ISS with the FPGC's devices and the FSX, from SDRAM as the
    boot ROM starts it, until it halts, returns to the boot ROM, or has run
    `max_steps` instructions. Illegal cases stop it with an IllegalError."""
    timer, uart, buses, fsx = Timer(), Uart(), spi_buses(), Fsx()
    bridge = DeviceBridge(
        [uart, CycleCounter(), timer, Board(), *buses, fsx],
        interrupts=interrupts(timer, uart, buses, fsx),
    )
    m = Machine(io=bridge, gpu=fsx)
    m.load(0, program)
    m.pc = 0
    for _ in range(max_steps):
        m.step()
        if m.halted or m.pc == ROM_BASE:
            break
    return m, fsx, uart


@gpu.command()
@click.argument("program", type=click.Path(exists=True, dir_okay=False, path_type=Path))
@click.option(
    "-o",
    "--output",
    type=click.Path(dir_okay=False, path_type=Path),
    help="The PNG to write. [default: build/gpu/screenshots/PROGRAM.png]",
)
@click.option(
    "--scale",
    default=2,
    show_default=True,
    help="Pixels per FSX pixel in each direction: 2 is the monitor's 640 x 480.",
)
@click.option(
    "--max-steps",
    default=5_000_000,
    show_default=True,
    help="Take the picture after this many instructions, if the program still runs.",
)
def screenshot(program: Path, output: Path | None, scale: int, max_steps: int) -> None:
    """Run PROGRAM in the ISS and save the FSX's picture as a PNG.

    The program is assembled for address 0 and runs as the boot ROM would start it,
    until it halts or jumps back to the boot ROM. The picture is drawn with the FSX's
    registers as the program left them. What the program sends to the UART is printed.
    """
    try:
        binary = assemble(program.read_text(), 0, str(program)).to_bytes()
    except AsmError as e:
        raise click.ClickException(str(e)) from e
    try:
        m, fsx, uart = run_program(binary, max_steps)
    except (IllegalError, SimError) as e:
        raise click.ClickException(f"{type(e).__name__}: {e}") from e
    if uart.output:
        click.echo(uart.output.decode(errors="replace"), nl=False)
    output = output or cfg.screenshot_dir / f"{program.stem}.png"
    fsx.save_png(output, scale)
    state = (
        "halted" if m.halted else "returned" if m.pc == ROM_BASE else "still running"
    )
    click.echo(f"{output} ({state})")
