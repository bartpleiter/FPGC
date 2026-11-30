"""The FSX model: its memories, its registers, and hand-made pictures."""

import random
import struct
import zlib

import pytest

from b32asm.assembler import assemble
from b32sim.devices import (
    MASK,
    Board,
    BusError,
    CycleCounter,
    DeviceBridge,
    Timer,
    Uart,
    interrupts,
    spi_buses,
)
from b32sim.fsx import (
    BACKGROUND,
    BEHIND,
    BG_PALETTES,
    BG_TABLE,
    BG_TILES,
    COLOURS,
    FLIP_X,
    FLIP_Y,
    HEIGHT,
    LARGE,
    PALETTES,
    PATTERNS,
    SPRITE_LAYER,
    SPRITE_TABLE,
    SPRITES,
    WIDTH,
    WINDOW,
    WINDOW_PALETTES,
    WINDOW_TABLE,
    WINDOW_TILES,
    Fsx,
    png,
)
from b32sim.sim import GPU_BASE, ErrorKind, Machine

BACKDROP = 0x99


def row(pixels: str) -> int:
    """A pattern row from 8 digits 0 to 3, the leftmost first."""
    assert len(pixels) == 8
    return sum(int(p) << (14 - 2 * i) for i, p in enumerate(pixels))


def tile(fsx: Fsx, number: int, rows: list[str], table: int = 0) -> None:
    """A tile from 8 rows of digits; fewer rows repeat the last."""
    for r in range(8):
        fsx.set(
            PATTERNS, (table * 256 + number) * 8 + r, row(rows[min(r, len(rows) - 1)])
        )


def palette(fsx: Fsx, number: int, c1: int, c2: int, c3: int) -> None:
    """Palette 0 to 31: the colour indexes of values 1, 2 and 3."""
    fsx.set(PALETTES, number, c1 << 8 | c2 << 16 | c3 << 24)


def sprite(fsx: Fsx, number: int, x: int, y: int, attributes: int) -> None:
    fsx.set(SPRITES, 2 * number, (y & 0x3FF) << 16 | (x & 0x3FF))
    fsx.set(SPRITES, 2 * number + 1, attributes)


def hide_sprites(fsx: Fsx) -> None:
    for s in range(64):
        sprite(fsx, s, 0, -16, 0)


@pytest.fixture
def fsx() -> Fsx:
    """Tile 1 is the digits of its columns, 0 to 3 twice; tile palette 0 and sprite
    palette 0 (palette 16) give value v the colour index 0x10 + v; the backdrop is
    BACKDROP."""
    f = Fsx()
    tile(f, 1, ["01230123"])
    palette(f, 0, 0x11, 0x12, 0x13)
    palette(f, 16, 0x11, 0x12, 0x13)
    f.write(Fsx.BACKDROP, BACKDROP)
    return f


# ---- The memories and the registers ----


def test_memory_map() -> None:
    """Each memory in its slot of 16 KiB, with only its own bits."""
    f = Fsx()
    expected = [0xFFFF, 0xFFFFFF00, 0xFFFFFF, 0xFF, 0xF, 0xFF, 0xF, 0x03FF03FF]
    for slot, bits in enumerate(expected):
        f.write_word(slot * 0x4000 + 8, MASK, MASK)
        assert f.read_word(slot * 0x4000 + 8) == bits, slot
    f.write_word(SPRITES * 0x4000 + 12, MASK, MASK)  # a sprite's second word
    assert f.read_word(SPRITES * 0x4000 + 12) == 0xFFFF


def test_addresses_wrap_in_a_slot() -> None:
    """Only the address bits a memory needs are decoded."""
    f = Fsx()
    f.write_word(WINDOW_TILES * 0x4000 + (2048 + 5) * 4, 7, MASK)
    assert f.memories[WINDOW_TILES][5] == 7
    f.write_word(PALETTES * 0x4000 + (32 + 3) * 4, 0x100, MASK)
    assert f.memories[PALETTES][3] == 0x100
    f.write_word(SPRITES * 0x4000 + (128 + 1) * 4, 0x1234, MASK)
    assert f.memories[SPRITES][1] == 0x1234


