"""b32ld's own cases, in linker/. A NAME_flat.asm file lays out by hand what the
linker must make of NAME.asm, and b32asm assembles it into the expected image."""

import subprocess
from pathlib import Path

import pytest

from b32asm.assembler import assemble

from .test_b32as import B32AS, B32LD

CASES = Path(__file__).parent / "linker"
B32AR = B32AS.parents[1] / "b32ar/b32ar"


def flat(name: str) -> bytes:
    path = CASES / f"{name}_flat.asm"
    return assemble(path.read_text(), 0, path.name).to_bytes()


def objects(names: list[str], work: Path) -> list[Path]:
    out = []
    for name in names:
        out.append(work / f"{name}.o")
        tool(B32AS, "-c", CASES / f"{name}.asm", out[-1])
    return out


def tool(*cmd: str | Path) -> None:
    subprocess.run(cmd, capture_output=True, text=True, check=True)


def link(*args: str | Path) -> subprocess.CompletedProcess[str]:
    return subprocess.run([B32LD, *args], capture_output=True, text=True, check=False)


@pytest.mark.parametrize("name", ["sections", "addend"])
def test_one_file(name: str, tmp_path: Path) -> None:
    """Assembled alone, and with -c and b32ld."""
    tool(B32AS, CASES / f"{name}.asm", tmp_path / "alone.bin")
    assert (tmp_path / "alone.bin").read_bytes() == flat(name)
    assert (
        link("-o", tmp_path / "linked.bin", *objects([name], tmp_path)).returncode == 0
    )
    assert (tmp_path / "linked.bin").read_bytes() == flat(name)


def test_linker_symbols(tmp_path: Path) -> None:
    """__bss_start, __bss_end and __end, which only the linker knows."""
    assert (
        link("-o", tmp_path / "out.bin", *objects(["syms"], tmp_path)).returncode == 0
    )
    assert (tmp_path / "out.bin").read_bytes() == flat("syms")


def test_two_objects(tmp_path: Path) -> None:
    result = link("-o", tmp_path / "out.bin", *objects(["two_a", "two_b"], tmp_path))
    assert result.returncode == 0
    assert (tmp_path / "out.bin").read_bytes() == flat("two")


def test_gc_sections(tmp_path: Path) -> None:
    result = link(
        "--gc-sections", "-o", tmp_path / "out.bin", *objects(["gc"], tmp_path)
    )
    assert result.returncode == 0
    assert (tmp_path / "out.bin").read_bytes() == flat("gc")


def test_archive(tmp_path: Path) -> None:
    """Members come in when needed, in the order the linker needs them."""
    main, *members = objects(["arch_main", "arch_g", "arch_h", "arch_f"], tmp_path)
    tool(B32AR, "rcs", tmp_path / "lib.a", *members)
    assert link("-o", tmp_path / "out.bin", main, tmp_path / "lib.a").returncode == 0
    assert (tmp_path / "out.bin").read_bytes() == flat("arch")


def test_multiple_definition(tmp_path: Path) -> None:
    result = link("-o", tmp_path / "out.bin", *objects(["dup_a", "dup_b"], tmp_path))
    assert result.returncode != 0
    assert "multiple definition of X" in result.stderr


def test_undefined(tmp_path: Path) -> None:
    result = link("-o", tmp_path / "out.bin", *objects(["undef"], tmp_path))
    assert result.returncode != 0
    assert "undefined Missing" in result.stderr


def test_constant_too_big(tmp_path: Path) -> None:
    result = link("-o", tmp_path / "out.bin", *objects(["abs16_big"], tmp_path))
    assert result.returncode != 0
    assert "Big" in result.stderr
