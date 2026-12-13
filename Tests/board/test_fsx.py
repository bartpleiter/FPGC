"""The FSX on the board: the test pattern on the monitor, which Bart checks by eye
against the model's picture (see Tests/gpu/programs/test_pattern.asm for what it shows),
and a second of frame interrupts. The picture stays until a reset. Run with
`fpgc board test -k fsx`, with the current `fpgc system build` programmed on the board
and a monitor on the HDMI port."""

from pathlib import Path

from b32asm.assembler import assemble
from uartload.board import Board

TEST_PATTERN = Path(__file__).parents[1] / "gpu" / "programs" / "test_pattern.asm"


def test_test_pattern(board: Board) -> None:
    source = TEST_PATTERN.read_text()
    board.load(assemble(source, 0, str(TEST_PATTERN)).to_bytes())
    assert board.wait_for((b"fsx: 60 frames",), 5.0) == b"fsx: 60 frames"
    assert b"fsx: test pattern\r\n" in board.passed
