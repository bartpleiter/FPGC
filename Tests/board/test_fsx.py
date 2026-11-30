"""The FSX on the board: a test pattern on the monitor, which Bart checks by eye (see
programs/fsx_pattern.asm for what it shows), and a second of frame interrupts. The
picture stays until a reset. Run with `fpgc board test -k fsx`, with the current
`fpgc system build` programmed on the board and a monitor on the HDMI port."""

from pathlib import Path

from b32asm.assembler import assemble
from uartload.board import Board

PROGRAMS = Path(__file__).parent / "programs"


def test_fsx_pattern(board: Board) -> None:
    path = PROGRAMS / "fsx_pattern.asm"
    board.load(assemble(path.read_text(), 0, str(path)).to_bytes())
    assert board.wait_for((b"fsx: 60 frames",), 5.0) == b"fsx: 60 frames"
    assert b"fsx: test pattern\r\n" in board.passed
