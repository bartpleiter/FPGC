"""The SPI buses on the board: a first command on every device, their interrupts,
and all 16 MiB of flash 2 written, read back with 6Bh and with 03h, and timed. Run
with `fpgc board test -k spi`, with the current `fpgc system build` programmed on the
board."""

import re
from pathlib import Path

from b32asm.assembler import assemble
from uartload.board import Board
from uartload.protocol import crc

PROGRAMS = Path(__file__).parent / "programs"
BOOT_LINES = b"boot: err 00000000 pc 00000000\r\nboot: ready\r\n"
SIZE = 16 << 20
RESULT = re.compile(rb"flash2 (quad|single) errors ([0-9a-f]{8}) cycles ([0-9a-f]{8})")


def load(name: str) -> bytes:
    path = PROGRAMS / f"{name}.asm"
    return assemble(path.read_text(), 0, str(path)).to_bytes()


def test_spi_devices(board: Board) -> None:
    assert board.run(load("spi_devices"), 5.0) == (
        b"flash1 001840ef\r\n"
        b"flash2 001840ef\r\n"
        b"usb1 000000aa\r\n"
        b"usb2 000000aa\r\n"
        b"eth 00000034\r\n"
        b"sd 00000001\r\n" + BOOT_LINES
    )


def test_spi_interrupts(board: Board) -> None:
    """Each CH376, with a USB device in its port, and the ENC28J60 pull their
    interrupt pins, which reach the CPU as interrupts 3, 4 and 5."""
    assert board.run(load("spi_interrupts"), 15.0) == (
        b"usb1 int 00000003 status 00000015 pin 00000000\r\n"
        b"usb2 int 00000004 status 00000015 pin 00000000\r\n"
        b"eth int 00000005 eir 00000020 pin 00000000\r\n" + BOOT_LINES
    )


def test_spi_flash_full(board: Board) -> None:
    """Erases and programs flash 2, which takes about a minute and a half."""
    output = board.run(load("flash_full"), 900.0)
    assert output.startswith(b"flash2 erased\r\nflash2 programmed\r\n"), output
    results = {m[0]: (int(m[1], 16), int(m[2], 16)) for m in RESULT.findall(output)}
    assert results.keys() == {b"quad", b"single"}, output
    for kind, (errors, cycles) in results.items():
        speed = SIZE / (cycles / 100e6) / 1e6
        print(f"{kind.decode()}: {cycles} cycles, {speed:.1f} MB/s")
        assert errors == 0, output


def test_flash_writer(board: Board) -> None:
    """The flash writer writes flash_hello into flash 1. With the leftmost DIP switch
    on and a reset, it then runs from there (checked by hand)."""
    writer_path = Path(__file__).parents[2] / "Software/programs/flash_writer.asm"
    writer = assemble(writer_path.read_text(), 0, str(writer_path)).to_bytes()
    program = load("flash_hello")
    output = board.run(writer, 30.0, send=program)
    assert output == f"flash: written {crc(program):08x}\r\n".encode() + BOOT_LINES
