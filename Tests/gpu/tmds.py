"""TMDS as a monitor sees it, for the tests of the FSX's HDMI output.

The encoder follows the DVI 1.0 specification, written independently of the RTL: the
tests encode the expected picture with it and compare symbol by symbol, which checks
the transition minimizing and the DC balance exactly. `symbols` turns samples of the
pins back into symbols, aligned to the clock lane, as a receiver does.
"""

# The control symbols, sent during blanking, by (C1, C0): the blue lane's are (vsync,
# hsync), the other lanes send 0
CONTROL = [0b1101010100, 0b0010101011, 0b0101010100, 0b1010101011]

# The clock lane's symbol: high for the first half of every symbol, lowest bit first
CLOCK = 0b0000011111


def encode(data: int, balance: int) -> tuple[int, int]:
    """The symbol of 8 data bits, and the new balance: the ones minus the zeros sent
    since the last control period."""
    bits = [data >> i & 1 for i in range(8)]
    ones = sum(bits)
    use_xnor = ones > 4 or (ones == 4 and bits[0] == 0)
    q = [bits[0]]
    for i in range(1, 8):
        bit = q[i - 1] ^ bits[i]
        q.append(1 - bit if use_xnor else bit)
    q8 = 0 if use_xnor else 1
    q_m = sum(b << i for i, b in enumerate(q))
    difference = 2 * sum(q) - 8  # ones minus zeros in q_m
    if balance == 0 or difference == 0:
        low = q_m if q8 else ~q_m & 0xFF
        symbol = (1 - q8) << 9 | q8 << 8 | low
        balance += difference if q8 else -difference
    elif (balance > 0) == (difference > 0):
        symbol = 1 << 9 | q8 << 8 | (~q_m & 0xFF)
        balance += 2 * q8 - difference
    else:
        symbol = q8 << 8 | q_m
        balance += difference - 2 * (1 - q8)
    return symbol, balance


def decode(symbol: int) -> int:
    """The 8 data bits of a data symbol."""
    low = symbol & 0xFF
    if symbol >> 9 & 1:
        low ^= 0xFF
    data = low & 1
    for i in range(1, 8):
        bit = (low >> i ^ low >> (i - 1)) & 1
        if not symbol >> 8 & 1:
            bit ^= 1
        data |= bit << i
    return data


def symbols(samples: str) -> list[tuple[int, int, int, int]]:
    """The symbols (clock, red, green, blue) in samples of the pins: a hex digit per
    bit time, of the lanes clock, red, green and blue (bits 3 to 0). A symbol starts
    where the clock lane rises, and its lowest bit is sent first."""
    lanes = []
    for lane in (3, 2, 1, 0):
        table = str.maketrans({f"{d:x}": str(d >> lane & 1) for d in range(16)})
        lanes.append(samples.translate(table))
    clock = lanes[0]
    start = clock.index("01") + 1
    count = (len(clock) - start) // 10
    return [
        tuple(int(bits[s : s + 10][::-1], 2) for bits in lanes)  # type: ignore[misc]
        for s in range(start, start + 10 * count, 10)
    ]
