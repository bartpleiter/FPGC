"""b32as against b32asm, which it is to replace.

Every assembly file of the repository, and the edge cases in assembler/, is assembled
by both, at address 0 and at the boot ROM's address. The images must be the same byte
for byte, or both must refuse the file. The same must hold when b32as writes an object
and b32ld links it alone, and when the file is cut into parts at its labels, each part
assembled on its own and all of them linked in order.
"""

import re
import subprocess
from pathlib import Path

import pytest

from b32asm.assembler import AsmError, assemble
from fpgc.config import CONFIG

REPO = Path(__file__).parents[2]
B32AS = CONFIG.c.toolchain_dir / "b32as/b32as"
B32LD = CONFIG.c.toolchain_dir / "b32ld/b32ld"
FOLDERS = ["Software", "Tests", "Toolchain"]
# The linker's cases have sections, which b32asm doesn't know
LINKER_CASES = Path(__file__).parent / "linker"
FILES = sorted(
    f
    for folder in FOLDERS
    for f in (REPO / folder).rglob("*.asm")
    if f.parent != LINKER_CASES
)
BASES = [0, 0x04000000]
PARTS = 3

LABEL = re.compile(r"^\s*([A-Za-z_]\w*):\s*(;.*)?$")
EQU = re.compile(r"^\s*\.equ\s")


def b32asm(source: str, base: int, name: str) -> bytes | None:
    try:
        return assemble(source, base, name).to_bytes()
    except AsmError:
        return None


def call(*cmd: str | Path) -> bool:
    result = subprocess.run(cmd, capture_output=True, text=True, check=False)
    assert result.returncode == 0 or result.stderr, "an error without a message"
    return result.returncode == 0


def base_option(base: int) -> list[str]:
    return ["--base", hex(base)] if base else []


def b32as(path: Path, base: int, out: Path) -> bytes | None:
    if not call(B32AS, path, out, *base_option(base)):
        return None
    return out.read_bytes()


def linked(parts: list[Path], base: int, out: Path) -> bytes | None:
    """b32as -c on each part, then b32ld on the objects in order. The objects go
    next to `out`."""
    objects = [out.with_name(f"{out.stem}_{i}.o") for i in range(len(parts))]
    for part, obj in zip(parts, objects):
        if not call(B32AS, "-c", part, obj):
            return None
    if not call(B32LD, *base_option(base), "-o", out, *objects):
        return None
    return out.read_bytes()


def split(source: str, n: int) -> list[str]:
    """Cut a program into n parts before label lines. Every label becomes global, and
    every part gets the .equ lines."""
    lines = source.splitlines()
    labels = [i for i, line in enumerate(lines) if LABEL.match(line)]
    equs = [line for line in lines if EQU.match(line)]
    cuts = sorted(
        {min(labels, key=lambda i: abs(i - k * len(lines) // n)) for k in range(1, n)}
        - {0}
    )
    parts, start = [], 0
    for cut in [*cuts, len(lines)]:
        body = [line for line in lines[start:cut] if not EQU.match(line)]
        names = [m[1] for line in body if (m := LABEL.match(line))]
        parts.append("\n".join([*equs, *(f".global {x}" for x in names), *body]) + "\n")
        start = cut
    return parts


@pytest.mark.parametrize("base", BASES, ids=hex)
@pytest.mark.parametrize("path", FILES, ids=lambda f: str(f.relative_to(REPO)))
def test_same_image(path: Path, base: int, tmp_path: Path) -> None:
    source = path.read_text(errors="replace")
    want = b32asm(source, base, path.name)
    assert b32as(path, base, tmp_path / "out.bin") == want
    assert linked([path], base, tmp_path / "linked.bin") == want
    if want is not None and LABEL.search(source):
        parts = []
        for i, text in enumerate(split(source, PARTS)):
            parts.append(tmp_path / f"part{i}.asm")
            parts[-1].write_text(text)
        assert linked(parts, base, tmp_path / "parts.bin") == want