def test_words_only() -> None:
    f = Fsx()
    with pytest.raises(BusError):
        f.read_word(0, size=1)
    with pytest.raises(BusError):
        f.write_word(0, 1, 0xFF)
    with pytest.raises(BusError):
        f.read_word(8 * 0x4000)


def test_registers() -> None:
    f = Fsx(frame_ticks=10)
    for reg, bits in [
        (Fsx.SCROLL_X, 0x1FF),
        (Fsx.SCROLL_Y, 0x1FF),
        (Fsx.LAYERS, 0x77),
        (Fsx.BACKDROP, 0xFF),
        (Fsx.CONTROL, 1),
    ]:
        f.write(reg, MASK)
        assert f.read(reg) == bits
    with pytest.raises(BusError):
        f.read(0x18)
    with pytest.raises(BusError):
        f.write(0x18, 0)


def test_frame_flag_and_interrupt() -> None:
    f = Fsx(frame_ticks=10)
    for _ in range(9):
        f.tick()
    assert f.read(Fsx.STATUS) == 0
    f.tick()
    assert f.read(Fsx.STATUS) == 1
    assert not f.irq()
    f.write(Fsx.CONTROL, 1)
    assert f.irq()
    f.write(Fsx.STATUS, 0)
    assert f.read(Fsx.STATUS) == 0
    assert not f.irq()


def test_reset_keeps_the_memories() -> None:
    f = Fsx(frame_ticks=1)
    f.set(BG_TILES, 0, 5)
    f.write(Fsx.LAYERS, 7)
    f.write(Fsx.CONTROL, 1)
    f.tick()
    f.reset()
    assert [f.read(reg) for reg in range(0, 0x18, 4)] == [0] * 6
    assert f.memories[BG_TILES][0] == 5


# ---- The picture ----


def test_nothing_drawn() -> None:
    """After a reset: every layer off, so the backdrop, colour 0, everywhere."""
    f = Fsx()
    assert f.frame() == [[0] * WIDTH] * HEIGHT
    f.write(Fsx.BACKDROP, 5)
    assert f.line(100) == [5] * WIDTH


def test_background_tile(fsx: Fsx) -> None:
    """Map position (0, 0) has tile 1 with palette 0; value 0 shows the backdrop."""
    fsx.set(BG_TILES, 0, 1)
    fsx.write(Fsx.LAYERS, BACKGROUND)
    expected = [BACKDROP, 0x11, 0x12, 0x13] * 2
    for y in range(8):
        assert fsx.line(y)[:8] == expected
    assert fsx.line(0)[8:] == [BACKDROP] * (WIDTH - 8)  # tile 0 is empty
    assert fsx.line(8) == [BACKDROP] * WIDTH


def test_background_palette_and_table(fsx: Fsx) -> None:
    fsx.set(BG_TILES, 1, 1)
    fsx.set(BG_PALETTES, 1, 15)
    palette(fsx, 15, 0x21, 0x22, 0x23)
    tile(fsx, 1, ["33333333"], table=1)
    fsx.write(Fsx.LAYERS, BACKGROUND)
    assert fsx.line(0)[8:16] == [BACKDROP, 0x21, 0x22, 0x23] * 2
    fsx.write(Fsx.LAYERS, BACKGROUND | BG_TABLE)
    assert fsx.line(0)[8:16] == [0x23] * 8


