"""The C test programs in programs/, one folder per topic.

Each program is compiled with b32cc and libc and run on b32emu. Its status and output
must equal gcc -m32's, stored in NAME.expected by `fpgc c expect`. A program is a C
file, or a folder of C files compiled one by one and linked together. A program
whose first line is `// error: TEXT` must fail to build, with TEXT in the error.

The tools must be built first: `fpgc test` and `fpgc check` build them.
"""

import re
from pathlib import Path

import pytest

from fpgc.c import ERROR_TEST, BuildError, compile_program, run_on_emu

PROGRAMS = Path(__file__).parent / "programs"

# The slowest program needs about a billion instructions
MAX_STEPS = 2_000_000_000

# The programs that need more than 300 million instructions
SLOW = {
    "floating-point/printf_fp",
    "libc/qs_nomem",
    "math/10_erf_gamma",
    "math/12_long_double",
}


def name(test: Path) -> str:
    return f"{test.parent.name}/{test.stem}"


def all_tests() -> list[Path]:
    return sorted(
        test
        for topic in PROGRAMS.iterdir()
        for test in topic.iterdir()
        if test.name != "inc" and (test.is_dir() or test.suffix == ".c")
    )


@pytest.mark.parametrize(
    "test",
    [
        pytest.param(
            test, id=name(test), marks=[pytest.mark.slow] if name(test) in SLOW else []
        )
        for test in all_tests()
    ],
)
def test_program(test: Path, tmp_path: Path) -> None:
    sources = sorted(test.glob("*.c")) if test.is_dir() else [test]
    first_line = sources[0].read_text(errors="replace").partition("\n")[0]
    if first_line.startswith(ERROR_TEST):
        message = first_line.removeprefix(ERROR_TEST)
        with pytest.raises(BuildError, match=re.escape(message)):
            compile_program(sources, tmp_path)
        return
    result = run_on_emu(compile_program(sources, tmp_path), MAX_STEPS)
    assert not result.error
    status = f"status {result.status & 0xFF}\n".encode()
    assert status + result.output == test.with_suffix(".expected").read_bytes()
