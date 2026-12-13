"""The whole top level, fpgc, with the boot ROM, in simulation: the boot lines on the
UART, loading programs over it into the SDRAM (the chip models) and running them, the
three sources of reset, the LEDs, the SDRAM's initialization, and the pins that aren't
used yet.

The PLL is a model that locks after 20 cycles, the PC's reset takes 50 cycles instead
of 1 ms, and the activity LEDs' tick comes every 256 cycles (see tb_fpgc.v).
"""

from dataclasses import dataclass, field
from pathlib import Path

import pytest

from b32asm.assembler import assemble
from fpgc.gpu import run_program
from fpgc.rom import write_rom_hex
from uartload.protocol import crc, load_message, ok_line

from ..common.presets import check_preset
from ..common.verilog import compile_tb, run_vvp
from ..gpu import tmds
from .verilog import SYSTEM

FOLDER = Path(__file__).parent
BOOT = FOLDER.parents[1] / "Software/boot/boot.asm"
PROGRAMS = FOLDER.parents[1] / "Software/programs"
BOOT_LINES = b"boot: err 00000000 pc 00000000\r\nboot: ready\r\n"
BYTE = 160  # cycles per byte on the line, at 6.25 Mbaud (see tb_fpgc.v)
BOOTED = 10_000  # the boot lines are sent by then

# The boot ROM clears the FSX's eight memories, in 1.7 ms. In these tests it clears only
# the first 16 words, with the same code: the memories start at 0 in simulation anyway.
# The ISS's tests of the boot ROM (test_boot.py) check the whole clear.
FULL_CLEAR = ".equ FSX_MEMORY_END 0x05020000"
SHORT_CLEAR = ".equ FSX_MEMORY_END 0x05000040"

PINS = {
    "reset_n": 0,
    "rts_n": 1,
    "dtr_n": 2,
    "locked": 3,
    "usb1_nint": 4,
    "usb2_nint": 5,
    "eth_nint": 6,
}


@dataclass
class Run:
    """What a run of the testbench gave."""

    output: bytes
    # cycle, then reset, user LED, rx LED, tx LED and flash LED, at every change
    changes: list[tuple[int, int, int, int, int, int, int]] = field(
        default_factory=list
    )
    pins: dict[str, str] = field(default_factory=dict)  # the unused pins at the end
    hdmi: str = ""  # the HDMI pins' samples, with hdmi_lines
    sdram_initialized: bool = False  # both chip models have their mode and refreshes

    def resets(self) -> list[int]:
        """The cycles in which a reset started."""
        before = [0] + [c[1] for c in self.changes]
        return [c[0] for c, b in zip(self.changes, before) if c[1] == 1 and b != 1]

    def lit(self, led: int) -> bool:
        """Whether an LED was on at some point: 2 user, 3 rx, 4 tx, 5 flash, 6 GPU."""
        return any(c[led] == 1 for c in self.changes)


def run(
    name: str,
    cycles: int,
    uart_input: list[tuple[int, int]] = (),  # type: ignore[assignment]
    events: list[tuple[int, str, int]] = (),  # type: ignore[assignment]
    demo: bool = False,
    flash: bytes | None = None,
    hdmi_lines: tuple[int, int] | None = None,
) -> Run:
    """Run the testbench. With `flash`, the leftmost switch is on, and flash 1 starts
    with it. With `hdmi_lines` (the first output line and the number of lines), the
    HDMI pins of those lines of the first frame are recorded."""
    out_dir = SYSTEM.build_dir / "fpgc" / name
    out_dir.mkdir(parents=True, exist_ok=True)
    source = BOOT.read_text()
    assert FULL_CLEAR in source
    boot = out_dir / "boot.asm"
    boot.write_text(source.replace(FULL_CLEAR, SHORT_CLEAR))
    rom = write_rom_hex(boot, out_dir / "rom.hex")
    parameters: dict[str, int | str] = {"ROM_CONTENTS": f'"{rom}"'}
    if flash is not None:
        image = out_dir / "flash1.hex"
        image.write_text("".join(f"{b:02x}\n" for b in flash))
        parameters |= {"SWITCHES": 0b0111, "FLASH1_IMAGE": f'"{image}"'}
    vvp = compile_tb(
        FOLDER / "tb_fpgc.v",
        SYSTEM.rtl_files,
        out_dir / "tb.vvp",
        parameters,
        SYSTEM.include_dirs,
    )
    input_file = out_dir / "uart_input.txt"
    input_file.write_text("".join(f"{c} {b:02x}\n" for c, b in uart_input))
    events_file = out_dir / "events.txt"
    events_file.write_text("".join(f"{c} {PINS[p]} {v}\n" for c, p, v in events))
    output_file = out_dir / "uart_output.txt"
    trace_file = out_dir / "trace.txt"
    plusargs: dict[str, object] = {
        "cycles": cycles,
        "uart_input": input_file,
        "uart_output": output_file,
        "events": events_file,
        "trace": trace_file,
    }
    if hdmi_lines:
        plusargs |= {
            "hdmi": out_dir / "hdmi.txt",
            "hdmi_from": hdmi_lines[0],
            "hdmi_lines": hdmi_lines[1],
        }
    vcd = SYSTEM.wave_dir / "fpgc.vcd"
    if demo:
        vcd.parent.mkdir(parents=True, exist_ok=True)
        plusargs["vcd"] = vcd
    run_vvp(vvp, **plusargs)
    if demo:
        check_preset(FOLDER / "fpgc.gtkw", vcd)

    lines = output_file.read_text().split()
    assert "bad" not in lines, "a byte without its stop bit"
    result = Run(bytes(int(b, 16) for b in lines))
    if hdmi_lines:
        result.hdmi = (out_dir / "hdmi.txt").read_text().replace("\n", "")
    for line in trace_file.read_text().splitlines():
        words = line.split()
        if words[0] == "pin":
            result.pins[words[1]] = words[2]
        elif words[0] == "sdram":
            result.sdram_initialized = words[2] == "1"
        else:
            # x, before the first clock edge, counts as -1
            c, reset, user, rx, tx, flash, gpu = (
                int(w) if w != "x" else -1 for w in words
            )
            result.changes.append((c, reset, user, rx, tx, flash, gpu))
    return result


