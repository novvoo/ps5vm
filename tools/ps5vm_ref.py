import argparse
import struct
from dataclasses import dataclass
from pathlib import Path


MAGIC = b"P5A0"
VERSION = 1
DATA_BASE = 0x00200000
HEAP_BASE = 0x00400000
HEAP_SIZE = 0x00400000


def u32(x: int) -> bytes:
    return struct.pack("<I", x & 0xFFFFFFFF)


def u64(x: int) -> bytes:
    return struct.pack("<Q", x & 0xFFFFFFFFFFFFFFFF)


def read_u32(b: bytes, off: int) -> int:
    return struct.unpack_from("<I", b, off)[0]


def read_u64(b: bytes, off: int) -> int:
    return struct.unpack_from("<Q", b, off)[0]


@dataclass
class FormatA:
    entry_pc: int
    code: bytes
    data: bytes


def parse_format_a(p: Path) -> FormatA:
    b = p.read_bytes()
    if len(b) < 24:
        raise ValueError("file too small")
    if b[0:4] != MAGIC:
        raise ValueError("bad magic")
    ver = read_u32(b, 4)
    if ver != VERSION:
        raise ValueError("unsupported version")
    entry = read_u64(b, 8)
    code_size = read_u32(b, 16)
    data_size = read_u32(b, 20)
    if len(b) < 24 + code_size + data_size:
        raise ValueError("truncated file")
    code = b[24 : 24 + code_size]
    data = b[24 + code_size : 24 + code_size + data_size]
    if entry >= len(code):
        raise ValueError("entry out of range")
    return FormatA(entry, code, data)


def tokenize(line: str) -> list[str]:
    out: list[str] = []
    cur = ""
    in_str = False
    for c in line:
        if c == '"':
            in_str = not in_str
            cur += c
            continue
        if not in_str and c in " \t,":
            if cur:
                out.append(cur)
                cur = ""
            continue
        cur += c
    if cur:
        out.append(cur)
    return out


def parse_string_literal(tok: str) -> bytes:
    tok = tok.strip()
    if len(tok) < 2 or tok[0] != '"' or tok[-1] != '"':
        raise ValueError("bad string literal")
    inner = tok[1:-1]
    out = bytearray()
    i = 0
    while i < len(inner):
        c = inner[i]
        if c == "\\" and i + 1 < len(inner):
            n = inner[i + 1]
            if n == "n":
                out.append(0x0A)
                i += 2
                continue
            if n == "r":
                out.append(0x0D)
                i += 2
                continue
            if n == "t":
                out.append(0x09)
                i += 2
                continue
            if n == "\\":
                out.append(0x5C)
                i += 2
                continue
            if n == '"':
                out.append(0x22)
                i += 2
                continue
        out.append(ord(c))
        i += 1
    return bytes(out)


def parse_reg(tok: str) -> int:
    t = tok.strip()
    if len(t) < 2 or t[0].lower() != "r":
        raise ValueError("bad reg")
    v = int(t[1:], 10)
    if v < 0 or v > 7:
        raise ValueError("bad reg")
    return v


def parse_imm(tok: str) -> int:
    t = tok.strip()
    base = 16 if t.lower().startswith("0x") else 10
    return int(t, base)


