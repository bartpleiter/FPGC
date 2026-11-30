"""B32P4 instruction-set simulator (ISS).

It executes one instruction per step,
and reports each retired instruction as a trace record.

Two modes:

- strict (default): every illegal case raises IllegalError, so tests catch bugs. So does
  reading a register that hasn't been written since the reset, which the ISA leaves
  undefined.
- hardware: illegal cases behave as the hardware does, and set the error register.
"""

from collections.abc import Callable
from dataclasses import dataclass, field
from enum import IntEnum
from typing import Protocol, runtime_checkable

from b32asm.isa import (
    ALU_OPS,
    ALU_ZEXT_OPS,
    BRANCH_OPS,
    MULDIV_OPS,
    READ_OPS,
    WRITE_OPS,
    Decoded,
    Opcode,
    decode,
    sext,
)
from b32sim.devices import BusError

MASK = 0xFFFFFFFF

# The memory map. Every other address is unmapped: an access to it is a bad address,
# whether the CPU or the device bridge finds it.
SDRAM_BASE, SDRAM_SIZE = 0x00000000, 64 << 20
ROM_BASE, ROM_SIZE = 0x04000000, 4 << 10
GPU_BASE, GPU_SIZE = 0x05000000, 8 << 14  # the FSX's eight memories, 16 KiB each
IO_BASE, IO_SIZE = 0xFFFF8000, 0x7F00  # the device registers, 256 bytes per device
CPU_IO_BASE, CPU_IO_SIZE = 0xFFFFFF00, 0x14

# CPU-internal I/O registers
PC_BACKUP_ADDR = CPU_IO_BASE + 0x0
SP_ADDR = CPU_IO_BASE + 0x4
ERR_STATUS_ADDR = CPU_IO_BASE + 0x8
ERR_PC_ADDR = CPU_IO_BASE + 0xC
INT_ENABLE_ADDR = CPU_IO_BASE + 0x10

STACK_DEPTH = 256
INTERRUPT_VECTOR = 0x4
NUM_INTERRUPTS = 6


class ErrorKind(IntEnum):
    """Kinds of illegal events. Flag bit = kind - 1 in ERR_STATUS."""

    ILLEGAL_INSTRUCTION = 1
    UNALIGNED_ACCESS = 2
    BAD_ADDRESS = 3
    BAD_JUMP_TARGET = 4
    STACK_OVERFLOW = 5
    STACK_UNDERFLOW = 6


class IllegalError(Exception):
    """An illegal case in strict mode. `kind` is None for simulator-only checks."""

    def __init__(self, kind: ErrorKind | None, pc: int, message: str) -> None:
        super().__init__(f"pc {pc:08x}: {message}")
        self.kind = kind
        self.pc = pc


class SimError(Exception):
    """Something the simulator can't model, such as fetching outside SDRAM and ROM."""


class Device(Protocol):
    """Word storage behind an address region. Offsets are word-aligned. `size` is the
    number of bytes the CPU reads. A device raises BusError for an access it doesn't
    take, which is a bad address."""

    def read_word(self, offset: int, size: int = 4) -> int: ...
    def write_word(self, offset: int, value: int, mask: int) -> None: ...


@runtime_checkable
class Clocked(Protocol):
    """A device with a clock and interrupts, such as the device bridge."""

    def tick(self) -> None: ...
    def reset(self) -> None: ...
    def interrupt_levels(self) -> int: ...


class Ram:
    """Word storage, allocated as it's written. Unwritten words read as 0."""

    def __init__(self) -> None:
        self.words: dict[int, int] = {}

    def read_word(self, offset: int, size: int = 4) -> int:
        return self.words.get(offset, 0)

    def write_word(self, offset: int, value: int, mask: int) -> None:
        old = self.words.get(offset, 0)
        self.words[offset] = (old & ~mask) | (value & mask)


class NullIo:
    """The I/O region without devices. Reads give 0, and writes are recorded."""

    def __init__(self) -> None:
        self.writes: list[tuple[int, int, int]] = []

    def read_word(self, offset: int, size: int = 4) -> int:
        return 0

    def write_word(self, offset: int, value: int, mask: int) -> None:
        self.writes.append((IO_BASE + offset, value, mask))


