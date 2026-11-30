"""The boot ROM program (Software/boot/boot.asm) in the ISS, with the devices: its boot
lines, and loading programs over the UART, with the programs of
Software/programs."""

from pathlib import Path

from b32asm.assembler import assemble
from b32sim.devices import (
    Board,
    CycleCounter,
    DeviceBridge,
    Flash,
    Spi,
    Timer,
    Uart,
    interrupts,
    spi_buses,
)
from b32sim.fsx import SLOT_WORDS, Fsx
from b32sim.sim import ROM_BASE, Machine
from uartload.protocol import crc, load_message, ok_line

REPO = Path(__file__).resolve().parents[2]
BOOT = REPO / "Software/boot/boot.asm"
PROGRAMS = REPO / "Software/programs"

ERR_LINE = b"boot: err 00000000 pc 00000000\r\n"
BOOT_LINES = ERR_LINE + b"boot: ready\r\n"
HELLO = assemble((PROGRAMS / "hello.asm").read_text(), 0, "hello.asm").to_bytes()

# The boot ROM clears the FSX's eight memories, a word per instruction or two: room for
# the clear in two boots, as when a program returns to the boot ROM
CLEAR_STEPS = 2 * 100_000


def boot(
    incoming: bytes = b"",
    steps: int = 3000,
    machine: list[Machine] | None = None,
    flash: bytes | None = None,
) -> tuple[Uart, Timer]:
    """Run the boot ROM for `steps` instructions and the time of two clears of the FSX,
    with a timer that runs with its interrupt enabled, the UART's interrupt enabled,
    every SPI bus selected with its interrupt enabled and the pins active, the FSX's
    registers set with its frame interrupt pending, words in its memories, and
    PC_BACKUP and SP not 0, as a program may leave them when it jumps back to the ROM.
    The PC's bytes in `incoming` have all arrived. With `flash`, the leftmost switch is
    on, and flash 1 holds it. The Machine is appended to `machine`, if given."""
    uart, timer = Uart(incoming), Timer()
    board = Board(0b0111 if flash is not None else 0b1111)
    buses = spi_buses(Flash(flash or b""))
    fsx = Fsx(frame_ticks=1)
    bridge = DeviceBridge(
        [uart, CycleCounter(), timer, board, *buses, fsx],
        interrupts=interrupts(timer, uart, buses, fsx),
    )
    for reg in range(0, 0x18, 4):
        fsx.write(reg, 0x1FF)
    fsx.tick()
    fsx.frame_ticks = 10**9
    for slot in range(8):
        fsx.set(slot, slot * 300 % SLOT_WORDS, 0xFFFFFFFF)
    for bus in buses:
        bus.write(Spi.CONTROL, Spi.SELECT)
        bus.write(Spi.INTERRUPT, 1)
        bus.irq_pin = True
    uart.write(Uart.CONTROL, 1)
    timer.write(0x04, 3)  # CONTROL: periodic, with the interrupt
    timer.write(0x00, 100_000)  # COUNT
    m = Machine(io=bridge, gpu=fsx)
    m.load(ROM_BASE, assemble(BOOT.read_text(), ROM_BASE, str(BOOT)).to_bytes())
    m.pc_backup, m.sp = 0x1234, 5
    if machine is not None:
        machine.append(m)
    for _ in range(steps + CLEAR_STEPS):
        m.step()
    return uart, timer


def test_boot_lines_and_quiet_devices() -> None:
    machine: list[Machine] = []
    uart, timer = boot(machine=machine)
    assert bytes(uart.output) == BOOT_LINES
    assert not uart.enabled
    assert [timer.read(r) for r in (0x00, 0x04, 0x08)] == [0, 0, 0]
    assert (machine[0].pc_backup, machine[0].sp) == (0, 0)
    for bus in machine[0].io.devices[4:10]:
        assert (bus.control, bus.irq_enable) == (0, False)
    fsx = machine[0].gpu
    assert isinstance(fsx, Fsx)
    assert [fsx.read(reg) for reg in range(0, 0x18, 4)] == [0] * 6
    assert all(entry == 0 for memory in fsx.memories for entry in memory)


def test_load_and_return() -> None:
    """The program is loaded, runs from SDRAM, and returns to the boot ROM, which
    starts again from the top. Bytes before the "L" are ignored."""
    uart, _ = boot(b"xyz" + load_message(HELLO), steps=20_000)
    assert bytes(uart.output) == (
        BOOT_LINES + ok_line(HELLO) + b"\r\nhello, world\r\n" + BOOT_LINES
    )


def test_bad_crc() -> None:
    """A wrong CRC: the boot ROM answers with its own CRC, and waits again."""
    message = bytearray(load_message(HELLO))
    message[-1] ^= 0x01
    uart, _ = boot(bytes(message), steps=20_000)
    assert bytes(uart.output) == (
        BOOT_LINES + f"boot: bad {crc(HELLO):08x}\r\nboot: ready\r\n".encode()
    )