def test_boot_lines_and_leds() -> None:
    r = run("boot", BOOTED)
    assert r.output == BOOT_LINES
    assert r.resets() == [0]
    assert r.lit(4), "the tx LED never lit"
    assert not r.lit(3), "the rx LED lit without input"
    assert not r.lit(2), "the user LED lit"
    assert r.lit(6), "the GPU LED never lit, with the boot ROM's writes of the FSX"
    assert r.sdram_initialized, "the SDRAM wasn't initialized"


def sent(message: bytes, at: int) -> list[tuple[int, int]]:
    """The UART input of `message`, from cycle `at` on, without a pause between the
    bytes, as the PC sends it."""
    return [(at if i == 0 else 0, b) for i, b in enumerate(message)]


def test_load() -> None:
    """The hello world is loaded into SDRAM, runs, and returns to the boot ROM."""
    hello = assemble((PROGRAMS / "hello.asm").read_text(), 0, "hello.asm").to_bytes()
    message = load_message(hello)
    r = run("load", BOOTED + (len(message) + 80) * BYTE, sent(message, BOOTED))
    assert r.output == (
        BOOT_LINES + ok_line(hello) + b"\r\nhello, world\r\n" + BOOT_LINES
    )
    assert r.lit(3), "the rx LED never lit"


@pytest.mark.slow
def test_memtest() -> None:
    """The memory test over 1 KiB (32 lines) instead of 64 MiB, through the caches,
    the SDRAM controller and the chip models."""
    source = (PROGRAMS / "memtest.asm").read_text()
    assert ".equ END 0x04000000" in source
    source = source.replace(".equ END 0x04000000", ".equ END 0x00010400")
    program = assemble(source, 0, "memtest.asm").to_bytes()
    message = load_message(program)
    cycles = BOOTED + len(message) * BYTE + 150_000  # the test takes about 100,000
    r = run("memtest", cycles, sent(message, BOOTED))
    assert r.output == (
        BOOT_LINES
        + ok_line(program)
        + b"\r\n"
        + b"memtest: pass 00000000 done, errors 00000000\r\n"
        + b"memtest: pass 00000001 done, errors 00000000\r\n"
        + b"memtest: pass 00000002 done, errors 00000000\r\n"
        + b"memtest: done, errors 00000000\r\n"
        + BOOT_LINES
    )


@pytest.mark.slow
def test_spi_flash() -> None:
    """The SPI program of the I/O tests, loaded into SDRAM, with the flash models on
    the board's flash pins."""
    path = FOLDER.parent / "io" / "programs" / "spi_flash.asm"
    program = assemble(path.read_text(), 0, str(path)).to_bytes()
    message = load_message(program)
    r = run("spi_flash", BOOTED + len(message) * BYTE + 30_000, sent(message, BOOTED))
    assert r.output == (
        BOOT_LINES + ok_line(program) + b"\r\nspi: id 001840ef errors 00000000\r\n"
    )
    assert r.lit(5), "the flash LED never lit"


def test_spi_interrupts() -> None:
    """The interrupt pins of USB 2, and then of USB 1 and Ethernet together, reach
    the CPU as interrupts 4, 3 and 5: 3 first, as it has the higher priority."""
    path = FOLDER / "programs" / "spi_interrupts.asm"
    program = assemble(path.read_text(), 0, str(path)).to_bytes()
    message = load_message(program)
    started = BOOTED + len(message) * BYTE + 2000
    events = [
        (started, "usb2_nint", 0),
        (started + 2000, "usb1_nint", 0),
        (started + 2000, "eth_nint", 0),
    ]
    r = run("spi_interrupts", started + 4000, sent(message, BOOTED), events)
    assert r.output == BOOT_LINES + ok_line(program) + b"\r\nspi: 435!"


