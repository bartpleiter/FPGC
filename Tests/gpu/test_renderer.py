"""Tests of the FSX's renderer, fsx_renderer, against the model (Tools/b32sim/fsx.py):
random memories, scroll values and sprites, and the showcase program's picture, a line
at a time, compared byte for byte (tb_fsx_renderer.v). On a difference, the test writes
PNGs of the expected lines, the drawn lines and the difference.
"""

import random
from pathlib import Path

import pytest

from b32asm.assembler import assemble
from b32sim.fsx import (
    BG_PALETTES,
    BG_TILES,
    HEIGHT,
    PALETTES,
    PATTERNS,
    SPRITES,
    WIDTH,
    WINDOW_PALETTES,
    WINDOW_TILES,
    Fsx,
    png,
)
from fpgc.gpu import run_program

from ..common.verilog import compile_tb, run_vvp
from .verilog import GPU

FOLDER = Path(__file__).parent
LINE_CYCLES = 6400  # the cycles of two output lines: the time a line may take


def render(fsx: Fsx, name: str, lines: list[int] | None = None) -> list[int]:
    """Draw `lines` (all by default) with the renderer, and compare each with the
    model. Returns the cycles of each line."""
    __tracebackhide__ = True
    lines = list(range(HEIGHT)) if lines is None else lines
    out_dir = GPU.build_dir / "modules" / "fsx_renderer" / name
    vvp = compile_tb(
        FOLDER / "tb_fsx_renderer.v",
        GPU.rtl_files,
        GPU.build_dir / "modules" / "fsx_renderer" / "tb.vvp",
        include_dirs=GPU.include_dirs,
    )
    m = fsx.memories
    files = {
        "patterns": (m[PATTERNS], 4),
        "palettes": ([p >> 8 for p in m[PALETTES]], 6),
        "bg_tiles": (m[BG_TILES], 2),
        "bg_palettes": (m[BG_PALETTES], 1),
        "window_tiles": (m[WINDOW_TILES], 2),
        "window_palettes": (m[WINDOW_PALETTES], 1),
        "sprites": (m[SPRITES], 7),
    }
    plusargs: dict[str, object] = {}
    out_dir.mkdir(parents=True, exist_ok=True)
    for file, (entries, digits) in files.items():
        path = out_dir / f"{file}.hex"
        path.write_text("".join(f"{e:0{digits}x}\n" for e in entries))
        plusargs[file] = path
    plusargs |= {
        "scroll_x": fsx.scroll_x,
        "scroll_y": fsx.scroll_y,
        "layers": fsx.layers & 7,
        "tables": fsx.layers >> 4 & 7,
        "backdrop": fsx.backdrop,
        "lines": out_dir / "lines.txt",
        "out": out_dir / "out.txt",
    }
    (out_dir / "lines.txt").write_text("".join(f"{y}\n" for y in lines))
    run_vvp(vvp, **plusargs)

    drawn, cycles = [], []
    for text in (out_dir / "out.txt").read_text().splitlines():
        pixels, count = text.split()
        drawn.append(list(bytes.fromhex(pixels)))
        cycles.append(int(count))
    assert len(drawn) == len(lines), "the testbench didn't draw every line"
    expected = [fsx.line(y) for y in lines]
    if drawn != expected:
        _save_images(out_dir, expected, drawn)
        y, want, got = next(
            (y, w, g) for y, w, g in zip(lines, expected, drawn, strict=True) if w != g
        )
        x = next(x for x in range(WIDTH) if want[x] != got[x])
        raise AssertionError(
            f"line {y}, from x = {x}: expected {want[x : x + 8]}, got {got[x : x + 8]}"
            f" (images in {out_dir})"
        )
    return cycles


def _save_images(
    out_dir: Path, expected: list[list[int]], drawn: list[list[int]]
) -> None:
    """The expected and drawn lines in made-up colours (one per index), and the
    difference in white."""

    def colour(i: int) -> int:
        return (i * 0x9E3779B1 >> 8) & 0xFFFFFF

    (out_dir / "expected.png").write_bytes(
        png([[colour(i) for i in line] for line in expected], 2)
    )
    (out_dir / "drawn.png").write_bytes(
        png([[colour(i) for i in line] for line in drawn], 2)
    )
    difference = [
        [0xFFFFFF if w != g else 0 for w, g in zip(want, got, strict=True)]
        for want, got in zip(expected, drawn, strict=True)
    ]
    (out_dir / "difference.png").write_bytes(png(difference, 2))


def random_fsx(rng: random.Random, layers: int, crowded: bool) -> Fsx:
    """Random memories and settings. Tile 0 is transparent in both tables, and the
    window is mostly tile 0, so the layers under it show. Crowded puts all sprites in
    the top left, where many overlap; else they're anywhere, partly off the screen."""
    f = Fsx()
    for slot in (PATTERNS, PALETTES, BG_TILES, BG_PALETTES):
        for i in range(len(f.memories[slot])):
            f.set(slot, i, rng.getrandbits(32))
    for i in [*range(8), *range(2048, 2056)]:
        f.set(PATTERNS, i, 0)
    for i in range(2048):
        f.set(WINDOW_TILES, i, rng.choice([0] * 9 + [rng.getrandbits(8)]))
        f.set(WINDOW_PALETTES, i, rng.getrandbits(4))
    for n in range(64):
        if crowded:
            x, y = rng.randrange(-20, 100), rng.randrange(-20, 40)
        else:
            x, y = rng.randrange(-20, 330), rng.randrange(-20, 250)
        f.set(SPRITES, 2 * n, (y & 0x3FF) << 16 | (x & 0x3FF))
        f.set(SPRITES, 2 * n + 1, rng.getrandbits(16))
    f.write(Fsx.SCROLL_X, rng.getrandbits(9))
    f.write(Fsx.SCROLL_Y, rng.getrandbits(9))
    f.write(Fsx.BACKDROP, rng.getrandbits(8))
    f.write(Fsx.LAYERS, layers)
    return f


@pytest.mark.parametrize(
    ("seed", "layers"),
    [(0, 0x07), (1, 0x77), (2, 0x33), (3, 0x56), (4, 0x15), (5, 0x00), (6, 0x02)],
)
def test_random(seed: int, layers: int) -> None:
    rng = random.Random(seed)
    render(random_fsx(rng, layers, crowded=False), f"random_{seed}")


@pytest.mark.parametrize("seed", range(3))
def test_crowded(seed: int) -> None:
    rng = random.Random(100 + seed)
    render(random_fsx(rng, 0x07, crowded=True), f"crowded_{seed}", list(range(48)))


def test_showcase() -> None:
    """The showcase program's picture, from the ISS's memories."""
    path = FOLDER / "programs" / "showcase.asm"
    _, fsx, _ = run_program(assemble(path.read_text()).to_bytes(), 1_000_000)
    render(fsx, "showcase")


def test_slowest_line() -> None:
    """All 64 sprites 16 x 16 on one line, with every layer on: the slowest line, well
    within the time it has."""
    rng = random.Random(7)
    f = random_fsx(rng, 0x07, crowded=False)
    for n in range(64):
        f.set(SPRITES, 2 * n, 100 << 16 | rng.randrange(-15, 320) & 0x3FF)
        f.set(SPRITES, 2 * n + 1, 0x8000 | rng.getrandbits(15))
    cycles = render(f, "slowest", [100, 108, 115])
    assert max(cycles) < LINE_CYCLES // 2, cycles
