"""The FSX, the FPGC's GPU: its memories, its registers, and the model of its picture.

The model says what the picture must be: 240 lines of 320 colour indexes, each line
drawn as the renderer does, in painter's order: the backdrop or the background, the
sprites from 63 down to 0, then the window. The RTL is compared with it.

In the ISS, the FSX is two things at once: the memories are the region at 0x05000000
(`read_word` and `write_word`), and the registers are device 10 behind the device
bridge (`read`, `write`, `tick`, `reset` and `irq`).

The memories each have a slot of 4,096 words, and store only the bits they use: the
other bits read 0. Only the address bits a memory needs are decoded, so an address past
its entries, inside its slot, reaches one of its entries. The memories keep their
contents over a reset; the registers are cleared.
"""

import struct
import zlib
from pathlib import Path

from b32sim.devices import BusError

MASK = 0xFFFFFFFF
WIDTH, HEIGHT = 320, 240
SLOT_WORDS = 4096

# The slots, in address order
PATTERNS, PALETTES, COLOURS = 0, 1, 2
BG_TILES, BG_PALETTES = 3, 4
WINDOW_TILES, WINDOW_PALETTES = 5, 6
SPRITES = 7

# The number of entries and the stored bits of each slot. The sprites store the bits of
# their two words (see SPRITE_BITS).
ENTRIES = [4096, 32, 256, 4096, 4096, 2048, 2048, 128]
BITS = [0xFFFF, 0xFFFFFF00, 0xFFFFFF, 0xFF, 0xF, 0xFF, 0xF, MASK]
SPRITE_BITS = (0x03FF03FF, 0xFFFF)

BG_COLUMNS, BG_ROWS = 64, 64
WINDOW_COLUMNS, WINDOW_ROWS = 40, 30
NUM_SPRITES = 64

# A sprite's second word
FLIP_X, FLIP_Y, BEHIND, LARGE = 1 << 12, 1 << 13, 1 << 14, 1 << 15

# The bits of LAYERS: the layers drawn, and the pattern table of each
BACKGROUND, SPRITE_LAYER, WINDOW = 1, 2, 4
BG_TABLE, SPRITE_TABLE, WINDOW_TABLE = 1 << 4, 1 << 5, 1 << 6

# A frame: 800 x 525 pixels at one pixel per 4 cycles
FRAME_CYCLES = 800 * 525 * 4


def _signed10(value: int) -> int:
    return value - 1024 if value & 512 else value