@dataclass
class Region:
    name: str
    base: int
    size: int
    device: Device
    writable: bool = True


@dataclass
class Retired:
    """What one step did. Formatted as one line of the retire trace."""

    pc: int
    word: int
    dreg: tuple[int, int] | None = None  # (register, value)
    write: tuple[int, int, int] | None = None  # (word address, data, byte enables)
    push: int | None = None
    pop: int | None = None
    redirect: int | None = None
    interrupt: int | None = None  # set when an interrupt was taken instead

    def __str__(self) -> str:
        parts = [f"{self.pc:08x} {self.word:08x}"]
        if self.interrupt is not None:
            parts.append(f"irq {self.interrupt}")
        if self.dreg is not None:
            parts.append(f"r{self.dreg[0]}={self.dreg[1]:08x}")
        if self.write is not None:
            parts.append(
                f"write {self.write[0]:08x}={self.write[1]:08x}/{self.write[2]:x}"
            )
        if self.push is not None:
            parts.append(f"push {self.push:08x}")
        if self.pop is not None:
            parts.append(f"pop {self.pop:08x}")
        if self.redirect is not None:
            parts.append(f"-> {self.redirect:08x}")
        return " ".join(parts)


def _signed(x: int) -> int:
    return x - (1 << 32) if x & 0x80000000 else x


def _trunc_div(n: int, d: int) -> int:
    """Division rounded toward zero."""
    q = abs(n) // abs(d)
    return -q if (n < 0) != (d < 0) else q


# The operations by mnemonic
ALU_FUNCTIONS: dict[str, Callable[[int, int], int]] = {
    "or": lambda a, b: a | b,
    "and": lambda a, b: a & b,
    "xor": lambda a, b: a ^ b,
    "add": lambda a, b: a + b,
    "sub": lambda a, b: a - b,
    "shiftl": lambda a, b: a << (b & 31),
    "shiftr": lambda a, b: a >> (b & 31),
    "not": lambda a, b: ~a,
    "slt": lambda a, b: int(_signed(a) < _signed(b)),
    "sltu": lambda a, b: int(a < b),
    "load": lambda a, b: b,
    "loadhi": lambda a, b: ((b & 0xFFFF) << 16) | (a & 0xFFFF),
    "shiftrs": lambda a, b: _signed(a) >> (b & 31),
}

MULDIV_FUNCTIONS: dict[str, Callable[[int, int], int]] = {
    "mults": lambda a, b: _signed(a) * _signed(b),
    "multu": lambda a, b: a * b,
    "multfp": lambda a, b: (_signed(a) * _signed(b)) >> 16,
    "divs": lambda a, b: _trunc_div(_signed(a), _signed(b)) if b else MASK,
    "divu": lambda a, b: a // b if b else MASK,
    "divfp": lambda a, b: _trunc_div(_signed(a) << 16, _signed(b)) if b else MASK,
    "mods": lambda a, b: (
        _signed(a) - _signed(b) * _trunc_div(_signed(a), _signed(b)) if b else a
    ),
    "modu": lambda a, b: a % b if b else a,
    "mulshi": lambda a, b: (_signed(a) * _signed(b)) >> 32,
    "multuhi": lambda a, b: (a * b) >> 32,
}

_ALU_BY_CODE = {ALU_OPS[name]: fn for name, fn in ALU_FUNCTIONS.items()}
_MULDIV_BY_CODE = {MULDIV_OPS[name]: fn for name, fn in MULDIV_FUNCTIONS.items()}
_BRANCH_CODES = set(BRANCH_OPS.values()) | {
    (0b000, 1),
    (0b100, 1),
}  # S ignored for eq/ne
# READ size code -> (bytes, sign-extend); WRITE size code -> bytes.
_READ_SIZES = {
    READ_OPS["read"]: (4, False),
    READ_OPS["readb"]: (1, True),
    READ_OPS["readbu"]: (1, False),
    READ_OPS["readh"]: (2, True),
    READ_OPS["readhu"]: (2, False),
}
_WRITE_SIZES = {WRITE_OPS["write"]: 4, WRITE_OPS["writeb"]: 1, WRITE_OPS["writeh"]: 2}


