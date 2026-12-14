"""The C toolchain: building it, running C programs, and storing gcc's output for tests."""

import os
import re
import subprocess
import tempfile
from dataclasses import dataclass
from pathlib import Path

import click

from b32sim.sim import ROM_BASE
from fpgc.common import run
from fpgc.config import CONFIG
from fpgc.gpu import run_program

cfg = CONFIG.c
B32CC = cfg.toolchain_dir / "b32cc/b32cc"
LIBC = cfg.toolchain_dir / "libc"

# b32emu starts at the boot ROM's address; this ROM only jumps to the program at 0
ROM_SOURCE = "    jump 0\n"
# b32emu fills the memory with this byte first, so that a read of memory the program
# never wrote doesn't find zeros by luck, as the SDRAM wouldn't give them either
MEMORY_FILL = "0xA5"

# gcc -m32 gives the expected output of a test program. The flags make float and
# double IEEE single and double in every step, as libc's soft float computes them.
GCC = ["gcc", "-m32", "-msse2", "-U__SSE2__", "-mfpmath=sse", "-std=c99", "-O0", "-w"]
GCC_PREPROCESS = ["gcc", "-E", "-P", "-nostdinc", "-std=c99"]
# The time zone and locale of the native run, as libc has them
GCC_RUN_ENV = {"TZ": "UTC", "LC_ALL": "C"}


# A test whose first line is `// error: TEXT` must fail to build, with TEXT in the error
ERROR_TEST = "// error: "


class BuildError(Exception):
    """A tool refused the program; the message is the tool's errors."""


@dataclass
class Result:
    output: bytes
    status: int
    error: str  # b32emu's error, empty if the program ended normally


@click.group()
def c() -> None:
    """The C toolchain: building it, and running C programs."""


def build_tools() -> None:
    """Build the C tools, libc and b32emu. make rebuilds only what changed."""
    run("make", "-s", "-C", cfg.toolchain_dir)
    run("make", "-s", "-C", cfg.emu_dir)


def tool(*cmd: str | Path) -> None:
    """Run one step of a build; raise BuildError with the tool's errors if it fails."""
    result = subprocess.run(
        [str(part) for part in cmd], capture_output=True, text=True, check=False
    )
    if result.returncode != 0:
        raise BuildError(result.stderr.strip() or result.stdout.strip())


def compile_program(sources: list[Path], out_dir: Path) -> Path:
    """Compile C files one by one and link them with libc, for address 0.
    Returns the image, out_dir/program.bin."""
    out_dir.mkdir(parents=True, exist_ok=True)
    tools = cfg.toolchain_dir
    objects = []
    for source in sources:
        asm, obj = out_dir / f"{source.stem}.asm", out_dir / f"{source.stem}.o"
        tool(B32CC, "-I", LIBC / "include", source, "-o", asm)
        tool(tools / "b32as/b32as", "-c", asm, obj)
        objects.append(obj)
    image = out_dir / "program.bin"
    tool(
        tools / "b32ld/b32ld",
        "--gc-sections",
        "-o",
        image,
        LIBC / "build/crt0.o",
        *objects,
        LIBC / "build/libc.a",
        LIBC / "build/librt.a",
    )
    return image


def run_on_emu(image: Path, max_steps: int) -> Result:
    """Run an image on b32emu until it returns to the boot ROM. The ROM and the
    UART's output are written next to the image."""
    rom_asm, rom = image.with_name("rom.asm"), image.with_name("rom.bin")
    rom_asm.write_text(ROM_SOURCE)
    tool(cfg.toolchain_dir / "b32as/b32as", rom_asm, rom)
    uart = image.with_suffix(".uart")
    uart.unlink(missing_ok=True)
    result = subprocess.run(
        [
            cfg.emu_dir / "b32emu",
            "--rom",
            rom,
            "--sdram",
            image,
            "--devices",
            "--boot-rom-ends",
            "--fill",
            MEMORY_FILL,
            "--uart-output",
            uart,
            "--max-steps",
            str(max_steps),
        ],
        capture_output=True,
        text=True,
        check=False,  # an error is b32emu's report, read below
    )
    r1 = re.search(r"r1\s+([0-9a-f]{8})", result.stdout)
    if r1 is None:
        raise click.ClickException(f"b32emu failed: {result.stderr.strip()}")
    output = uart.read_bytes() if uart.is_file() else b""
    return Result(output, int(r1[1], 16), result.stderr.strip())


