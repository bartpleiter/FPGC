"""The FSX's test pattern (programs/test_pattern.asm), in the ISS with the model, and
the scroll demo of Software/programs, which draws the same picture.

The programs draw their picture, print a line, and then wait for frame interrupts,
which the ISS doesn't reach in time: the picture is taken while they wait. The frame
tests and the board test use the test pattern too.
"""

from pathlib import Path

from b32asm.assembler import assemble
from b32sim.fsx import Fsx
from fpgc.gpu import run_program

TEST_PATTERN = Path(__file__).parent / "programs" / "test_pattern.asm"
SCROLL_DEMO = Path(__file__).parents[2] / "Software" / "programs" / "scroll_demo.asm"

# More than the program needs to draw its picture
STEPS = 100_000


def run_test_pattern() -> Fsx:
    """The FSX with the test pattern drawn."""
    binary = assemble(TEST_PATTERN.read_text(), 0, str(TEST_PATTERN)).to_bytes()
    _, fsx, uart = run_program(binary, max_steps=STEPS)
    assert uart.output == b"fsx: test pattern\r\n"
    return fsx


def test_test_pattern() -> None:
    """A few pixels of the picture, one per kind of thing it draws."""
    rgb = run_test_pattern().rgb()
    black, blue, grey, white = 0x000000, 0x0000AA, 0x555555, 0xFFFFFF
    assert rgb[0][0] == grey  # the corner square at (-8, -8): its fill at (8, 8)
    assert rgb[0][7] == white  # its outline, at (15, 8)
    assert rgb[8][16] == grey  # the grid's line at the top of a tile
    assert rgb[12][12] == black  # inside a tile of the grid: the backdrop
    assert rgb[36][32 + 16 * 9] == 0x5555FF  # swatch 9
    assert rgb[100][36] == white  # the "F": its top left
    assert rgb[100][43] == 0x00AAAA  # its padding on the right
    assert rgb[100][52 + 7] == white  # the "F" flipped in X: its top right
    assert rgb[109][204] == 0xAA5500  # sprite 3, behind the background, in front of 4
    assert rgb[106][208] == 0xAA00AA  # on the grid's line: sprite 4
    assert rgb[213][280] == 0x00AA00  # sprite 5
    assert rgb[218][280] == blue  # the window's bar over it


def test_scroll_demo() -> None:
    """The scroll demo draws the test pattern's picture, before it starts scrolling."""
    binary = assemble(SCROLL_DEMO.read_text(), 0, str(SCROLL_DEMO)).to_bytes()
    _, fsx, uart = run_program(binary, max_steps=STEPS)
    assert uart.output == b"scroll demo\r\n"
    assert (fsx.scroll_x, fsx.scroll_y) == (0, 0)
    assert fsx.rgb() == run_test_pattern().rgb()