def test_scroll(fsx: Fsx) -> None:
    """The background is 512 x 512 pixels, and wraps around in X and Y."""
    tile(fsx, 2, ["11111111"])
    tile(fsx, 3, ["22222222"])
    fsx.set(BG_TILES, 0, 2)  # column 0, row 0
    fsx.set(BG_TILES, 63, 3)  # column 63, row 0
    fsx.set(BG_TILES, 63 * 64, 3)  # column 0, row 63
    fsx.write(Fsx.LAYERS, BACKGROUND)
    fsx.write(Fsx.SCROLL_X, 507)  # x = 0 is column 507: tile 63, pixel 3
    assert fsx.line(0)[:6] == [0x12] * 5 + [0x11]
    fsx.write(Fsx.SCROLL_X, 3)  # fine scroll: tile 0 starts at x = -3
    assert fsx.line(0)[:6] == [0x11] * 5 + [BACKDROP]
    fsx.write(Fsx.SCROLL_X, 0)
    fsx.write(Fsx.SCROLL_Y, 506)  # y = 0 is row 506: tile row 63, line 2
    assert [fsx.line(y)[0] for y in range(8)] == [0x12] * 6 + [0x11] * 2


def test_sprite(fsx: Fsx) -> None:
    hide_sprites(fsx)
    sprite(fsx, 0, 100, 50, 1)
    fsx.write(Fsx.LAYERS, SPRITE_LAYER)
    assert fsx.line(49) == [BACKDROP] * WIDTH
    for y in range(50, 58):
        assert fsx.line(y)[100:108] == [BACKDROP, 0x11, 0x12, 0x13] * 2
    assert fsx.line(58) == [BACKDROP] * WIDTH


def test_sprite_palette_and_table(fsx: Fsx) -> None:
    """Sprite palettes are palettes 16 to 31."""
    hide_sprites(fsx)
    palette(fsx, 16 + 3, 0x31, 0x32, 0x33)
    tile(fsx, 1, ["11111111"], table=1)
    sprite(fsx, 0, 0, 0, 3 << 8 | 1)
    fsx.write(Fsx.LAYERS, SPRITE_LAYER)
    assert fsx.line(0)[:8] == [BACKDROP, 0x31, 0x32, 0x33] * 2
    fsx.write(Fsx.LAYERS, SPRITE_LAYER | SPRITE_TABLE)
    assert fsx.line(0)[:8] == [0x31] * 8


@pytest.mark.parametrize(
    ("x", "y", "columns", "lines"),
    [
        (-5, 10, range(3), range(10, 18)),  # left: the last 3 pixels
        (317, 10, range(317, 320), range(10, 18)),  # right: the first 3 pixels
        (10, -5, range(10, 18), range(3)),  # top: the last 3 lines
        (10, 237, range(10, 18), range(237, 240)),  # bottom: the first 3 lines
        (-8, 10, range(0), range(10, 18)),  # just off the screen
        (-512, -512, range(0), range(0)),
    ],
)
def test_sprite_at_the_edges(
    fsx: Fsx, x: int, y: int, columns: range, lines: range
) -> None:
    """X and Y are signed, so a sprite can be partly off the screen on every side."""
    hide_sprites(fsx)
    tile(fsx, 2, ["33333333"])
    sprite(fsx, 0, x, y, 2)
    fsx.write(Fsx.LAYERS, SPRITE_LAYER)
    for line in range(HEIGHT):
        drawn = [c for c, p in enumerate(fsx.line(line)) if p != BACKDROP]
        assert drawn == (list(columns) if line in lines else []), line


def test_sprite_flips(fsx: Fsx) -> None:
    hide_sprites(fsx)
    tile(fsx, 2, ["30000000", "00000000"])  # only the top left pixel
    fsx.write(Fsx.LAYERS, SPRITE_LAYER)
    corners = {0: (0, 0), FLIP_X: (0, 7), FLIP_Y: (7, 0), FLIP_X | FLIP_Y: (7, 7)}
    for flips, (line, column) in corners.items():
        sprite(fsx, 0, 0, 0, flips | 2)
        drawn = [
            (y, x) for y in range(8) for x, p in enumerate(fsx.line(y)) if p != BACKDROP
        ]
        assert drawn == [(line, column)], flips