def assemble_text(text: str) -> tuple[int, bytes, bytes]:
    sec = "text"
    code = bytearray()
    data = bytearray()
    labels: dict[str, int] = {}
    fixups: list[tuple[str, str, int]] = []
    entry_label: str | None = None

    def define(name: str, value: int):
        if name in labels:
            raise ValueError(f"duplicate label: {name}")
        labels[name] = value

    def emit_u64_or_label(seg: str, tok: str, buf: bytearray):
        try:
            imm = parse_imm(tok)
            buf += u64(imm)
        except Exception:
            at = len(buf)
            buf += b"\x00" * 8
            fixups.append((seg, tok.strip(), at))

    for raw in text.splitlines():
        line = raw.split("#", 1)[0].strip()
        if not line:
            continue
        if line == ".text":
            sec = "text"
            continue
        if line == ".data":
            sec = "data"
            continue
        if line.startswith(".entry"):
            tok = tokenize(line)
            if len(tok) != 2:
                raise ValueError("bad .entry")
            entry_label = tok[1].strip()
            continue
        if line.endswith(":"):
            name = line[:-1].strip()
            if sec == "text":
                define(name, len(code))
            else:
                define(name, DATA_BASE + len(data))
            continue

        tok = tokenize(line)
        op = tok[0].lower()
        if sec == "data":
            if op in (".ascii", ".asciiz"):
                if len(tok) != 2:
                    raise ValueError("bad .ascii")
                s = parse_string_literal(tok[1])
                data += s
                if op == ".asciiz":
                    data.append(0)
                continue
            if op == ".u64":
                if len(tok) != 2:
                    raise ValueError("bad .u64")
                emit_u64_or_label("data", tok[1], data)
                continue
            raise ValueError("unknown data directive")

        if op == "nop":
            code.append(0x00)
        elif op == "movi":
            if len(tok) != 3:
                raise ValueError("bad movi")
            code.append(0x01)
            code.append(parse_reg(tok[1]))
            emit_u64_or_label("code", tok[2], code)
        elif op == "add":
            if len(tok) != 3:
                raise ValueError("bad add")
            code.append(0x02)
            code.append(parse_reg(tok[1]))
            code.append(parse_reg(tok[2]))
        elif op == "mov":
            if len(tok) != 3:
                raise ValueError("bad mov")
            code.append(0x08)
            code.append(parse_reg(tok[1]))
            code.append(parse_reg(tok[2]))
        elif op == "sub":
            if len(tok) != 3:
                raise ValueError("bad sub")
            code.append(0x09)
            code.append(parse_reg(tok[1]))
            code.append(parse_reg(tok[2]))
        elif op == "xor":
            if len(tok) != 3:
                raise ValueError("bad xor")
            code.append(0x0A)
            code.append(parse_reg(tok[1]))
            code.append(parse_reg(tok[2]))
        elif op == "load":
            if len(tok) != 3:
                raise ValueError("bad load")
            code.append(0x03)
            code.append(parse_reg(tok[1]))
            code.append(parse_reg(tok[2]))
        elif op == "store":
            if len(tok) != 3:
                raise ValueError("bad store")
            code.append(0x04)
            code.append(parse_reg(tok[1]))
            code.append(parse_reg(tok[2]))
        elif op == "load8":
            if len(tok) != 3:
                raise ValueError("bad load8")
            code.append(0x10)
            code.append(parse_reg(tok[1]))
            code.append(parse_reg(tok[2]))
        elif op == "store8":
            if len(tok) != 3:
                raise ValueError("bad store8")
            code.append(0x11)
            code.append(parse_reg(tok[1]))
            code.append(parse_reg(tok[2]))
        elif op == "syscall":
            if len(tok) != 2:
                raise ValueError("bad syscall")
            code.append(0x05)
            code += u32(parse_imm(tok[1]))
        elif op == "jmp":
            if len(tok) != 2:
                raise ValueError("bad jmp")
            code.append(0x06)
            code += u32(parse_imm(tok[1]) & 0xFFFFFFFF)
        elif op == "jz":
            if len(tok) != 3:
                raise ValueError("bad jz")
            code.append(0x07)
            code.append(parse_reg(tok[1]))
            code += u32(parse_imm(tok[2]) & 0xFFFFFFFF)
        elif op == "halt":
            code.append(0xFF)
        else:
            raise ValueError("unknown opcode")

    for seg, name, at in fixups:
        if name not in labels:
            raise ValueError(f"unknown label: {name}")
        v = labels[name]
        if seg == "code":
            code[at : at + 8] = u64(v)
        else:
            data[at : at + 8] = u64(v)

    entry_found = False
    if entry_label:
        if entry_label not in labels:
            raise ValueError("missing entry")
        entry = labels[entry_label]
        entry_found = True
    elif "main" in labels:
        entry = labels["main"]
        entry_found = True
    else:
        entry = 0
    if not entry_found:
        raise ValueError("missing entry")
    return entry, bytes(code), bytes(data)


def write_format_a(out: Path, entry: int, code: bytes, data: bytes):
    b = bytearray()
    b += MAGIC
    b += u32(VERSION)
    b += u64(entry)
    b += u32(len(code))
    b += u32(len(data))
    b += code
    b += data
    out.write_bytes(bytes(b))


class AddressSpace:
    def __init__(self):
        self.regions: list[tuple[int, int, bytearray]] = []

    def map(self, base: int, size: int) -> bytearray:
        for b, s, _ in self.regions:
            if not (base + size <= b or base >= b + s):
                raise ValueError("overlap")
        buf = bytearray(size)
        self.regions.append((base, size, buf))
        self.regions.sort(key=lambda x: x[0])
        return buf

    def slice(self, addr: int, size: int) -> memoryview:
        for b, s, buf in self.regions:
            if addr >= b and addr + size <= b + s:
                off = addr - b
                return memoryview(buf)[off : off + size]
        raise ValueError("fault")


