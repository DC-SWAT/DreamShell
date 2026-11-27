#!/usr/bin/env python3
# DreamShell MIE firmware
# Intel HEX to a raw image loaded at 0x8010
# (c)2026 SWAT <http://www.dc-swat.ru>

import ast
import os
import re
import sys

def layout_path():
    return os.path.join(os.path.dirname(os.path.abspath(__file__)), "include", "layout.h")


def eval_expr(expr):
    def walk(node):
        if isinstance(node, ast.Constant) and isinstance(node.value, int):
            return node.value
        if isinstance(node, ast.UnaryOp) and isinstance(node.op, ast.UAdd):
            return walk(node.operand)
        if isinstance(node, ast.BinOp):
            left = walk(node.left)
            right = walk(node.right)
            if isinstance(node.op, ast.Add):
                return left + right
            if isinstance(node.op, ast.Sub):
                return left - right
            if isinstance(node.op, ast.Mult):
                return left * right
            if isinstance(node.op, ast.LShift):
                return left << right
            if isinstance(node.op, ast.BitOr):
                return left | right
            if isinstance(node.op, ast.BitAnd):
                return left & right
        raise ValueError("bad layout expression")

    return walk(ast.parse(expr, mode="eval").body)


def load_layout(path):
    raw = {}
    for line in open(path):
        line = line.split("//", 1)[0].strip()
        if not line.startswith("#define MIE_"):
            continue
        body = line[len("#define "):].strip()
        name, sep, expr = body.partition(" ")
        if not sep or "(" in name:
            continue
        raw[name] = expr.strip()
    values = {}
    pending = dict(raw)
    for _ in range(len(pending) + 1):
        done = []
        for name, expr in pending.items():
            def replace(match, known=values):
                token = match.group(0)
                if token in known:
                    return str(known[token])
                return token

            replaced = re.sub(r"\b[A-Za-z_][A-Za-z0-9_]*\b", replace, expr)
            if re.search(r"\b[A-Za-z_]", replaced):
                continue
            values[name] = eval_expr(replaced)
            done.append(name)
        for name in done:
            del pending[name]
        if not pending:
            return values
    raise ValueError("unresolved layout: " + ", ".join(sorted(pending)))


def write_asm(path, values):
    lines = ["%s = 0x%X\n" % (name, values[name]) for name in sorted(values)]
    with open(path, "w") as fh:
        fh.writelines(lines)


def write_make(values):
    for name in ("MIE_CODE_BASE", "MIE_DATA_BASE", "MIE_VECTORS"):
        sys.stdout.write("%s := 0x%X\n" % (name, values[name]))


def load_ihx(path):
    mem = {}
    upper = 0
    for line in open(path):
        line = line.strip()
        if not line.startswith(":"):
            continue
        count = int(line[1:3], 16)
        addr = int(line[3:7], 16)
        kind = int(line[7:9], 16)
        if kind == 4:
            upper = int(line[9:13], 16) << 16
            continue
        if kind == 2:
            upper = int(line[9:13], 16) << 4
            continue
        if kind != 0:
            continue
        data = bytes.fromhex(line[9:9 + count * 2])
        for i, byte in enumerate(data):
            mem[upper + addr + i] = byte
    return mem


def area_span(map_path, name):
    base = None
    size = None
    for line in open(map_path):
        parts = line.split()
        if len(parts) < 2:
            continue
        if parts[1] == "s__" + name:
            base = int(parts[0], 16)
        elif parts[1] == "l__" + name:
            size = int(parts[0], 16)
    if base is None or size is None:
        return None
    return base, size


def fits(span, lo, hi, label):
    if span is None or span[1] == 0:
        return True
    base, size = span
    if base < lo or base + size > hi:
        sys.stderr.write("%s %04x+%x is outside %04x-%04x\n" %
                         (label, base, size, lo, hi))
        return False
    return True


def main():
    if len(sys.argv) > 1 and sys.argv[1] == "--make":
        path = sys.argv[2] if len(sys.argv) > 2 else layout_path()
        write_make(load_layout(path))
        return 0
    if len(sys.argv) > 1 and sys.argv[1] == "--asm":
        write_asm(sys.argv[3], load_layout(sys.argv[2]))
        return 0
    layout = load_layout(layout_path())
    code_base = layout["MIE_CODE_BASE"]
    code_limit = layout["MIE_CODE_LIMIT"]
    data_base = layout["MIE_DATA_BASE"]
    vectors = layout["MIE_VECTORS"]
    vector_bytes = layout["MIE_VECTOR_BYTES"]
    image_end = layout["MIE_IMAGE_END"]
    ihx = sys.argv[1]
    mem = load_ihx(ihx)
    if code_base not in mem:
        sys.stderr.write("ihx has no code at %04x\n" % code_base)
        return 1
    link = ihx[:-4] + ".map"
    code = area_span(link, "CODE")
    if code is None:
        sys.stderr.write("link map has no code area\n")
        return 1
    code_base, code_size = code
    if code_base != layout["MIE_CODE_BASE"] or code_base + code_size > code_limit:
        sys.stderr.write("code %04x+%x overlaps fixed RAM at %04x\n" %
                         (code_base, code_size, code_limit))
        return 1
    data = area_span(link, "DATA")
    if data_base >= image_end:
        if not fits(data, data_base, layout["MIE_RAM_BASE"], "data"):
            return 1
    elif not fits(data, data_base, vectors, "data"):
        return 1
    if data_base >= image_end:
        if not fits(area_span(link, "INITIALIZED"), data_base, layout["MIE_RAM_BASE"], "initialized"):
            return 1
    elif not fits(area_span(link, "INITIALIZED"), data_base, vectors, "initialized"):
        return 1
    if image_end != vectors + vector_bytes:
        sys.stderr.write("image end %04x is not the end of the vector table\n" % image_end)
        return 1
    vector_area = area_span(link, "VECTORS")
    if vector_area is None or vector_area[0] != vectors or vector_area[1] < vector_bytes:
        sys.stderr.write("interrupt table is not at %04x\n" % vectors)
        return 1
    missing = [addr for addr in range(vectors, vectors + vector_bytes) if addr not in mem]
    if missing:
        sys.stderr.write("interrupt table is incomplete\n")
        return 1
    size = image_end - code_base
    out = bytearray(size)
    for i in range(size):
        out[i] = mem.get(code_base + i, 0)
    with open(sys.argv[2], "wb") as fh:
        fh.write(out)
    sys.stdout.write("mie image %u bytes, code %u\n" % (size, code_size))
    return 0


if __name__ == "__main__":
    sys.exit(main())
