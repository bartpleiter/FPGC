"""Command-line options for the tests."""

from pathlib import Path

import pytest


def pytest_addoption(parser: pytest.Parser) -> None:
    group = parser.getgroup("cpu", "CPU tests")
    group.addoption(
        "--wave",
        action="store_true",
        help="Dump a waveform of every ISS comparison, to build/cpu/wave/.",
    )
    group.addoption(
        "--program",
        action="append",
        default=[],
        type=Path,
        help="Also run this program as a demo, compared with the ISS, with a waveform.",
    )
    group.addoption(
        "--lines",
        type=int,
        default=128,
        help="The number of lines of each L1 cache for the demos.",
    )
    group.addoption(
        "--sdram-latency",
        default="7",
        help="The SDRAM for the demos: the line model's cycles to the first word, rand,"
        " or controller.",
    )
    group.addoption(
        "--latency-seed",
        type=int,
        default=0,
        help="The seed of the random latencies for the demos.",
    )
    group.addoption(
        "--board",
        action="store_true",
        help="Run the tests on the board (Tests/board), over its serial port. Without"
        " it, they're left out.",
    )
    group.addoption(
        "--seeds",
        type=int,
        default=100,
        help="The number of random programs compared with the ISS (default 100).",
    )


def pytest_generate_tests(metafunc: pytest.Metafunc) -> None:
    if "random_seed" in metafunc.fixturenames:
        metafunc.parametrize("random_seed", range(metafunc.config.getoption("seeds")))


def pytest_collection_modifyitems(items: list[pytest.Item]) -> None:
    """The tests marked slow first, each followed by a fast test. With one test sent at
    a time (--maxschedchunk 1), every worker starts with its two first tests, so each
    slow test starts at once, on its own worker."""
    slow = [i for i in items if i.get_closest_marker("slow")]
    fast = [i for i in items if not i.get_closest_marker("slow")]
    start = [t for pair in zip(slow, fast) for t in pair]
    items[:] = start + fast[len(slow) :]