def gcc_output(sources: list[Path]) -> bytes:
    """A test program's expected output by gcc -m32: a line `status N`, with the low
    8 bits of main's return value, followed by what it wrote to stdout."""
    with tempfile.TemporaryDirectory() as tmp:
        native = Path(tmp) / "native"
        compiled = subprocess.run(
            [*GCC, *map(str, sources), "-o", str(native), "-lm"],
            capture_output=True,
            text=True,
            check=False,
        )
        if compiled.returncode != 0:
            raise BuildError(f"gcc: {compiled.stderr.strip()}")
        result = subprocess.run(
            [native],
            capture_output=True,
            stdin=subprocess.DEVNULL,
            cwd=tmp,  # a program that writes a file writes it here
            env={**os.environ, **GCC_RUN_ENV},
            timeout=60,
            check=False,
        )
    if result.returncode < 0:
        raise BuildError(f"the native program stopped with signal {-result.returncode}")
    return f"status {result.returncode & 0xFF}\n".encode() + result.stdout


def gcc_preprocessed(source: Path) -> bytes:
    """gcc -E's output for a preprocessor test, without the #pragma lines. gcc runs in
    the test's folder, so that __FILE__ is the file's name only."""
    result = subprocess.run(
        [*GCC_PREPROCESS, source.name],
        capture_output=True,
        cwd=source.parent,
        check=False,
    )
    if result.returncode != 0:
        raise BuildError(f"gcc -E: {result.stderr.decode(errors='replace').strip()}")
    return re.sub(rb"(?m)^[ \t]*#[ \t]*pragma\b.*$", b"", result.stdout)


@c.command()
def build() -> None:
    """Build the C tools, libc and b32emu."""
    build_tools()


@c.command(name="run")
@click.argument("source", type=click.Path(exists=True, dir_okay=False, path_type=Path))
@click.option(
    "--iss", is_flag=True, help="Run in b32sim, with all devices, not b32emu."
)
@click.option("--max-steps", default=100_000_000, show_default=True)
def run_c(source: Path, iss: bool, max_steps: int) -> None:
    """Compile SOURCE with libc and run it until it returns to the boot ROM."""
    build_tools()
    try:
        image = compile_program([source], cfg.build_dir / source.stem)
    except BuildError as e:
        raise click.ClickException(str(e)) from e
    if iss:
        machine, _, uart = run_program(image.read_bytes(), max_steps)
        result = Result(bytes(uart.output), machine.regs[1], "")
        if not machine.halted and machine.pc != ROM_BASE:
            result.error = f"no return to the boot ROM within {max_steps} instructions"
    else:
        result = run_on_emu(image, max_steps)
    click.echo(result.output.decode(errors="replace"), nl=False)
    if result.output and not result.output.endswith(b"\n"):
        click.echo()
    if result.error:
        raise click.ClickException(result.error)
    click.echo(f"status {result.status}")


@c.command()
@click.argument(
    "tests", nargs=-1, required=True, type=click.Path(exists=True, path_type=Path)
)
@click.option(
    "-E",
    "preprocess",
    is_flag=True,
    help="The tests are preprocessor tests: store gcc -E's output.",
)
def expect(tests: tuple[Path, ...], preprocess: bool) -> None:
    """Store gcc's output of test programs as their expected output, in NAME.expected
    next to each. A test is a C file, or a folder of C files that form one program.
    Needs gcc's 32-bit support (gcc-multilib)."""
    for test in tests:
        sources = sorted(test.glob("*.c")) if test.is_dir() else [test]
        if sources[0].read_text(errors="replace").startswith(ERROR_TEST):
            click.echo(f"{test}: an error test, it has no expected output")
            continue
        try:
            text = gcc_preprocessed(test) if preprocess else gcc_output(sources)
        except BuildError as e:
            raise click.ClickException(f"{test}: {e}") from e
        test.with_suffix(".expected").write_bytes(text)
        click.echo(f"{test.with_suffix('.expected')}")
