"""The TMDS encoder and decoder of the tests (tmds.py), against each other."""

from . import tmds


def test_round_trip() -> None:
    """Every byte decodes back from its symbol, whatever the balance, and the balance
    stays small: the DC balance."""
    for balance in range(-8, 9, 2):
        for data in range(256):
            symbol, new = tmds.encode(data, balance)
            assert tmds.decode(symbol) == data
            assert abs(new) <= 10
            assert symbol not in tmds.CONTROL


def test_symbols() -> None:
    """Samples of two symbols after half a symbol: aligned to the clock lane."""
    red = 0b1101010100
    stream = []
    for _ in range(2):
        for i in range(10):
            stream.append((tmds.CLOCK >> i & 1) << 3 | (red >> i & 1) << 2)
    samples = "".join(f"{d:x}" for d in stream[5:] + stream[:5])
    assert tmds.symbols(samples) == [(tmds.CLOCK, red, 0, 0)]