def branch_taken(cond: int, s: int, a: int, b: int) -> bool:
    if s:
        a, b = _signed(a), _signed(b)
    return {
        0b000: a == b,
        0b001: a > b,
        0b010: a >= b,
        0b100: a != b,
        0b101: a < b,
        0b110: a <= b,
    }[cond]


def read_value(word: int, address: int, size: int, signed: bool) -> int:
    """The value that a read of `size` bytes at an aligned `address` takes from the
    word that holds it, sign-extended or zero-extended."""
    shift = (address & 3) * 8
    value = (word >> shift) & ((1 << (8 * size)) - 1)
    return sext(value, 8 * size) & MASK if signed else value


def write_lanes(value: int, address: int, size: int) -> tuple[int, int]:
    """The data word and byte enables of a write of `size` bytes at an aligned
    `address`. The bytes outside the byte enables are 0."""
    shift = (address & 3) * 8
    enables = ((1 << size) - 1) << (address & 3)
    mask = sum(0xFF << (8 * i) for i in range(4) if enables >> i & 1)
    return (value << shift) & mask, enables


@dataclass
class Machine:
    """The architectural state of a B32P4"""

    strict: bool = True
    io: Device = field(default_factory=NullIo)
    gpu: Device | None = None  # the FSX's memories, usually a b32sim.fsx.Fsx

    def __post_init__(self) -> None:
        self.regs = [0] * 16
        self.stack = [0] * STACK_DEPTH
        # The error register is cleared at power-up, and isn't changed by a reset.
        self.err_flags = 0
        self.err_first = 0
        self.err_pc = 0
        self.regions = [
            Region("sdram", SDRAM_BASE, SDRAM_SIZE, Ram()),
            Region("io", IO_BASE, IO_SIZE, self.io),
            Region("rom", ROM_BASE, ROM_SIZE, Ram(), writable=False),
        ]
        if self.gpu is not None:
            self.regions.append(Region("gpu", GPU_BASE, GPU_SIZE, self.gpu))
        self._events: list[ErrorKind] = []
        self.reset()

    def reset(self) -> None:
        """Reset the CPU, as the reset input does (rule 2.25).

        The registers other than r0 are undefined: they keep their values, but strict
        mode treats a read of one that hasn't been written since as illegal. The stack
        keeps its contents, and the error register is kept. SDRAM is undefined after a
        reset; the ISS clears it, so a program can't depend on what was there.
        """
        self.written = 1  # bit n is set when register n has been written since reset
        self.pc = ROM_BASE
        self.sp = 0
        self.pc_backup = 0
        self.interrupts_enabled = False
        self.enabled_before_write = False  # see _interrupt_point
        self.int_id = 0
        self.pending = 0  # bit n-1 is set when interrupt n is pending
        self.halted = False
        self.regions[0].device = Ram()
        self._current_pc = self.pc
        self._levels = 0  # the interrupt levels of the devices, after the last step
        if isinstance(self.io, Clocked):
            self.io.reset()

    # ---- Loading and inspecting ----

    def load(self, address: int, image: bytes) -> None:
        """Put a binary image into memory (ROM included) before running."""
        for i in range(0, len(image), 4):
            word = int.from_bytes(image[i : i + 4].ljust(4, b"\0"), "little")
            found = self._find(address + i)
            if found is None:
                raise SimError(f"cannot load at unmapped address {address + i:08x}")
            region, offset = found
            region.device.write_word(offset, word, MASK)

    def read_word(self, address: int) -> int:
        """Read a word without side effects, for tests and debugging."""
        found = self._find(address)
        if found is None:
            raise SimError(f"unmapped address {address:08x}")
        region, offset = found
        return region.device.read_word(offset)

    @property
    def err_status(self) -> int:
        return self.err_flags | (self.err_first << 8)

    def request_interrupt(self, number: int) -> None:
        """A rising edge on interrupt input `number` (1 to NUM_INTERRUPTS)."""
        if not 1 <= number <= NUM_INTERRUPTS:
            raise ValueError(f"no interrupt {number}")
        self.pending |= 1 << (number - 1)

    # ---- Running ----

    def run(self, max_steps: int = 1_000_000) -> list[Retired]:
        """Step until a HALT retires. Returns the retire trace."""
        trace = []
        for _ in range(max_steps):
            trace.append(self.step())
            if self.halted:
                return trace
        raise SimError(f"no HALT within {max_steps} steps")

    def step(self) -> Retired:
        """Execute one instruction, or take an interrupt instead of it. Then the devices
        get one tick, and a rising interrupt level makes that interrupt pending."""
        r = self._step()
        if isinstance(self.io, Clocked):
            self.io.tick()
            levels = self.io.interrupt_levels()
            self.pending |= levels & ~self._levels
            self._levels = levels
        return r

    def _step(self) -> Retired:
        pc = self.pc
        word = self._fetch(pc)
        ins = decode(word)
        self._events = []
        self._current_pc = pc
        r = Retired(pc, word)
        if not ins.unused_ok:
            what = "not all ones" if ins.opcode == Opcode.HALT else "unused bits not 0"
            self._illegal(None, f"{ins.opcode.name}: {what}")

        target = self._redirect_target(ins, pc)
        interrupt = target is not None and self._interrupt_point()
        self.enabled_before_write = False
        if interrupt:
            return self._take_interrupt(r)

        self.pc = (pc + 4) & MASK
        self._execute(ins, r)
        if target is not None:
            self.pc = r.redirect = self._jump_target(target)

        if self._events:
            self.err_flags |= sum(1 << (k - 1) for k in set(self._events))
            if not self.err_first:
                self.err_first, self.err_pc = min(self._events), pc
        return r

    # ---- Control flow and interrupts ----

    def _redirect_target(self, ins: Decoded, pc: int) -> int | None:
        """The target of a jump, taken branch or halt; None for other instructions."""
        op = ins.opcode
        if op == Opcode.JUMP:
            c27 = ins["c27"]
            return pc + sext(c27, 27) if ins["o"] else c27
        if op == Opcode.JUMPR:
            target = self._reg(ins["b"]) + sext(ins["c16"], 16)
            return target + pc if ins["o"] else target
        if op == Opcode.BRANCH:
            cond, s = ins["cond"], ins["s"]
            if (cond, s) not in _BRANCH_CODES:
                return None  # reserved: handled as an illegal instruction in _execute
            a, b = self._reg(ins["a"]), self._reg(ins["b"])
            return pc + sext(ins["c16"], 16) if branch_taken(cond, s, a, b) else None
        if op == Opcode.HALT:
            return pc
        return None

    def _interrupt_point(self) -> bool:
        # The instruction right after a write to INT_ENABLE may still use the old value.
        enabled = self.interrupts_enabled or self.enabled_before_write
        return bool(self.pending) and enabled

    def _take_interrupt(self, r: Retired) -> Retired:
        number = (self.pending & -self.pending).bit_length()  # lowest number first
        self.pending &= ~(1 << (number - 1))
        self.pc_backup = r.pc
        self.interrupts_enabled = False
        self.int_id = number
        self.pc = INTERRUPT_VECTOR
        r.interrupt = number
        r.redirect = INTERRUPT_VECTOR
        return r

    def _jump_target(self, target: int) -> int:
        target &= MASK
        if target % 4 or not self._is_code(target):
            self._illegal(ErrorKind.BAD_JUMP_TARGET, f"jump target {target:08x}")
        return target & ~3

    @staticmethod
    def _is_code(address: int) -> bool:
        return (SDRAM_BASE <= address < SDRAM_BASE + SDRAM_SIZE) or (
            ROM_BASE <= address < ROM_BASE + ROM_SIZE
        )

    def _fetch(self, pc: int) -> int:
        if not self._is_code(pc):
            raise SimError(f"fetch from {pc:08x}, outside SDRAM and ROM")
        found = self._find(pc)
        assert found is not None
        region, offset = found
        return region.device.read_word(offset)

    # ---- Execution ----

    def _execute(self, ins: Decoded, r: Retired) -> None:
        op = ins.opcode
        if op in (Opcode.ARITH, Opcode.ARITHC, Opcode.ARITHM, Opcode.ARITHMC):
            self._arith(ins, r)
        elif op == Opcode.BRANCH:
            if (ins["cond"], ins["s"]) not in _BRANCH_CODES:
                self._illegal(
                    ErrorKind.ILLEGAL_INSTRUCTION, "reserved branch condition"
                )
        elif op == Opcode.SAVPC:
            self._write_reg(ins["d"], (r.pc + sext(ins["c16"], 16)) & MASK, r)
        elif op == Opcode.RETI:
            self.interrupts_enabled = True
            self.pc = r.redirect = self._jump_target(self.pc_backup)
        elif op == Opcode.INTID:
            self._write_reg(ins["d"], self.int_id, r)
        elif op == Opcode.PUSH:
            if self.sp == STACK_DEPTH - 1:
                self._illegal(ErrorKind.STACK_OVERFLOW, "push on a full stack")
            r.push = self.stack[self.sp] = self._reg(ins["b"])
            self.sp = (self.sp + 1) % STACK_DEPTH
        elif op == Opcode.POP:
            if self.sp == 0:
                self._illegal(ErrorKind.STACK_UNDERFLOW, "pop on an empty stack")
            self.sp = (self.sp - 1) % STACK_DEPTH
            r.pop = self.stack[self.sp]
            self._write_reg(ins["d"], r.pop, r)
        elif op == Opcode.READ:
            self._read(ins, r)
        elif op == Opcode.WRITE:
            self._write(ins, r)
        elif op == Opcode.CCACHE:
            # The ISS has no caches. CCACHE redirects to PC + 4 (rule 2.13), so that the
            # next instruction is fetched again, which the trace shows.
            r.redirect = self.pc
        elif op in (Opcode.JUMP, Opcode.JUMPR, Opcode.HALT):
            self.halted = op == Opcode.HALT

    def _arith(self, ins: Decoded, r: Retired) -> None:
        op = ins["op"]
        alu = ins.opcode in (Opcode.ARITH, Opcode.ARITHC)
        table = _ALU_BY_CODE if alu else _MULDIV_BY_CODE
        if op not in table:
            self._illegal(ErrorKind.ILLEGAL_INSTRUCTION, f"reserved operation {op:04b}")
            return
        # load doesn't use A, and not doesn't use B.
        a = 0 if alu and op == ALU_OPS["load"] else self._reg(ins["a"])
        if ins.opcode == Opcode.ARITH and op == ALU_OPS["not"]:
            b = 0
        elif ins.opcode in (Opcode.ARITH, Opcode.ARITHM):
            b = self._reg(ins["b"])
        elif ins.opcode == Opcode.ARITHC and op in ALU_ZEXT_OPS:
            b = ins["c16"]
        else:
            b = sext(ins["c16"], 16) & MASK
        self._write_reg(ins["d"], table[op](a, b) & MASK, r)

    def _reg(self, n: int) -> int:
        """Read register n, which must have been written since the reset."""
        if not self.written >> n & 1:
            self._illegal(None, f"r{n} is read before it's written")
        return self.regs[n]

    def _write_reg(self, d: int, value: int, r: Retired) -> None:
        if d != 0:
            self.regs[d] = value
            self.written |= 1 << d
            r.dreg = (d, value)

    # ---- Memory ----

    def _read(self, ins: Decoded, r: Retired) -> None:
        if ins["size"] not in _READ_SIZES:
            self._illegal(
                ErrorKind.ILLEGAL_INSTRUCTION, f"reserved read size {ins['size']:04b}"
            )
            return
        size, signed = _READ_SIZES[ins["size"]]
        address = self._address(ins, size)
        word = self._read_word(address, size)
        self._write_reg(ins["d"], read_value(word, address, size, signed), r)

    def _write(self, ins: Decoded, r: Retired) -> None:
        if ins["size"] not in _WRITE_SIZES:
            self._illegal(
                ErrorKind.ILLEGAL_INSTRUCTION, f"reserved write size {ins['size']:04b}"
            )
            return
        size = _WRITE_SIZES[ins["size"]]
        address = self._address(ins, size)
        data, enables = write_lanes(self._reg(ins["b"]), address, size)
        mask = sum(0xFF << (8 * i) for i in range(4) if enables >> i & 1)
        r.write = (address & ~3, data, enables)
        self._write_word(address & ~3, data, mask)

    def _address(self, ins: Decoded, size: int) -> int:
        address = (self._reg(ins["a"]) + sext(ins["c16"], 16)) & MASK
        if address % size:
            self._illegal(
                ErrorKind.UNALIGNED_ACCESS, f"{size}-byte access at {address:08x}"
            )
            address &= ~(size - 1)
        return address

    def _find(self, address: int) -> tuple[Region, int] | None:
        for region in self.regions:
            if region.base <= address < region.base + region.size:
                return region, (address - region.base) & ~3
        return None

    def _read_word(self, address: int, size: int) -> int:
        if CPU_IO_BASE <= address < CPU_IO_BASE + CPU_IO_SIZE:
            return self._cpu_io_read(address, size)
        found = self._find(address)
        if found is None:
            self._illegal(ErrorKind.BAD_ADDRESS, f"read from unmapped {address:08x}")
            return 0
        region, offset = found
        try:
            return region.device.read_word(offset, size)
        except BusError as e:
            self._illegal(ErrorKind.BAD_ADDRESS, f"read from {address:08x}: {e}")
            return 0

    def _write_word(self, address: int, data: int, mask: int) -> None:
        if CPU_IO_BASE <= address < CPU_IO_BASE + CPU_IO_SIZE:
            self._cpu_io_write(address, data, mask)
            return
        found = self._find(address)
        if found is None:
            self._illegal(ErrorKind.BAD_ADDRESS, f"write to unmapped {address:08x}")
            return
        region, offset = found
        if not region.writable:
            self._illegal(
                ErrorKind.BAD_ADDRESS, f"write to {region.name} at {address:08x}"
            )
            return
        try:
            region.device.write_word(offset, data, mask)
        except BusError as e:
            self._illegal(ErrorKind.BAD_ADDRESS, f"write to {address:08x}: {e}")

    def _cpu_io_read(self, address: int, size: int) -> int:
        values = {
            PC_BACKUP_ADDR: self.pc_backup,
            SP_ADDR: self.sp,
            ERR_STATUS_ADDR: self.err_status,
            ERR_PC_ADDR: self.err_pc,
            INT_ENABLE_ADDR: int(self.interrupts_enabled),
        }
        if size != 4 or address not in values:
            self._illegal(ErrorKind.BAD_ADDRESS, f"read from CPU I/O {address:08x}")
            return 0
        return values[address]

    def _cpu_io_write(self, address: int, data: int, mask: int) -> None:
        writable = (PC_BACKUP_ADDR, SP_ADDR, ERR_STATUS_ADDR, INT_ENABLE_ADDR)
        if mask != MASK or address not in writable:
            self._illegal(ErrorKind.BAD_ADDRESS, f"write to CPU I/O {address:08x}")
            return
        if address == PC_BACKUP_ADDR:
            self.pc_backup = data
        elif address == SP_ADDR:
            self.sp = data & (STACK_DEPTH - 1)
        elif address == ERR_STATUS_ADDR:
            self.err_flags = self.err_first = self.err_pc = 0
        else:
            self.enabled_before_write = self.interrupts_enabled
            self.interrupts_enabled = bool(data & 1)

    # ---- Illegal cases ----

    def _illegal(self, kind: ErrorKind | None, message: str) -> None:
        """In strict mode, stop. In hardware mode, remember the event and carry on."""
        if self.strict:
            raise IllegalError(kind, self._current_pc, message)
        if kind is not None:
            self._events.append(kind)
