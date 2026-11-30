"""Tests of the whole FSX, fsx (tb_fsx.v): the 640 x 480 timing, every shown pixel
against the model (Tools/b32sim/fsx.py) with each picture pixel doubled, the frame flag
and interrupt, registers that change while a frame is shown, and the CPU's port of the
memories. The HDMI pins are decoded as a monitor would (tmds.py), and every symbol is
compared with the DVI specification's encoding of the expected frame. One test is the
demo for `fpgc gpu wave fsx`.

A run takes the first frame after a reset, which is complete: the FSX draws picture line 0
in the lines before it.
"""

import random
from dataclasses import dataclass, field
from pathlib import Path

from b32asm.assembler import assemble
from b32sim.fsx import (
    BITS,
    COLOURS,
    ENTRIES,
    HEIGHT,
    SLOT_WORDS,
    SPRITE_BITS,
    SPRITES,
    WINDOW_TILES,
    Fsx,
    png,
)
from fpgc.gpu import run_program

from ..common.presets import check_preset
from ..common.verilog import compile_tb, run_vvp
from . import tmds
from .test_renderer import random_fsx
from .tmds import symbols
from .verilog import GPU

FOLDER = Path(__file__).parent

# The registers by number: their offset / 4
SCROLL_X, SCROLL_Y, LAYERS, BACKDROP, STATUS, CONTROL = range(6)


@dataclass
class Result:
    syncs: list[tuple[int, int, int, int]] = field(default_factory=list)
    lines: dict[int, list[int]] = field(default_factory=dict)
    frame: list[tuple[int, int]] = field(default_factory=list)
    irq: list[tuple[int, int]] = field(default_factory=list)
    reads: dict[int, int] = field(default_factory=dict)
    hdmi: str = ""  # the samples of the HDMI pins


def run(
    fsx: Fsx,
    name: str,
    events: list[tuple[int, int, int]],
    reads: list[int],
    rng: random.Random,
    vcd: Path | None = None,
    hdmi: bool = False,
) -> Result:
    """Write the model's memories and registers into the FSX, then run a frame with
    the register writes of `events` (line, register, value). Every
    memory write also sets random bits that the memory doesn't keep."""
    out_dir = GPU.build_dir / "fsx" / name
    out_dir.mkdir(parents=True, exist_ok=True)
    vvp = compile_tb(
        FOLDER / "tb_fsx.v",
        GPU.rtl_files,
        GPU.build_dir / "fsx" / "tb.vvp",
        include_dirs=GPU.include_dirs,
    )
    writes = []
    for slot, entries in enumerate(fsx.memories):
        for index, value in enumerate(entries):
            if value:
                bits = SPRITE_BITS[index % 2] if slot == SPRITES else BITS[slot]
                junk = rng.getrandbits(32) & ~bits
                writes.append(f"{slot * SLOT_WORDS + index:x} {value | junk:x}\n")
    registers = [
        (SCROLL_X, fsx.scroll_x),
        (SCROLL_Y, fsx.scroll_y),
        (LAYERS, fsx.layers),
        (BACKDROP, fsx.backdrop),
        (CONTROL, int(fsx.irq_enable)),
    ]
    files = {
        "writes": "".join(writes),
        "registers": "".join(f"0 {r} {v:x}\n" for r, v in registers),
        "events": "".join(f"{line} {r} {v:x}\n" for line, r, v in events),
        "reads": "".join(f"{a:x}\n" for a in reads),
    }
    plusargs: dict[str, object] = {"out": out_dir / "out.txt"}
    for file, text in files.items():
        (out_dir / f"{file}.txt").write_text(text)
        plusargs[file] = out_dir / f"{file}.txt"
    if vcd is not None:
        vcd.parent.mkdir(parents=True, exist_ok=True)
        plusargs |= {"vcd": vcd, "vcd_lines": 4}
    if hdmi:
        plusargs["hdmi"] = out_dir / "hdmi.txt"
    run_vvp(vvp, **plusargs)

    result = Result()
    for text in (out_dir / "out.txt").read_text().splitlines():
        kind, *values = text.split()
        if kind == "sync":
            hsync, vsync, active, count = (int(v) for v in values)
            result.syncs.append((hsync, vsync, active, count))
        elif kind == "line":
            pixels = bytes.fromhex(values[1])
            result.lines[int(values[0])] = [
                int.from_bytes(pixels[i : i + 3], "big")
                for i in range(0, len(pixels), 3)
            ]
        elif kind == "frame":
            result.frame.append((int(values[0]), int(values[1])))
        elif kind == "irq":
            result.irq.append((int(values[0]), int(values[1])))
        elif kind == "read":
            result.reads[int(values[0], 16)] = int(values[1], 16)
    if hdmi:
        result.hdmi = (out_dir / "hdmi.txt").read_text().replace("\n", "")
    return result


def expected_syncs() -> list[tuple[int, int, int, int]]:
    """The 640 x 480 timing as runs of (hsync, vsync, active): 800 x 525 pixels, the
    shown ones first, the syncs low during their pulses."""
    runs: list[tuple[int, int, int, int]] = []
    for v in range(525):
        for h in range(800):
            pixel = (
                int(not 656 <= h < 752),
                int(not 490 <= v < 492),
                int(h < 640 and v < 480),
            )
            if runs and runs[-1][:3] == pixel:
                runs[-1] = (*pixel, runs[-1][3] + 1)
            else:
                runs.append((*pixel, 1))
    return runs


