"""C compiler for B32P4."""

from pathlib import Path

import click

from fpgc.common import run
from fpgc.config import CONFIG

cfg = CONFIG.c


@click.group()
def c() -> None:
    """C compiler for B32P4."""


def _build_tools() -> None:
    """Build cproc and QBE if their binaries are missing."""
    if not cfg.cproc_bin.is_file():
        run("make", "-C", cfg.cproc_dir)
    if not cfg.qbe_bin.is_file():
        run("make", "-C", cfg.qbe_dir)


@c.command()
@click.argument("source", type=click.Path(exists=True, dir_okay=False, path_type=Path))
@click.option(
    "--base",
    default="0x04000000",
    show_default=True,
    help="Address of the first word, 0x04000000 for ROM.",
)
@click.option(
    "-o",
    "output",
    type=click.Path(dir_okay=False, path_type=Path),
    help="Binary to write; default is build/c/programs/<name>.bin.",
)
def build(source: Path, base: str, output: Path | None) -> None:
    """Compile a C file into a little-endian binary image."""
    _build_tools()
    work = cfg.build_dir / source.stem
    work.mkdir(parents=True, exist_ok=True)

    preprocessed = work / "source.i"
    ir = work / "source.qbe"
    asm = work / "program.asm"
    out = output or work / f"{source.stem}.bin"

    run("cpp", "-P", source, log=preprocessed)
    run(cfg.cproc_bin, "-t", cfg.target, "-o", ir, preprocessed)
    run(cfg.qbe_bin, "-t", cfg.target, "-o", asm.with_suffix(".s"), ir)
    asm.write_text(cfg.crt0.read_text() + asm.with_suffix(".s").read_text())
    run("b32asm", asm, out, "--base", base)


@c.command()
@click.option(
    "-k", "pattern", default="", help="Only run tests matching this pytest pattern."
)
def test(pattern: str) -> None:
    """Run the C compiler tests."""
    run("pytest", cfg.tests_dir, "-k", pattern)