@pytest.mark.slow
def test_fsx_frame() -> None:
    """A program draws a small picture on the FSX, early in the first frame. Output
    lines 80 to 87, decoded from the HDMI pins, show the model's picture lines 40 to 43,
    each pixel twice, with the syncs. The program is ready at about 75,000 cycles, and
    line 40 is drawn from about 260,000, after the 3 lines before the first frame."""
    path = FOLDER / "programs" / "fsx_frame.asm"
    program = assemble(path.read_text(), 0, str(path)).to_bytes()
    message = load_message(program)
    r = run("fsx_frame", 310_000, sent(message, BOOTED), hdmi_lines=(80, 9))
    assert r.output == BOOT_LINES + ok_line(program) + b"\r\nfsx\r\n"

    _, fsx, _ = run_program(program, 3_000_000)
    found = tmds.symbols(r.hdmi)
    assert all(clock == tmds.CLOCK for clock, *_ in found), "the clock lane"
    first = next(i for i, s in enumerate(found) if s[3] not in tmds.CONTROL)
    assert len(found) - first >= 8 * 800, "fewer than 8 lines"
    for v in range(8):
        colours = fsx.rgb([fsx.line(40 + v // 2)])[0]
        for h in range(800):
            _, red, green, blue = found[first + v * 800 + h]
            if h < 640:
                got = (
                    tmds.decode(red) << 16 | tmds.decode(green) << 8 | tmds.decode(blue)
                )
                assert got == colours[h // 2], f"pixel ({h}, {v})"
            else:
                hsync = int(not 656 <= h < 752)
                control = (tmds.CONTROL[0], tmds.CONTROL[0], tmds.CONTROL[2 | hsync])
                assert (red, green, blue) == control, f"pixel ({h}, {v})"


def test_flash_boot() -> None:
    """With the leftmost switch on, the boot ROM loads the hello world from the flash
    model on flash 1's pins, and runs it."""
    hello = assemble((PROGRAMS / "hello.asm").read_text(), 0, "hello.asm").to_bytes()
    r = run("flash_boot", 60_000, flash=load_message(hello)[1:])
    err_line = BOOT_LINES.split(b"\r\n")[0] + b"\r\n"
    flash_ok = f"boot: flash ok {crc(hello):08x}\r\n".encode()
    assert r.output.startswith(err_line + flash_ok + b"hello, world\r\n" + err_line)
    assert r.lit(5), "the flash LED never lit"


def test_unused_pins() -> None:
    """Every chip that isn't used yet is deselected, and nothing drives a data line."""
    r = run("pins", 100)
    assert r.pins == {
        "uart_tx_at_start": "1",  # the line is high from configuration on
        "led_flash": "0",
        "led_usb": "0",
        "led_eth": "0",
        "SRAM_CSn": "1",
        "SRAM_WEn": "1",
        "SRAM_OEn": "1",
        "SRAM_DQ": "z" * 8,
        "usb1_cs": "1",
        "usb2_cs": "1",
        "eth_cs": "1",
        "sd_cs": "1",
        "flash1_cs": "1",
        "flash2_cs": "1",
        "audio_dac_data": "0" * 8,
    }


def test_resets() -> None:
    """Opening and closing the serial port doesn't reset. The PC's reset (RTS without
    DTR), the button, and a PLL that loses its lock each do, and the ROM starts
    again."""
    t = BOOTED
    pc, button, pll = t + 7000, 2 * t + 8000, 3 * t + 9000
    events = [
        # Opening the port: RTS and DTR together, then closing it
        (t, "rts_n", 0),
        (t + 1, "dtr_n", 0),
        (t + 5000, "rts_n", 1),
        (t + 5001, "dtr_n", 1),
        # Too short for a reset
        (t + 6000, "rts_n", 0),
        (t + 6030, "rts_n", 1),
        # The PC's reset
        (pc, "rts_n", 0),
        (pc + 100, "rts_n", 1),
        # The button
        (button, "reset_n", 0),
        (button + 10, "reset_n", 1),
        # The PLL
        (pll, "locked", 0),
        (pll + 10, "locked", 1),
    ]
    r = run("resets", pll + t, events=events)
    resets = r.resets()
    assert len(resets) == 4, f"resets at {resets}"
    assert pc + 50 < resets[1] < pc + 60  # 50 cycles of RTS, and the synchronizer
    assert button < resets[2] < button + 5
    assert pll < resets[3] < pll + 5
    assert r.output == 4 * BOOT_LINES


# The demo boots, and loads and runs the hello world. The boot lines are sent from about
# 0.5 µs on, the program from 500 µs on, and it runs at about 1.5 ms.
def test_demo() -> None:
    hello = assemble((PROGRAMS / "hello.asm").read_text(), 0, "hello.asm").to_bytes()
    message = load_message(hello)
    r = run(
        "demo", BOOTED + (len(message) + 80) * BYTE, sent(message, BOOTED), demo=True
    )
    assert r.output == (
        BOOT_LINES + ok_line(hello) + b"\r\nhello, world\r\n" + BOOT_LINES
    )
