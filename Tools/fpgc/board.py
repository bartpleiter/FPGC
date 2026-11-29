"""The board: programming the FPGA over JTAG, and talking to it over the UART."""

import sys
import threading
from pathlib import Path

import click
import serial

from b32asm.assembler import AsmError, assemble
from fpgc.common import run
from fpgc.config import CONFIG
from uartload.board import Board, LoadError

cfg = CONFIG.board


@click.group()
def board() -> None:
    """Program the board and talk to it."""


# Quartus's conversion setup for a .jic: the .sof for the configuration flash
COF = """\
<?xml version="1.0" encoding="US-ASCII" standalone="yes"?>
<cof>
	<eprom_name>{flash}</eprom_name>
	<flash_loader_device>{loader}</flash_loader_device>
	<output_filename>{jic}</output_filename>
	<n_pages>1</n_pages>
	<width>1</width>
	<mode>7</mode>
	<sof_data>
		<user_name>Page_0</user_name>
		<page_flags>1</page_flags>
		<bit0>
			<sof_filename>{sof}</sof_filename>
		</bit0>
	</sof_data>
	<version>10</version>
	<options>
		<map_file>0</map_file>
	</options>
	<advanced_options>
		<ignore_epcs_id_check>1</ignore_epcs_id_check>
	</advanced_options>
</cof>
"""


@board.command()
@click.option(
    "--config-flash",
    is_flag=True,
    help="Write the design to the board's configuration flash instead, so it loads at"
    " every power-on.",
)
def program(config_flash: bool) -> None:
    """Program the FPGA over JTAG with the last `fpgc system build`.

    Without --config-flash, the design is lost at power-off: the board's configuration
    flash isn't changed. With it, the design replaces what's in that flash (a .jic of
    another design can be written back with Quartus's programmer).
    """
    out = CONFIG.system.quartus_dir / "output_files"
    sof = out / f"{CONFIG.system.top}.sof"
    if not sof.is_file():
        raise click.UsageError(f"{sof} doesn't exist: run `fpgc system build` first")
    target = sof
    if config_flash:
        target = out / f"{CONFIG.system.top}.jic"
        cof = out / f"{CONFIG.system.top}.cof"
        cof.write_text(
            COF.format(
                flash=cfg.config_flash,
                loader=cfg.flash_loader,
                jic=target.absolute(),
                sof=sof.absolute(),
            )
        )
        run(CONFIG.cpu.quartus_bin / "quartus_cpf", "-c", cof)
    run(
        CONFIG.cpu.quartus_bin / "quartus_pgm",
        "-c",
        cfg.jtag_cable,
        "-m",
        "JTAG",
        "-o",
        f"{'pi' if config_flash else 'p'};{target}",
    )


@board.command()
@click.option("--reset", "do_reset", is_flag=True, help="Reset the board first.")
@click.option("--port", default=cfg.port, show_default=True, help="The serial port.")
def console(do_reset: bool, port: str) -> None:
    """Print what the board sends, and send each line that's typed, with CR LF.

    Opening and closing the port doesn't reset the board. Stop with Ctrl-C.
    """
    with serial.Serial(port, cfg.baud, timeout=0.1) as link:
        if do_reset:
            Board(link).reset()
        threading.Thread(target=_send_lines, args=(link,), daemon=True).start()
        try:
            while True:
                data = link.read(256)
                if data:
                    sys.stdout.write(data.decode("ascii", errors="replace"))
                    sys.stdout.flush()
        except KeyboardInterrupt:
            pass


def _send_lines(link: serial.Serial) -> None:
    for line in sys.stdin:
        link.write(line.rstrip("\r\n").encode("ascii", errors="replace") + b"\r\n")


@board.command("run")
@click.argument("source", type=click.Path(exists=True, dir_okay=False, path_type=Path))
@click.option("--port", default=cfg.port, show_default=True, help="The serial port.")
@click.option(
    "--timeout",
    default=60.0,
    show_default=True,
    help="Seconds to wait for the program to return to the boot ROM.",
)
def run_program(source: Path, port: str, timeout: float) -> None:
    """Assemble SOURCE for address 0, load it with uartload, and show what it sends
    until it returns to the boot ROM.

    Fails if the program doesn't load in 3 tries, or doesn't return in time.
    """
    try:
        program = assemble(source.read_text(), 0, str(source)).to_bytes()
        with serial.Serial(port, cfg.baud, timeout=0.1) as link:
            Board(link).run(program, timeout)
    except KeyboardInterrupt:
        pass
    except (AsmError, LoadError) as e:
        raise click.ClickException(str(e)) from None


@board.command("flash")
@click.argument("source", type=click.Path(exists=True, dir_okay=False, path_type=Path))
@click.option("--port", default=cfg.port, show_default=True, help="The serial port.")
def flash_program(source: Path, port: str) -> None:
    """Write SOURCE, assembled for address 0, into flash 1, for the boot ROM to load
    when the leftmost DIP switch is on.

    Loads the flash writer with uartload, and sends it the program.
    """
    try:
        writer_source = cfg.flash_writer.read_text()
        writer = assemble(writer_source, 0, str(cfg.flash_writer)).to_bytes()
        program = assemble(source.read_text(), 0, str(source)).to_bytes()
        with serial.Serial(port, cfg.baud, timeout=0.1) as link:
            Board(link).run(writer, 600.0, send=program)
    except KeyboardInterrupt:
        pass
    except (AsmError, LoadError) as e:
        raise click.ClickException(str(e)) from None


@board.command()
@click.option(
    "-k", "pattern", default="", help="Only run tests matching this pytest pattern."
)
@click.option(
    "--seeds",
    type=int,
    default=100,
    show_default=True,
    help="The number of random programs. A soak run is a large number.",
)
def test(pattern: str, seeds: int) -> None:
    """Run the tests on the board (Tests/board), one at a time.

    The board must have the current `fpgc system build` on it (`fpgc board program`).
    """
    run(
        "pytest",
        "Tests/board",
        "--board",
        "-n",
        "0",
        "--seeds",
        str(seeds),
        "-k",
        pattern,
    )