def test_large_sprite(fsx: Fsx) -> None:
    """16 x 16: tiles t, t + 1, t + 16 and t + 17, wrapping within the table; the flips
    flip the whole sprite."""
    hide_sprites(fsx)
    for t, value in [(255, "1"), (0, "2"), (15, "3"), (16, "0")]:
        tile(fsx, t, [value * 8])
    tile(fsx, 16, ["11111111"])  # the bottom right: 255 + 17 wraps to 16
    sprite(fsx, 0, 0, 0, LARGE | 255)
    fsx.write(Fsx.LAYERS, SPRITE_LAYER)
    assert fsx.line(0)[:17] == [0x11] * 8 + [0x12] * 8 + [BACKDROP]
    assert fsx.line(8)[:17] == [0x13] * 8 + [0x11] * 8 + [BACKDROP]
    assert fsx.line(16)[:17] == [BACKDROP] * 17
    sprite(fsx, 0, 0, 0, LARGE | FLIP_X | FLIP_Y | 255)
    assert fsx.line(0)[:16] == [0x11] * 8 + [0x13] * 8
    assert fsx.line(15)[:16] == [0x12] * 8 + [0x11] * 8


def test_sprite_order(fsx: Fsx) -> None:
    """A lower number is in front; a transparent pixel shows the sprite behind it."""
    hide_sprites(fsx)
    tile(fsx, 2, ["33333333"])
    sprite(fsx, 5, 0, 0, 2)  # value 3: 0x13
    sprite(fsx, 9, 0, 0, 1)  # tile 1: 0, 1, 2, 3
    sprite(fsx, 3, 4, 0, 1)
    fsx.write(Fsx.LAYERS, SPRITE_LAYER)
    assert fsx.line(0)[:12] == [0x13] * 4 + [0x13, 0x11, 0x12, 0x13] + [
        BACKDROP,
        0x11,
        0x12,
        0x13,
    ]


def test_sprite_behind_the_background(fsx: Fsx) -> None:
    """Behind the background's opaque pixels, in front of its transparent ones (the
    backdrop). A sprite behind the background doesn't hide another sprite."""
    hide_sprites(fsx)
    tile(fsx, 2, ["33333333"])
    tile(fsx, 3, ["11110000"])
    palette(fsx, 1, 0x21, 0x22, 0x23)
    fsx.set(BG_TILES, 0, 3)
    palette(fsx, 17, 0x21, 0x22, 0x23)
    sprite(fsx, 0, 0, 0, BEHIND | 1 << 8 | 2)  # all value 3: 0x23
    fsx.write(Fsx.LAYERS, BACKGROUND | SPRITE_LAYER)
    assert fsx.line(0)[:8] == [0x11] * 4 + [0x23] * 4
    sprite(fsx, 1, 0, 0, 1)  # in front of the background, but behind sprite 0
    assert fsx.line(0)[:8] == [0x11, 0x11, 0x12, 0x13] + [0x23] * 4


def test_window_on_top(fsx: Fsx) -> None:
    """The window covers the background and the sprites, except where it's
    transparent. It doesn't scroll."""
    hide_sprites(fsx)
    tile(fsx, 2, ["22222222"])
    fsx.set(BG_TILES, 0, 2)
    sprite(fsx, 0, 8, 0, 2)
    fsx.set(WINDOW_TILES, 0, 1)
    fsx.set(WINDOW_TILES, 1, 1)
    fsx.set(WINDOW_PALETTES, 1, 2)
    palette(fsx, 2, 0x31, 0x32, 0x33)
    fsx.write(Fsx.LAYERS, BACKGROUND | SPRITE_LAYER | WINDOW)
    under_sprite = [0x12, 0x31, 0x32, 0x33] * 2
    assert fsx.line(0)[:16] == [0x12, 0x11, 0x12, 0x13] * 2 + under_sprite
    fsx.write(Fsx.SCROLL_X, 100)  # the background moves, the window doesn't
    assert fsx.line(0)[:16] == [BACKDROP, 0x11, 0x12, 0x13] * 2 + under_sprite