class Fsx:
    """The FSX's memories and registers. The ISS has no clock: the frame flag is set
    every `frame_ticks` ticks, one tick per instruction."""

    SCROLL_X, SCROLL_Y, LAYERS, BACKDROP, STATUS, CONTROL = range(0, 0x18, 4)

    def __init__(self, frame_ticks: int = FRAME_CYCLES) -> None:
        self.memories = [[0] * n for n in ENTRIES]
        self.frame_ticks = frame_ticks
        self.scroll_x = self.scroll_y = self.layers = self.backdrop = 0
        self.frame_done = False
        self.irq_enable = False
        self.ticks = 0

    # ---- The memories, as the region at 0x05000000 ----

    def _entry(self, offset: int) -> tuple[int, int]:
        slot = offset // (SLOT_WORDS * 4)
        if slot >= len(ENTRIES):
            raise BusError(f"no FSX memory at offset {offset:#x}")
        return slot, (offset // 4) % ENTRIES[slot]

    @staticmethod
    def _bits(slot: int, index: int) -> int:
        return SPRITE_BITS[index % 2] if slot == SPRITES else BITS[slot]

    def read_word(self, offset: int, size: int = 4) -> int:
        if size != 4:
            raise BusError(f"a {size}-byte read of an FSX memory")
        slot, index = self._entry(offset)
        return self.memories[slot][index]

    def write_word(self, offset: int, value: int, mask: int) -> None:
        if mask != MASK:
            raise BusError("a write of an FSX memory that isn't a word")
        slot, index = self._entry(offset)
        self.memories[slot][index] = value & self._bits(slot, index)

    def set(self, slot: int, index: int, value: int) -> None:
        """Write an entry, as a program would."""
        self.write_word((slot * SLOT_WORDS + index) * 4, value, MASK)

    # ---- The registers, as device 10 ----

    def read(self, reg: int) -> int:
        values = {
            self.SCROLL_X: self.scroll_x,
            self.SCROLL_Y: self.scroll_y,
            self.LAYERS: self.layers,
            self.BACKDROP: self.backdrop,
            self.STATUS: int(self.frame_done),
            self.CONTROL: int(self.irq_enable),
        }
        if reg not in values:
            raise BusError(f"no FSX register {reg:#x}")
        return values[reg]

    def write(self, reg: int, value: int) -> None:
        if reg == self.SCROLL_X:
            self.scroll_x = value & 0x1FF
        elif reg == self.SCROLL_Y:
            self.scroll_y = value & 0x1FF
        elif reg == self.LAYERS:
            self.layers = value & 0x77
        elif reg == self.BACKDROP:
            self.backdrop = value & 0xFF
        elif reg == self.STATUS:
            self.frame_done = False
        elif reg == self.CONTROL:
            self.irq_enable = bool(value & 1)
        else:
            raise BusError(f"no FSX register {reg:#x}")

    def tick(self) -> None:
        self.ticks += 1
        if self.ticks == self.frame_ticks:
            self.ticks = 0
            self.frame_done = True

    def reset(self) -> None:
        self.scroll_x = self.scroll_y = self.layers = self.backdrop = 0
        self.frame_done = False
        self.irq_enable = False
        self.ticks = 0

    def irq(self) -> bool:
        return self.frame_done and self.irq_enable

    # ---- The picture ----

    def _pixel(self, table: int, tile: int, row: int, column: int) -> int:
        """The 2-bit value of a pixel of a tile, the leftmost in the top bits."""
        word = self.memories[PATTERNS][(table * 256 + tile) * 8 + row]
        return word >> (14 - 2 * column) & 3

    def _colour(self, palette: int, value: int) -> int:
        """The colour index of value 1 to 3 in palette 0 to 31 (16 on are sprites')."""
        return self.memories[PALETTES][palette] >> (8 * value) & 0xFF

    def line(self, y: int) -> list[int]:
        """Line y of the picture: 320 colour indexes."""
        pixels = [self.backdrop] * WIDTH
        opaque = [False] * WIDTH  # the background's pixel isn't transparent
        if self.layers & BACKGROUND:
            self._background(y, pixels, opaque)
        if self.layers & SPRITE_LAYER:
            self._sprites(y, pixels, opaque)
        if self.layers & WINDOW:
            self._window(y, pixels)
        return pixels

    def _background(self, y: int, pixels: list[int], opaque: list[bool]) -> None:
        table = int(bool(self.layers & BG_TABLE))
        tiles, palettes = self.memories[BG_TILES], self.memories[BG_PALETTES]
        py = (y + self.scroll_y) % (BG_ROWS * 8)
        for x in range(WIDTH):
            px = (x + self.scroll_x) % (BG_COLUMNS * 8)
            i = py // 8 * BG_COLUMNS + px // 8
            value = self._pixel(table, tiles[i], py % 8, px % 8)
            if value:
                pixels[x] = self._colour(palettes[i], value)
                opaque[x] = True

    def _sprites(self, y: int, pixels: list[int], opaque: list[bool]) -> None:
        """A 16 x 16 sprite is four tiles: t, t + 1, t + 16 and t + 17, wrapping
        within the table."""
        table = int(bool(self.layers & SPRITE_TABLE))
        words = self.memories[SPRITES]
        for s in reversed(range(NUM_SPRITES)):
            position, attributes = words[2 * s], words[2 * s + 1]
            sx = _signed10(position & 0x3FF)
            sy = _signed10(position >> 16 & 0x3FF)
            size = 16 if attributes & LARGE else 8
            row = y - sy
            if not 0 <= row < size:
                continue
            if attributes & FLIP_Y:
                row = size - 1 - row
            palette = 16 + (attributes >> 8 & 0xF)
            for c in range(size):
                x = sx + c
                if not 0 <= x < WIDTH:
                    continue
                column = size - 1 - c if attributes & FLIP_X else c
                tile = ((attributes & 0xFF) + row // 8 * 16 + column // 8) & 0xFF
                value = self._pixel(table, tile, row % 8, column % 8)
                if value and not (attributes & BEHIND and opaque[x]):
                    pixels[x] = self._colour(palette, value)

    def _window(self, y: int, pixels: list[int]) -> None:
        table = int(bool(self.layers & WINDOW_TABLE))
        tiles, palettes = self.memories[WINDOW_TILES], self.memories[WINDOW_PALETTES]
        for x in range(WIDTH):
            i = y // 8 * WINDOW_COLUMNS + x // 8
            value = self._pixel(table, tiles[i], y % 8, x % 8)
            if value:
                pixels[x] = self._colour(palettes[i], value)

    def frame(self) -> list[list[int]]:
        """The whole picture, with the registers as they are now."""
        return [self.line(y) for y in range(HEIGHT)]

    def rgb(self, frame: list[list[int]] | None = None) -> list[list[int]]:
        """A frame of colour indexes as 0xRRGGBB colours."""
        colours = self.memories[COLOURS]
        if frame is None:
            frame = self.frame()
        return [[colours[i] for i in line] for line in frame]

    def save_png(self, path: Path, scale: int = 2) -> None:
        """The picture as a PNG, each pixel `scale` times as wide and high (2 is the
        monitor's 640 x 480)."""
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_bytes(png(self.rgb(), scale))


def png(rows: list[list[int]], scale: int = 1) -> bytes:
    """A PNG of 0xRRGGBB colours, with only the standard library."""

    def chunk(kind: bytes, data: bytes) -> bytes:
        body = kind + data
        return struct.pack(">I", len(data)) + body + struct.pack(">I", zlib.crc32(body))

    height, width = len(rows) * scale, len(rows[0]) * scale
    raw = bytearray()
    for row in rows:
        line = b"".join(c.to_bytes(3, "big") * scale for c in row)
        raw += (b"\0" + line) * scale  # filter type 0 per line
    header = struct.pack(">IIBBBBB", width, height, 8, 2, 0, 0, 0)
    return (
        b"\x89PNG\r\n\x1a\n"
        + chunk(b"IHDR", header)
        + chunk(b"IDAT", zlib.compress(bytes(raw)))
        + chunk(b"IEND", b"")
    )
