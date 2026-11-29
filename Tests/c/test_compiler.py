"""Tests for the B32P4 C compiler: C source to a running binary in b32sim."""

import subprocess
from pathlib import Path
from tempfile import TemporaryDirectory

import pytest

from b32asm.assembler import assemble
from b32sim.sim import ROM_BASE, Machine

REPO = Path(__file__).resolve().parents[2]
CPROC = REPO / "build/c/cproc/cproc"
QBE = REPO / "build/c/qbe/qbe"
CRT0 = REPO / "Software/C/crt0.asm"


@pytest.fixture(scope="session", autouse=True)
def build_tools() -> None:
    """The C tools are built with make, like every vendored C project."""
    for tool in (CPROC, QBE):
        if not tool.is_file():
            subprocess.run(
                ["make", "-C", REPO / f"Toolchain/{tool.parent.name}"],
                check=True,
                capture_output=True,
            )


def compile_c(source: str) -> bytes:
    """Compile C into a binary image that starts at the boot ROM."""
    with TemporaryDirectory() as tmp:
        work = Path(tmp)
        src = work / "program.c"
        preprocessed = work / "program.i"
        ir = work / "program.qbe"
        asm = work / "program.s"
        src.write_text(source)

        with preprocessed.open("wb") as out:
            subprocess.run(
                ["cpp", "-P", src], check=True, stdout=out, stderr=subprocess.PIPE
            )
        subprocess.run(
            [CPROC, "-t", "b32p4", "-o", ir, preprocessed],
            check=True,
            capture_output=True,
        )
        subprocess.run(
            [QBE, "-t", "b32p4", "-o", asm, ir], check=True, capture_output=True
        )
        return assemble(CRT0.read_text() + asm.read_text(), ROM_BASE).to_bytes()


def result(source: str) -> int:
    """Compile, run from reset until halt, and return main's result in r1."""
    machine = Machine(strict=True)
    machine.load(ROM_BASE, compile_c(source))
    machine.run(max_steps=10_000)
    assert machine.halted
    assert machine.err_status == 0
    return machine.regs[1]


@pytest.mark.parametrize(
    ("source", "expected"),
    [
        ("int main(void) { return 37; }", 37),
        ("int main(void) { int x = 7; int y = 9; return x * y - 6; }", 57),
        (
            """int add(int a, int b) { return a + b; }
int main(void) { return add(2, 3); }""",
            5,
        ),
        (
            """int g = 5;
const char msg[] = "hi";
int main(void) { return g + msg[0]; }""",
            109,
        ),
        (
            """int main(void) {
    int sum = 0;
    for (int i = 1; i <= 10; i++) sum += i;
    return sum;
}""",
            55,
        ),
        (
            """int fact(int n) { return n <= 1 ? 1 : n * fact(n - 1); }
int main(void) { return fact(5); }""",
            120,
        ),
        ("int main(void) { char a[3] = {1, 2, 3}; return a[0] + a[2]; }", 4),
        (
            """struct P { int x; int y; };
int main(void) { struct P p = {3, 4}; return p.x + p.y; }""",
            7,
        ),
        ("int main(void) { int x = 6; int *p = &x; return *p; }", 6),
    ],
)
def test_c_program(source: str, expected: int) -> None:
    assert result(source) == expected