def test_window_rows_and_table(fsx: Fsx) -> None:
    """40 x 30 tiles, row after row; the last row is lines 232 to 239."""
    tile(fsx, 1, ["11111111"], table=1)
    fsx.set(WINDOW_TILES, 29 * 40 + 39, 1)
    fsx.write(Fsx.LAYERS, WINDOW)
    assert fsx.line(239)[312:] == [BACKDROP, 0x11, 0x12, 0x13] * 2
    assert fsx.line(231)[312:] == [BACKDROP] * 8
    fsx.write(Fsx.LAYERS, WINDOW | WINDOW_TABLE)
    assert fsx.line(232)[312:] == [0x11] * 8


def test_layers_off(fsx: Fsx) -> None:
    fsx.set(BG_TILES, 0, 1)
    fsx.set(WINDOW_TILES, 1, 1)
    sprite(fsx, 0, 16, 0, 1)
    assert fsx.line(0) == [BACKDROP] * WIDTH


def expected_pixel(fsx: Fsx, x: int, y: int) -> int:
    """Pixel (x, y), written as a rule per pixel instead of the model's painter's
    order: the window if it's opaque there; else the lowest-numbered sprite that is
    opaque there, unless it's behind an opaque background pixel; else the
    background; else the backdrop."""
    m = fsx.memories
    layers = fsx.layers

    def value(table: int, number: int, px: int, py: int) -> int:
        word = m[PATTERNS][(table * 256 + number) * 8 + py]
        return word >> (14 - 2 * px) & 3

    def colour(pal: int, v: int) -> int:
        return m[PALETTES][pal] >> (8 * v) & 0xFF

    if layers & WINDOW:
        i = y // 8 * 40 + x // 8
        v = value(layers >> 6 & 1, m[WINDOW_TILES][i], x % 8, y % 8)
        if v:
            return colour(m[WINDOW_PALETTES][i], v)
    bg, bg_opaque = fsx.backdrop, False
    if layers & BACKGROUND:
        bx, by = (x + fsx.scroll_x) % 512, (y + fsx.scroll_y) % 512
        i = by // 8 * 64 + bx // 8
        v = value(layers >> 4 & 1, m[BG_TILES][i], bx % 8, by % 8)
        if v:
            bg, bg_opaque = colour(m[BG_PALETTES][i], v), True
    if layers & SPRITE_LAYER:
        for n in range(64):
            position, attributes = m[SPRITES][2 * n], m[SPRITES][2 * n + 1]
            sx, sy = position & 0x3FF, position >> 16 & 0x3FF
            sx, sy = sx - (sx & 512) * 2, sy - (sy & 512) * 2
            size = 16 if attributes & LARGE else 8
            px, py = x - sx, y - sy
            if not (0 <= px < size and 0 <= py < size):
                continue
            if attributes & FLIP_X:
                px = size - 1 - px
            if attributes & FLIP_Y:
                py = size - 1 - py
            number = (attributes + (py // 8) * 16 + px // 8) & 0xFF
            v = value(layers >> 5 & 1, number, px % 8, py % 8)
            if v and not (attributes & BEHIND and bg_opaque):
                return colour(16 + (attributes >> 8 & 0xF), v)
    return bg


@pytest.mark.parametrize(
    ("seed", "layers"),
    [(0, 0x07), (1, 0x77), (2, 0x33), (3, 0x56), (4, 0x15)],
)
def test_random_lines(seed: int, layers: int) -> None:
    """Random memories, scroll and sprites: the model's lines against the rule per
    pixel. The sprites are crowded into the top left, so that many overlap; tile 0 is
    transparent in both tables, and the window is mostly tile 0."""
    rng = random.Random(seed)
    f = Fsx()
    for slot in (PATTERNS, PALETTES, BG_TILES, BG_PALETTES):
        for i in range(len(f.memories[slot])):
            f.set(slot, i, rng.getrandbits(32))
    for i in [*range(8), *range(2048, 2056)]:
        f.set(PATTERNS, i, 0)
    for i in range(1200):
        f.set(WINDOW_TILES, i, rng.choice([0] * 9 + [rng.getrandbits(8)]))
        f.set(WINDOW_PALETTES, i, rng.getrandbits(4))
    for n in range(64):
        x, y = rng.randrange(-20, 100), rng.randrange(-20, 40)
        sprite(f, n, x, y, rng.getrandbits(16))
    f.write(Fsx.SCROLL_X, rng.getrandbits(9))
    f.write(Fsx.SCROLL_Y, rng.getrandbits(9))
    f.write(Fsx.BACKDROP, rng.getrandbits(8))
    f.write(Fsx.LAYERS, layers)
    for y in [*range(0, 48, 2), *rng.sample(range(48, HEIGHT), 4)]:
        assert f.line(y) == [expected_pixel(f, x, y) for x in range(WIDTH)], y


def test_png() -> None:
    """A valid PNG: the size, and the pixels of each line, doubled."""
    data = png([[0x102030, 0x405060]], scale=2)
    assert data[:8] == b"\x89PNG\r\n\x1a\n"
    width, height = struct.unpack(">II", data[16:24])
    assert (width, height) == (4, 2)
    start = data.index(b"IDAT") + 4
    (length,) = struct.unpack(">I", data[start - 8 : start - 4])
    raw = zlib.decompress(data[start : start + length])
    line = b"\0" + bytes.fromhex("102030102030405060405060")
    assert raw == line * 2


def test_rgb(fsx: Fsx) -> None:
    fsx.set(COLOURS, BACKDROP, 0xABCDEF)
    assert fsx.rgb()[0][0] == 0xABCDEF


# ---- In the ISS ----


def test_in_the_iss() -> None:
    """A program writes the memories and registers, reads them back, and takes the
    frame interrupt, 6. A byte access is a bad address."""
    source = """
        .equ FSX 0xFFFF8A00
        .equ FSX_LAYERS 0xFFFF8A08
        .equ FSX_STATUS 0xFFFF8A10
        .equ FSX_CONTROL 0xFFFF8A14
        .equ INT_ENABLE 0xFFFFFF10
        jump Main
        jump Handler
    Main:
        load 0 r4
        load32 0x0500C000 r1        ; the background's tiles
        load 0x1FF r2
        write 4 r1 r2               ; only 8 bits are kept
        read 4 r1 r3
        load 7 r2
        write FSX_LAYERS r0 r2
        load 1 r2
        write FSX_CONTROL r0 r2
        write INT_ENABLE r0 r2
    Wait:
        beq r4 r0 Wait
        readb 4 r1 r5               ; a bad address
        halt
    Handler:
        readintid r4
        write FSX_STATUS r0 r0
        reti
    """
    timer, uart, buses, fsx = Timer(), Uart(), spi_buses(), Fsx(frame_ticks=50)
    bridge = DeviceBridge(
        [uart, CycleCounter(), timer, Board(), *buses, fsx],
        interrupts=interrupts(timer, uart, buses, fsx),
    )
    m = Machine(strict=False, io=bridge, gpu=fsx)
    m.load(0, assemble(source).to_bytes())
    m.pc = 0
    m.run(max_steps=1000)
    assert m.regs[3] == 0xFF
    assert m.regs[4] == 6
    assert fsx.layers == 7
    assert m.read_word(GPU_BASE + BG_TILES * 0x4000 + 4) == 0xFF
    assert m.err_first == ErrorKind.BAD_ADDRESS