def test_bad_length() -> None:
    """A length that isn't whole words: no load."""
    uart, _ = boot(b"L" + (6).to_bytes(4, "little"))
    assert bytes(uart.output) == BOOT_LINES + b"boot: bad length\r\nboot: ready\r\n"


def memtest(source: str, steps: int) -> bytes:
    """Run the memory test over 64 words instead of 64 MiB, and return its lines."""
    assert ".equ END 0x04000000" in source
    source = source.replace(".equ END 0x04000000", ".equ END 0x00010100")
    program = assemble(source, 0, "memtest.asm").to_bytes()
    uart, _ = boot(load_message(program), steps=steps)
    output = bytes(uart.output)
    assert output.startswith(BOOT_LINES + ok_line(program) + b"\r\n")
    assert output.endswith(BOOT_LINES), "the test didn't return to the boot ROM"
    return output[len(BOOT_LINES) + len(ok_line(program)) + 2 : -len(BOOT_LINES)]


def test_memtest() -> None:
    source = (PROGRAMS / "memtest.asm").read_text()
    assert memtest(source, 200_000) == (
        b"memtest: pass 00000000 done, errors 00000000\r\n"
        b"memtest: pass 00000001 done, errors 00000000\r\n"
        b"memtest: pass 00000002 done, errors 00000000\r\n"
        b"memtest: done, errors 00000000\r\n"
    )


def test_memtest_errors() -> None:
    """With another seed for the check than for the writes, every random word is
    wrong: the first 16 are printed, and all 64 counted."""
    source = (PROGRAMS / "memtest.asm").read_text()
    writes, checks = source.rsplit("load32 SEED r9", 1)
    source = writes + "load32 0x12345678 r9" + checks
    lines = memtest(source, 200_000).splitlines()
    errors = [line for line in lines if line.startswith(b"memtest: error at ")]
    assert len(errors) == 16
    assert errors[0].startswith(b"memtest: error at 00010000 wrote ")
    assert lines[-1] == b"memtest: done, errors 00000040"


def flash_image(program: bytes) -> bytes:
    """The image in flash 1: the UART's load message without its "L"."""
    return load_message(program)[1:]


def test_flash() -> None:
    """With the leftmost switch on, the program comes from flash 1, and runs. When it
    returns, the boot ROM loads it from the flash again."""
    uart, _ = boot(flash=flash_image(HELLO), steps=40_000)
    flash_ok = f"boot: flash ok {crc(HELLO):08x}\r\n".encode()
    run = ERR_LINE + flash_ok + b"hello, world\r\n"
    assert bytes(uart.output).startswith(run + run)


def test_flash_bad_crc() -> None:
    """A wrong CRC in the flash: the UART loader takes over, and loads."""
    image = bytearray(flash_image(HELLO))
    image[-1] ^= 0x01
    uart, _ = boot(load_message(HELLO), steps=40_000, flash=bytes(image))
    assert bytes(uart.output).startswith(
        ERR_LINE
        + f"boot: flash bad {crc(HELLO):08x}\r\n".encode()
        + b"boot: ready\r\n"
        + ok_line(HELLO)
        + b"\r\nhello, world\r\n"
    )


def test_flash_empty() -> None:
    """An erased flash has the length FFFFFFFF: the UART loader takes over."""
    uart, _ = boot(flash=b"")
    assert bytes(uart.output) == (
        ERR_LINE + b"boot: flash bad length\r\nboot: ready\r\n"
    )


def test_flash_writer() -> None:
    """The flash writer, loaded over the UART, writes the hello world into flash 1;
    then, with the switch on, the boot ROM runs it from there."""
    source = (PROGRAMS / "flash_writer.asm").read_text()
    writer = assemble(source, 0, "flash_writer.asm").to_bytes()
    flash = Flash()
    uart, timer = Uart(load_message(writer) + load_message(HELLO)), Timer()
    buses, fsx = spi_buses(flash), Fsx()
    bridge = DeviceBridge(
        [uart, CycleCounter(), timer, Board(), *buses, fsx],
        interrupts=interrupts(timer, uart, buses, fsx),
    )
    m = Machine(io=bridge, gpu=fsx)
    m.load(ROM_BASE, assemble(BOOT.read_text(), ROM_BASE, str(BOOT)).to_bytes())
    for _ in range(2_000_000):
        m.step()
        if uart.output.endswith(b"flash: written " + f"{crc(HELLO):08x}".encode()):
            break
    assert bytes(uart.output) == (
        BOOT_LINES
        + ok_line(writer)
        + b"\r\nflash: ready\r\n"
        + f"flash: ok {crc(HELLO):08x}\r\n".encode()
        + f"flash: written {crc(HELLO):08x}".encode()
    )
    image = flash_image(HELLO)
    assert flash.memory[: len(image)] == image
    assert flash.memory[len(image) : len(image) + 4] == b"\xff" * 4

    uart, _ = boot(flash=bytes(flash.memory[:256]), steps=20_000)
    assert f"boot: flash ok {crc(HELLO):08x}\r\nhello, world".encode() in uart.output