def expected_picture(fsx: Fsx, events: list[tuple[int, int, int]]) -> list[list[int]]:
    """The model's picture, 320 x 240 colours. Picture line k is drawn from the start
    of output line 2k - 2, so an event in the middle of an earlier line shows."""
    picture = []
    pending = sorted(events)
    for k in range(HEIGHT):
        while pending and pending[0][0] < 2 * k - 2:
            _, register, value = pending.pop(0)
            fsx.write(register * 4, value)
        picture.append(fsx.rgb([fsx.line(k)])[0])
    return picture


def check(
    fsx: Fsx, result: Result, events: list[tuple[int, int, int]], name: str
) -> dict[int, list[int]]:
    """Check the outputs. Returns the expected shown lines."""
    __tracebackhide__ = True
    assert result.syncs == expected_syncs()
    assert result.frame == [(480, 0)]
    assert result.irq == ([(480, 0)] if fsx.irq_enable else [])
    for address, word in result.reads.items():
        assert word == fsx.read_word(address * 4), f"read of {address:#x}"
    picture = expected_picture(fsx, events)
    expected = {v: [c for c in picture[v // 2] for _ in range(2)] for v in range(480)}
    if result.lines != expected:
        out_dir = GPU.build_dir / "fsx" / name
        got = [result.lines.get(v, [0] * 640) for v in range(480)]
        (out_dir / "expected.png").write_bytes(png([expected[v] for v in range(480)]))
        (out_dir / "got.png").write_bytes(png(got))
        diff = [
            [
                0xFFFFFF if a != b else 0
                for a, b in zip(expected[v], got[v], strict=True)
            ]
            for v in range(480)
        ]
        (out_dir / "difference.png").write_bytes(png(diff))
        v = next(v for v in range(480) if result.lines.get(v) != expected[v])
        raise AssertionError(f"output line {v} differs (images in {out_dir})")
    return expected


def check_hdmi(samples: str, expected: dict[int, list[int]]) -> None:
    """The frame on the HDMI pins: the clock lane's symbol always, the control symbols
    with the syncs during blanking, and the specification's encoding of the expected
    colours while shown."""
    __tracebackhide__ = True
    found = symbols(samples)
    assert all(clock == tmds.CLOCK for clock, *_ in found), "the clock lane"
    # The first data symbol is pixel (0, 0)
    first = next(i for i, s in enumerate(found) if s[3] not in tmds.CONTROL)
    assert len(found) - first >= 800 * 525, "the frame isn't complete"
    balances = [0, 0, 0]
    for n in range(800 * 525):
        v, h = divmod(n, 800)
        lanes = found[first + n][1:]
        if h < 640 and v < 480:
            colour = expected[v][h]
            for lane in range(3):
                data = colour >> (16 - 8 * lane) & 0xFF
                want, balances[lane] = tmds.encode(data, balances[lane])
                if lanes[lane] != want:
                    raise AssertionError(
                        f"pixel ({h}, {v}), lane {lane}: symbol {lanes[lane]:010b}"
                        f" (data {tmds.decode(lanes[lane]):02x}), expected {want:010b}"
                        f" (data {data:02x})"
                    )
        else:
            hsync, vsync = int(not 656 <= h < 752), int(not 490 <= v < 492)
            control = (
                tmds.CONTROL[0],
                tmds.CONTROL[0],
                tmds.CONTROL[vsync << 1 | hsync],
            )
            assert lanes == control, f"pixel ({h}, {v}): control symbols"
            balances = [0, 0, 0]


def test_random_frame() -> None:
    """Random memories, a colour per index, the interrupt on, and registers changed
    while the frame is shown: the scroll every 8 lines, the layers and the backdrop
    once. The reads cover every memory, addresses past their entries, and the bits a
    memory doesn't keep. The frame is also decoded from the HDMI pins."""
    rng = random.Random(1)
    fsx = random_fsx(rng, 0x07, crowded=False)
    for i in range(256):
        fsx.set(COLOURS, i, rng.getrandbits(24))
    fsx.write(Fsx.CONTROL, 1)
    events = [(line, SCROLL_X, rng.getrandbits(9)) for line in range(3, 470, 16)]
    events += [(201, SCROLL_Y, 77), (300, LAYERS, 0x65), (350, BACKDROP, 0x42)]
    events.sort()
    reads = [
        slot * SLOT_WORDS + rng.randrange(SLOT_WORDS)
        for slot in range(len(ENTRIES))
        for _ in range(8)
    ]
    reads += [WINDOW_TILES * SLOT_WORDS + 2048 + 5, SPRITES * SLOT_WORDS + 128 + 3]
    result = run(fsx, "random", events, reads, rng, hdmi=True)
    check_hdmi(result.hdmi, check(fsx, result, events, "random"))


def test_fsx_demo() -> None:
    """The showcase program's picture, from the ISS's memories. It's also the demo for
    `fpgc gpu wave fsx`: the first four output lines of the frame."""
    path = FOLDER / "programs" / "showcase.asm"
    _, fsx, _ = run_program(assemble(path.read_text()).to_bytes(), 1_000_000)
    events: list[tuple[int, int, int]] = []
    vcd = GPU.wave_dir / "fsx.vcd"
    result = run(fsx, "showcase", events, [], random.Random(2), vcd)
    check(fsx, result, events, "showcase")
    check_preset(FOLDER / "fsx.gtkw", vcd)