def resolve_guest_path(root: Path, guest_path: str) -> Path | None:
    p = guest_path
    if not p:
        return None
    if p.startswith("/"):
        p = p[1:]
    rel = Path(p)
    if rel.is_absolute():
        return None
    try:
        abs_path = (root / rel).resolve()
        root_abs = root.resolve()
    except Exception:
        return None
    try:
        abs_path.relative_to(root_abs)
    except Exception:
        return None
    return abs_path


def run_format_a(fmt: FormatA, *, seed: int = 1, root: Path | None = None) -> int:
    aspace = AddressSpace()
    code_base = 0x00100000
    data_base = DATA_BASE
    stack_base = 0x00300000
    stack_size = 0x00020000
    heap_base = HEAP_BASE
    heap_size = HEAP_SIZE

    aspace.map(code_base, max(0x1000, (len(fmt.code) + 0xFFF) & ~0xFFF))[:] = fmt.code
    aspace.map(data_base, max(0x1000, (len(fmt.data) + 0xFFF) & ~0xFFF))[:] = fmt.data
    aspace.map(stack_base, stack_size)
    aspace.map(heap_base, heap_size)

    r = [0] * 8
    pc = fmt.entry_pc
    rng = seed if seed else 1
    now_ns = 0
    heap_brk = heap_base
    files: dict[int, object] = {}
    next_fh = 0

    def rand_u64() -> int:
        nonlocal rng
        x = rng & 0xFFFFFFFFFFFFFFFF
        x ^= (x >> 12) & 0xFFFFFFFFFFFFFFFF
        x ^= (x << 25) & 0xFFFFFFFFFFFFFFFF
        x ^= (x >> 27) & 0xFFFFFFFFFFFFFFFF
        rng = x
        return (x * 2685821657736338717) & 0xFFFFFFFFFFFFFFFF

    steps = 0
    while True:
        steps += 1
        if steps > 50_000_000:
            raise RuntimeError("instruction limit reached")
        now_ns = (now_ns + 50) & 0xFFFFFFFFFFFFFFFF
        op = fmt.code[pc]
        pc += 1
        if op == 0x00:
            continue
        if op == 0x01:
            reg = fmt.code[pc]
            pc += 1
            imm = read_u64(fmt.code, pc)
            pc += 8
            r[reg] = imm
            continue
        if op == 0x02:
            dst = fmt.code[pc]
            src = fmt.code[pc + 1]
            pc += 2
            r[dst] = (r[dst] + r[src]) & 0xFFFFFFFFFFFFFFFF
            continue
        if op == 0x03:
            dst = fmt.code[pc]
            areg = fmt.code[pc + 1]
            pc += 2
            addr = r[areg]
            r[dst] = read_u64(aspace.slice(addr, 8), 0)
            continue
        if op == 0x04:
            src = fmt.code[pc]
            areg = fmt.code[pc + 1]
            pc += 2
            addr = r[areg]
            aspace.slice(addr, 8)[:] = u64(r[src])
            continue
        if op == 0x08:
            dst = fmt.code[pc]
            src = fmt.code[pc + 1]
            pc += 2
            r[dst] = r[src]
            continue
        if op == 0x09:
            dst = fmt.code[pc]
            src = fmt.code[pc + 1]
            pc += 2
            r[dst] = (r[dst] - r[src]) & 0xFFFFFFFFFFFFFFFF
            continue
        if op == 0x0A:
            dst = fmt.code[pc]
            src = fmt.code[pc + 1]
            pc += 2
            r[dst] = (r[dst] ^ r[src]) & 0xFFFFFFFFFFFFFFFF
            continue
        if op == 0x10:
            dst = fmt.code[pc]
            areg = fmt.code[pc + 1]
            pc += 2
            addr = r[areg]
            r[dst] = aspace.slice(addr, 1)[0]
            continue
        if op == 0x11:
            src = fmt.code[pc]
            areg = fmt.code[pc + 1]
            pc += 2
            addr = r[areg]
            aspace.slice(addr, 1)[:] = bytes([r[src] & 0xFF])
            continue
        if op == 0x05:
            sid = read_u32(fmt.code, pc)
            pc += 4
            r[6] = 0
            if sid == 1:
                ptr = r[0]
                ln = r[1]
                b = bytes(aspace.slice(ptr, ln))
                print(b.decode("utf-8", "replace"), end="")
                r[0] = ln
                continue
            if sid == 2:
                return int(r[0] & 0x7FFFFFFF)
            if sid == 3:
                r[0] = now_ns
                continue
            if sid == 4:
                r[0] = rand_u64()
                continue
            if sid == 10:
                path = bytes(aspace.slice(r[0], r[1])).decode("utf-8", "replace")
                flags = r[2]
                rp = resolve_guest_path(root or Path.cwd(), path)
                if rp is None:
                    r[0] = 0xFFFFFFFFFFFFFFFF
                    r[6] = 13
                    continue
                writable = (flags & 1) != 0
                readable = (not writable) or ((flags & 16) != 0)
                create = (flags & 2) != 0
                mode = "rb" if readable and not writable and not create else "r+b"
                if writable or create:
                    if flags & 4:
                        mode = "w+b" if readable else "wb"
                    elif flags & 8:
                        mode = "a+b" if readable else "ab"
                    else:
                        mode = "r+b" if readable else "wb"
                try:
                    f = open(rp, mode)
                except FileNotFoundError:
                    r[0] = 0xFFFFFFFFFFFFFFFF
                    r[6] = 2
                    continue
                except PermissionError:
                    r[0] = 0xFFFFFFFFFFFFFFFF
                    r[6] = 13
                    continue
                files[next_fh] = f
                r[0] = next_fh
                next_fh += 1
                continue
            if sid == 11:
                h = int(r[0])
                if h not in files:
                    r[0] = 0xFFFFFFFFFFFFFFFF
                    r[6] = 9
                    continue
                ln = int(r[2])
                b = files[h].read(ln)
                aspace.slice(r[1], len(b))[:] = b
                r[0] = len(b)
                continue
            if sid == 12:
                h = int(r[0])
                if h not in files:
                    r[0] = 0xFFFFFFFFFFFFFFFF
                    r[6] = 9
                    continue
                ln = int(r[2])
                b = bytes(aspace.slice(r[1], ln))
                files[h].write(b)
                files[h].flush()
                r[0] = ln
                continue
            if sid == 13:
                h = int(r[0])
                if h not in files:
                    r[0] = 0xFFFFFFFFFFFFFFFF
                    r[6] = 9
                    continue
                files[h].close()
                del files[h]
                r[0] = 0
                continue
            if sid == 14:
                h = int(r[0])
                if h not in files:
                    r[0] = 0xFFFFFFFFFFFFFFFF
                    r[6] = 9
                    continue
                off = struct.unpack("<q", struct.pack("<Q", r[1] & 0xFFFFFFFFFFFFFFFF))[0]
                wh = int(r[2])
                w = 0 if wh == 0 else 1 if wh == 1 else 2 if wh == 2 else -1
                if w < 0:
                    r[0] = 0xFFFFFFFFFFFFFFFF
                    r[6] = 22
                    continue
                files[h].seek(off, w)
                r[0] = files[h].tell()
                continue
            if sid == 20:
                size = int(r[0])
                if size <= 0:
                    r[0] = heap_brk
                    continue
                aligned = (size + 15) & ~15
                if heap_brk + aligned > heap_base + heap_size:
                    r[0] = 0xFFFFFFFFFFFFFFFF
                    r[6] = 12
                    continue
                out = heap_brk
                heap_brk += aligned
                r[0] = out
                continue
            r[0] = 0xFFFFFFFFFFFFFFFF
            r[6] = 95
            continue
        if op == 0x06:
            rel = struct.unpack_from("<i", fmt.code, pc)[0]
            pc += 4
            pc = pc + rel
            continue
        if op == 0x07:
            reg = fmt.code[pc]
            rel = struct.unpack_from("<i", fmt.code, pc + 1)[0]
            pc += 5
            if r[reg] == 0:
                pc = pc + rel
            continue
        if op == 0xFF:
            return 0
        raise RuntimeError("unknown opcode")


def main() -> int:
    ap = argparse.ArgumentParser()
    sub = ap.add_subparsers(dest="cmd", required=True)
    ap_asm = sub.add_parser("asm")
    ap_asm.add_argument("input", type=Path)
    ap_asm.add_argument("-o", "--output", type=Path, required=True)
    ap_run = sub.add_parser("run")
    ap_run.add_argument("input", type=Path)
    ap_run.add_argument("--seed", type=int, default=1)
    ap_run.add_argument("--root", type=Path, default=Path.cwd())
    ns = ap.parse_args()

    if ns.cmd == "asm":
        entry, code, data = assemble_text(ns.input.read_text(encoding="utf-8"))
        write_format_a(ns.output, entry, code, data)
        return 0
    if ns.cmd == "run":
        fmt = parse_format_a(ns.input)
        code = run_format_a(fmt, seed=ns.seed, root=ns.root)
        return code
    return 2


if __name__ == "__main__":
    raise SystemExit(main())
