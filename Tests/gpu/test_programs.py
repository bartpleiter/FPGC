"""The FSX's test programs, in the ISS with the model.

Each program runs as the boot ROM would start it, and must return to the boot ROM
without an illegal case. `fpgc gpu screenshot <program>` shows its picture.
"""

from pathlib import Path

import pytest

from b32asm.assembler import assemble
from b32sim.sim import ROM_BASE
from fpgc.gpu import run_program

PROGRAMS = sorted((Path(__file__).parent / "programs").glob("*.asm"))


def picture(path: Path) -> list[list[int]]:
    """The program's picture, as 0xRRGGBB colours."""
    binary = assemble(path.read_text(), 0, str(path)).to_bytes()
    m, fsx, _ = run_program(binary, max_steps=1_000_000)
    assert m.pc == ROM_BASE
    return fsx.rgb()


@pytest.mark.parametrize("path", PROGRAMS, ids=lambda p: p.stem)
def test_program(path: Path) -> None:
    picture(path)


def test_showcase() -> None:
    """A few pixels of the showcase, one per kind of thing it draws."""
    rgb = picture(Path(__file__).parent / "programs" / "showcase.asm")
    red, black, grey, light_grey, dark_blue = (
        0xE04040,
        0x000000,
        0x808080,
        0xC0C0C0,
        0x202040,
    )
    assert rgb[0][0] == red  # the ball at (-8, -8): its pixel (8, 8)
    assert rgb[0][7] == black  # its outline, pixel (15, 8)
    assert rgb[20][20] == grey  # the background scrolled by (4, 4): a frame's corner
    assert rgb[24][24] == dark_blue  # inside the frame: the backdrop
    assert rgb[224][80] == light_grey  # the window's bar
    assert rgb[224][152] == light_grey  # over the ball at (150, 216)
