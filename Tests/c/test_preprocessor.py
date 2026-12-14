"""The preprocessor tests in preprocessor/: b32cc -E against gcc -E.

gcc -E's output is stored in NAME.expected by `fpgc c expect -E`. The two outputs
differ in their spaces and line breaks, so they are compared as lists of tokens.
A test whose first line is `// error: TEXT` must make b32cc -E fail, with TEXT in
the error.
"""

import re
import subprocess
from pathlib import Path

import pytest

from fpgc.c import B32CC, ERROR_TEST

TESTS = Path(__file__).parent / "preprocessor"

# A C token, roughly: a string or character constant with its prefix, a number,
# a name, or a punctuator (the longest first). Any other character is a token too.
PUNCTUATOR = r"%:%:|\.\.\.|<<=|>>=|->|\+\+|--|<<|>>|<=|>=|==|!=|&&|\|\||[-+*/%&|^]=|##|<:|:>|<%|%>|%:|."
TOKEN = re.compile(
    r"""\s+|(?P<token>(?:u8|[uUL])?"(?:\\.|[^"\\\n])*"|[uUL]?'(?:\\.|[^'\\\n])*'"""
    rf"""|\.?[0-9](?:[eEpP][+-]|[.\w])*|\w+|{PUNCTUATOR})"""
)


def tokens(text: str) -> list[str]:
    return [m["token"] for m in TOKEN.finditer(text) if m["token"]]


@pytest.mark.parametrize("test", sorted(TESTS.glob("*.c")), ids=lambda t: t.stem)
def test_preprocessor(test: Path) -> None:
    result = subprocess.run(
        [B32CC.absolute(), "-E", test.name],
        capture_output=True,
        text=True,
        cwd=TESTS,  # as gcc ran, so that __FILE__ is the same
        check=False,
    )
    first_line = test.read_text().partition("\n")[0]
    if first_line.startswith(ERROR_TEST):
        assert result.returncode != 0
        assert first_line.removeprefix(ERROR_TEST) in result.stderr
        return
    assert result.returncode == 0, result.stderr
    expected = test.with_suffix(".expected").read_text()
    assert tokens(result.stdout) == tokens(expected)
