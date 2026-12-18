"""TRANSMISSION's translator (examples/transmission/tools/bfin_to_c.py on its branch), copied by REEL and here: a pack's compiled
Blackfin code into C++, so that the computer can run the very instructions a pack holds: to hold its output to the
reference bit for bit and to count what it executes. Only the instruction forms GCC writes are known; another one
stops the translation. The counts are of a model, not of the unit.

    python -I bfin_to_c.py DISASSEMBLY > code.inc      (bfin-elf-objdump -d of a linked image)

Used by tests/trinket_compare.py."""

import re
import sys

REG = r"(?:R[0-7]|P[0-5]|SP|FP|I[0-3]|M[0-3]|B[0-3]|L[0-3]|RETS|LC[01]|LT[01]|LB[01]|CYCLES)"
NUM = r"-?0x[0-9a-fA-F]+"


def reg(r):
    return "m." + {"SP": "P6", "FP": "P7"}.get(r, r)


def num(n):
    v = int(n, 16) & 0xFFFFFFFF
    return "0x%xu" % v


class Unknown(Exception):
    pass


def address(text):
    """An address operand: the expression, what to do to the pointer afterwards (or before), its registers."""
    m = re.fullmatch(r"(%s)" % REG, text)
    if m:
        return reg(text), None, [text]
    m = re.fullmatch(r"(%s) \+ (%s)" % (REG, NUM), text)
    if m:
        return "(%s + %s)" % (reg(m[1]), num(m[2])), None, [m[1]]
    m = re.fullmatch(r"(%s) - ?(0x[0-9a-fA-F]+)" % REG, text)
    if m:
        return "(%s - %s)" % (reg(m[1]), num(m[2])), None, [m[1]]
    m = re.fullmatch(r"(%s)(\+\+|--)" % REG, text)
    if m:
        return reg(m[1]), (m[1], m[2]), [m[1]]
    raise Unknown(text)


def span(a, b):
    return list(range(int(a), int(b) - 1, -1)) if int(a) >= int(b) else []


def one(t, k):
    """One operation: (code before, code after, registers read, registers written, kind). `before` reads only."""
    v = "t%d" % k
    f = re.fullmatch
    if t in ("NOP", "MNOP"):
        return "", "", [], [], "nop"
    m = f(r"(%s) = (%s)(?: \((X|Z)\))?" % (REG, NUM), t)
    if m:
        return "", "%s = %s;" % (reg(m[1]), num(m[2])), [], [m[1]], "alu"
    m = f(r"(%s)\.([HL]) = (%s)(?: \(.\))?" % (REG, NUM), t)
    if m:
        r, n = reg(m[1]), int(m[3], 16) & 0xFFFF
        code = "%s = (%s & 0xffffu) | 0x%xu;" % (r, r, n << 16) if m[2] == "H" else "%s = (%s & 0xffff0000u) | 0x%xu;" % (r, r, n)
        return "", code, [m[1]], [m[1]], "alu"
    m = f(r"(%s) = (%s)(?: \(X\))?" % (REG, REG), t)
    if m:
        return "u32 %s = %s;" % (v, reg(m[2])), "%s = %s;" % (reg(m[1]), v), [m[2]], [m[1]], "move"
    m = f(r"IF (!?)CC (%s) = (%s)" % (REG, REG), t)
    if m:
        return "u32 %s = %s;" % (v, reg(m[3])), "if (%sm.CC) %s = %s;" % (m[1], reg(m[2]), v), [m[2], m[3]], [m[2]], "move"
    m = f(r"(R[0-7]) = (R[0-7])\.([BL]) \((X|Z)\)", t)
    if m:
        cast = {"BX": "(u32)(int)(signed char)", "BZ": "(u32)(unsigned char)", "LX": "(u32)(int)(short)", "LZ": "(u32)(unsigned short)"}[m[3] + m[4]]
        return "u32 %s = %s%s;" % (v, cast, reg(m[2])), "%s = %s;" % (reg(m[1]), v), [m[2]], [m[1]], "alu"
    m = f(r"(R[0-7]) = (R[0-7])\.L \* (R[0-7])\.L \((IS|FU)\)", t)
    if m:
        c = "(int)(short)" if m[4] == "IS" else "(u32)(unsigned short)"
        return "u32 %s = (u32)(%s%s * %s%s);" % (v, c, reg(m[2]), c, reg(m[3])), "%s = %s;" % (reg(m[1]), v), [m[2], m[3]], [m[1]], "mul16"
    m = f(r"(%s) = (%s) (\+|-|&|\||\^) (%s)" % (REG, REG, REG), t)
    if m:
        return "u32 %s = %s %s %s;" % (v, reg(m[2]), m[3], reg(m[4])), "%s = %s;" % (reg(m[1]), v), [m[2], m[4]], [m[1]], "alu"
    m = f(r"(R[0-7]) = (R[0-7]) \* (R[0-7])(?: \(.*\))?", t)
    if m:
        return "u32 %s = %s * %s;" % (v, reg(m[2]), reg(m[3])), "%s = %s;" % (reg(m[1]), v), [m[2], m[3]], [m[1]], "mul"
    m = f(r"(R[0-7]) = (R[0-7]) -\|- (R[0-7])", t)
    if m:
        a, b = reg(m[2]), reg(m[3])
        return ("u32 %s = (((%s >> 16) - (%s >> 16)) << 16) | ((%s - %s) & 0xffffu);" % (v, a, b, a, b), "%s = %s;" % (reg(m[1]), v),
                [m[2], m[3]], [m[1]], "alu")
    m = f(r"(%s) = (%s) \+ \((%s) << (%s)\)" % (REG, REG, REG, NUM), t)
    if m:
        return "u32 %s = %s + (%s << %s);" % (v, reg(m[2]), reg(m[3]), num(m[4])), "%s = %s;" % (reg(m[1]), v), [m[2], m[3]], [m[1]], "alu"
    m = f(r"(%s) = \((%s) \+ (%s)\) << (%s)" % (REG, REG, REG, NUM), t)
    if m:
        return "u32 %s = (%s + %s) << %s;" % (v, reg(m[2]), reg(m[3]), num(m[4])), "%s = %s;" % (reg(m[1]), v), [m[2], m[3]], [m[1]], "alu"
    m = f(r"(%s) = (%s) (<<|>>>|>>) (%s)(?: \(.\))?" % (REG, REG, NUM), t)
    if m:
        a = reg(m[2])
        e = {"<<": "%s << %s", ">>": "%s >> %s", ">>>": "(u32)((int)%s >> %s)"}[m[3]] % (a, num(m[4]))
        return "u32 %s = %s;" % (v, e), "%s = %s;" % (reg(m[1]), v), [m[2]], [m[1]], "shift"
    m = f(r"(%s) (<<=|>>>=|>>=) (%s|%s)" % (REG, REG, NUM), t)
    if m:
        a = reg(m[1])
        if m[3].startswith(("0x", "-")):
            n, reads = num(m[3]), [m[1]]
            e = {"<<=": "%s << %s", ">>=": "%s >> %s", ">>>=": "(u32)((int)%s >> %s)"}[m[2]] % (a, n)
        else:
            n, reads = reg(m[3]), [m[1], m[3]]
            e = {"<<=": "shl(%s, %s)", ">>=": "shr(%s, %s)", ">>>=": "sar(%s, %s)"}[m[2]] % (a, n)
        return "u32 %s = %s;" % (v, e), "%s = %s;" % (a, v), reads, [m[1]], "shift"
    m = f(r"(%s) (\+=|-=|\*=|&=) (%s|%s)(?: \(.*\))?" % (REG, REG, NUM), t)
    if m:
        isreg = not m[3].startswith(("0x", "-"))
        b = reg(m[3]) if isreg else num(m[3])
        return ("u32 %s = %s %s %s;" % (v, reg(m[1]), m[2][0], b), "%s = %s;" % (reg(m[1]), v), [m[1]] + ([m[3]] if isreg else []), [m[1]],
                "mul" if m[2] == "*=" else "alu")
    m = f(r"(R[0-7]) = (MAX|MIN) \((R[0-7]), (R[0-7])\)", t)
    if m:
        a, b = "(int)" + reg(m[3]), "(int)" + reg(m[4])
        return ("u32 %s = (u32)(%s %s %s ? %s : %s);" % (v, a, ">" if m[2] == "MAX" else "<", b, a, b), "%s = %s;" % (reg(m[1]), v),
                [m[3], m[4]], [m[1]], "alu")
    m = f(r"(R[0-7]) = ABS (R[0-7])", t)
    if m:
        a = reg(m[2])
        return ("u32 %s = (int)%s < 0 ? (%s == 0x80000000u ? 0x7fffffffu : 0u - %s) : %s;" % (v, a, a, a, a), "%s = %s;" % (reg(m[1]), v),
                [m[2]], [m[1]], "alu")
    m = f(r"(R[0-7]) =\s?(-|~)\s?(R[0-7])", t)
    if m:
        return "u32 %s = %s%s;" % (v, "0u - " if m[2] == "-" else "~", reg(m[3])), "%s = %s;" % (reg(m[1]), v), [m[3]], [m[1]], "alu"
    m = f(r"(R[0-7]) = ROT (R[0-7]) BY (%s)" % NUM, t)
    if m:
        n = int(m[3], 16)
        a = reg(m[2])
        if n == 0:
            return "u32 %s = %s;" % (v, a), "%s = %s;" % (reg(m[1]), v), [m[2]], [m[1]], "shift"
        if n == 1:
            return "u32 %s = (%s << 1) | m.CC, c%s = %s >> 31;" % (v, a, v, a), "%s = %s; m.CC = c%s;" % (reg(m[1]), v, v), [m[2], "CC"], [m[1], "CC"], "shift"
        if n == -1:
            return "u32 %s = (%s >> 1) | (m.CC << 31), c%s = %s & 1u;" % (v, a, v, a), "%s = %s; m.CC = c%s;" % (reg(m[1]), v, v), [m[2], "CC"], [m[1], "CC"], "shift"
    m = f(r"(R[0-7])\.L = SIGNBITS (R[0-7])", t)
    if m:
        r = reg(m[1])
        return "u32 %s = signbits(%s);" % (v, reg(m[2])), "%s = (%s & 0xffff0000u) | %s;" % (r, r, v), [m[1], m[2]], [m[1]], "alu"
    m = f(r"(BITSET|BITCLR|BITTGL) \((R[0-7]), (%s)\)" % NUM, t)
    if m:
        e = {"BITSET": "%s | (1u << %s)", "BITCLR": "%s & ~(1u << %s)", "BITTGL": "%s ^ (1u << %s)"}[m[1]] % (reg(m[2]), num(m[3]))
        return "", "%s = %s;" % (reg(m[2]), e), [m[2]], [m[2]], "alu"
    m = f(r"CC = (!?)BITTST \((R[0-7]), (%s)\)" % NUM, t)
    if m:
        return "", "m.CC = ((%s >> %s) & 1u)%s;" % (reg(m[2]), num(m[3]), " ^ 1u" if m[1] else ""), [m[2]], ["CC"], "cc"
    m = f(r"CC = (%s) (==|<=|<) (%s|%s)(?: \((IU)\))?" % (REG, REG, NUM), t)
    if m:
        isreg = not m[3].startswith(("0x", "-"))
        b = reg(m[3]) if isreg else num(m[3])
        c = "" if m[4] or m[2] == "==" else "(int)"
        return "", "m.CC = %s%s %s %s%s;" % (c, reg(m[1]), m[2], c, b), [m[1]] + ([m[3]] if isreg else []), ["CC"], "cc"
    m = f(r"CC = (R[0-7])", t)
    if m:
        return "", "m.CC = %s != 0;" % reg(m[1]), [m[1]], ["CC"], "cc"
    if t == "CC = !CC":
        return "", "m.CC ^= 1u;", ["CC"], ["CC"], "cc"
    m = f(r"(R[0-7]) = CC", t)
    if m:
        return "", "%s = m.CC;" % reg(m[1]), ["CC"], [m[1]], "alu"
    # memory
    m = f(r"\((?:R7:([0-7]))?(?:, )?(?:P5:([0-5]))?\) = \[SP\+\+\]", t)
    if m:
        code, wr = "", []
        for p in (range(5, int(m[2]) - 1, -1) if m[2] else ()):
            code += "m.P%d = ld32(m.P6); m.P6 += 4; " % p
            wr.append("P%d" % p)
        for r in (range(7, int(m[1]) - 1, -1) if m[1] else ()):
            code += "m.R%d = ld32(m.P6); m.P6 += 4; " % r
            wr.append("R%d" % r)
        return "", code, [], wr + ["SP"], "pop%d" % len(wr)
    m = f(r"\[--SP\] = \((?:R7:([0-7]))?(?:, )?(?:P5:([0-5]))?\)", t)
    if m:
        code, rd = "", []
        for r in (range(int(m[1]), 8) if m[1] else ()):
            code += "m.P6 -= 4; st32(m.P6, m.R%d); " % r
            rd.append("R%d" % r)
        for p in (range(int(m[2]), 6) if m[2] else ()):
            code += "m.P6 -= 4; st32(m.P6, m.P%d); " % p
            rd.append("P%d" % p)
        return "", code, rd, ["SP"], "push%d" % len(rd)
    m = f(r"\[--SP\] = (%s)" % REG, t)
    if m:
        return "", "m.P6 -= 4; st32(m.P6, %s);" % reg(m[1]), [m[1]], ["SP"], "store"
    m = f(r"LINK (%s)" % NUM, t)
    if m:
        return "", "m.P6 -= 4; st32(m.P6, m.RETS); m.P6 -= 4; st32(m.P6, m.P7); m.P7 = m.P6; m.P6 -= %s;" % num(m[1]), ["RETS", "FP"], ["SP", "FP"], "push2"
    if t == "UNLINK":
        return "", "m.P6 = m.P7; m.P7 = ld32(m.P6); m.P6 += 4; m.RETS = ld32(m.P6); m.P6 += 4;", ["FP"], ["SP", "FP", "RETS"], "pop2"
    m = f(r"(%s) = ([BW]?)\s*\[([^\]]+)\](?: \((X|Z)\))?" % REG, t)
    if m:
        a, after, rd = address(m[3])
        size = {"": 4, "W": 2, "B": 1}[m[2]]
        e = {"": "ld32(%s)", "WX": "(u32)(int)(short)ld16(%s)", "WZ": "ld16(%s)", "BX": "(u32)(int)(signed char)ld8(%s)", "BZ": "ld8(%s)"}[
            m[2] + (m[4] or "") if m[2] else ""] % a
        code = "%s = %s;" % (reg(m[1]), v)
        wr = [m[1]]
        if after:
            code += " %s %s= %d;" % (reg(after[0]), after[1][0], size)
            wr.append(after[0])
        return "u32 %s = %s;" % (v, e), code, rd, wr, "load"
    m = f(r"(R[0-7])\.([LH]) = W\s*\[([^\]]+)\]", t)
    if m:
        a, after, rd = address(m[3])
        r = reg(m[1])
        code = "%s = (%s & 0xffff0000u) | %s;" % (r, r, v) if m[2] == "L" else "%s = (%s & 0xffffu) | (%s << 16);" % (r, r, v)
        if after:
            code += " %s %s= 2;" % (reg(after[0]), after[1][0])
        return "u32 %s = ld16(%s);" % (v, a), code, rd + [m[1]], [m[1]] + ([after[0]] if after else []), "load"
    m = f(r"([BW]?)\s*\[([^\]]+)\] = (%s)(?:\.L)?" % REG, t)
    if m:
        a, after, rd = address(m[2])
        size = {"": 4, "W": 2, "B": 1}[m[1]]
        code = "st%d(a%s, %s);" % (size * 8, v, v)
        wr = []
        if after:
            code += " %s %s= %d;" % (reg(after[0]), after[1][0], size)
            wr.append(after[0])
        return "u32 %s = %s, a%s = %s;" % (v, reg(m[3]), v, a), code, rd + [m[3]], wr, "store"
    raise Unknown(t)


def translate(lines):
    ops, ends = [], set()
    pending = None
    for line in lines:
        m = re.match(r"^\s*([0-9a-f]+):\t((?:[0-9a-f]{2} )+)\s*\t?(.*)$", line)
        if not m:
            continue
        text = re.sub(r"/\*.*?\*/", "", m[3])
        text = re.sub(r"<[^>]*>", "", text).strip()
        text = re.sub(r"\s+", " ", text)
        if not text:
            continue
        ops.append((int(m[1], 16), [p.strip(" ;") for p in text.rstrip(";").split("||")]))
    index = {a: i for i, (a, _) in enumerate(ops)}
    for _, parts in ops:
        m = re.fullmatch(r"LSETUP ?\((%s) ?, ?(%s) ?\) (LC[01])(?: = (P[0-5]|SP|FP))?(?: >> 0x1)?" % (NUM, NUM), parts[0])
        if m:
            ends.add(int(m[2], 16))
    print("static const u32 code_addresses[] = {%s};" % ", ".join("0x%x" % a for a, _ in ops))
    print("static void run(u32 pc) {\nagain:\n    switch (pc) {")
    for i, (a, _) in enumerate(ops):
        print("    case 0x%x: goto L%x;" % (a, a))
    print("    default: if (pc == STOP) return; trap(pc);\n    }")
    written = []                                        # what the last instructions wrote, newest first: (register, kind)
    for i, (a, parts) in enumerate(ops):
        out, kinds, reads, writes, jump = [], [], [], [], ""
        t = parts[0]
        nxt = ops[i + 1][0] if i + 1 < len(ops) else a + 2
        loop = "    if (m.LC1 && m.LB1 == 0x%xu) { if (--m.LC1) { m.N.loops++; pc = m.LT1; goto again; } }" % a if a in ends else ""
        loop0 = "    if (m.LC0 && m.LB0 == 0x%xu) { if (--m.LC0) { m.N.loops++; pc = m.LT0; goto again; } }" % a if a in ends else ""
        tail = ""
        m = re.fullmatch(r"JUMP(?:\.[SL]|\.XL)? (%s)" % NUM, t)
        if m:
            target = int(m[1], 16)                      # outside the image: a call of the base's, never reached by render
            jump, kinds = "m.N.jumps++; " + ("goto L%x;" % target if target in index else "trap(0x%xu);" % target), ["jump"]
        m = re.fullmatch(r"JUMP \((P[0-5])\)", t)
        if m:
            jump, kinds, reads = "m.N.jumps++; pc = %s; goto again;" % reg(m[1]), ["jump"], [m[1]]
        m = re.fullmatch(r"IF (!?)CC JUMP (%s)(?: \((BP)\))?" % NUM, t)
        if m:
            target, bp = int(m[2], 16), bool(m[3])
            jump = "if (%sm.CC) { %s goto L%x; } else { %s }" % (
                m[1], "m.N.taken++;" if bp else "m.N.missed++;", target, "m.N.missed++;" if bp else "")
            kinds, reads = ["branch"], ["CC"]
        m = re.fullmatch(r"CALL (%s)" % NUM, t)
        if m:
            jump, kinds = "m.N.calls++; m.RETS = 0x%xu; pc = %s; goto again;" % (nxt, num(m[1])), ["call"]
        m = re.fullmatch(r"CALL \((P[0-5])\)", t)
        if m:
            jump, kinds, reads = "m.N.calls++; m.RETS = 0x%xu; pc = %s; goto again;" % (nxt, reg(m[1])), ["call"], [m[1]]
        if t == "RTS":
            jump, kinds = "m.N.calls++; pc = m.RETS; goto again;", ["rts"]
        m = re.fullmatch(r"LSETUP ?\((%s) ?, ?(%s) ?\) LC([01])(?: = (P[0-5]|SP|FP)( >> 0x1)?)?" % (NUM, NUM), t)
        if m:
            tail = "m.LT%s = %s; m.LB%s = %s;" % (m[3], num(m[1]), m[3], num(m[2]))
            if m[4]:
                tail += " m.LC%s = %s%s;" % (m[3], reg(m[4]), " >> 1" if m[5] else "")
            kinds, reads = ["alu"], [m[4]] if m[4] else []
        if t in ("CSYNC", "SSYNC"):
            kinds = ["nop"]
        before, after = "", ""
        if not jump and not tail and not kinds:
            try:
                for k, p in enumerate(parts):
                    b, c, rd, wr, kind = one(p, k)
                    before += b + " "
                    after += c + " "
                    reads += rd
                    writes += wr
                    kinds.append(kind)
            except Unknown as e:
                before, after, kinds = "", "trap(0x%xu);" % a, ["unknown"]
                sys.stderr.write("unknown at %x: %s (%s)\n" % (a, t, e))
        # the model's stalls that the order of the code fixes: a loaded register used at once; a pointer used as an
        # address too soon after it was loaded or moved from a data register
        stall_load = stall_pointer = 0
        pointers = [r for r in reads if r[0] in "PSF"] if any(k in ("load", "store", "jump", "call") for k in kinds) else []
        for back, (regs, ks) in enumerate(written[:4]):
            if back == 0 and "load" in ks and any(r in regs for r in reads if r[0] == "R"):
                stall_load = 1
            for r in pointers:
                if r in regs and ("load" in ks or "from_r" in ks) and r not in ("SP",):
                    stall_pointer = max(stall_pointer, 3 - back)
        ks = list(kinds)
        if len(parts) == 1 and kinds == ["move"] and reads and reads[0][0] == "R" and writes[0][0] in "PI":
            ks.append("from_r")
        written.insert(0, (writes, ks))
        del written[4:]
        n = "m.N.n++;"
        if "mul" in kinds:
            n += " m.N.mul++;"
        if "mul16" in kinds:
            n += " m.N.mul16++;"
        for k in kinds:
            if k.startswith(("push", "pop")):
                n += " m.N.n += %d;" % (int(k.lstrip("pushop")) - 1)
        if stall_load:
            n += " m.N.load++;"
        if stall_pointer > 0:
            n += " m.N.pointer += %d;" % stall_pointer
        print("L%x: { HIT(%d) %s %s%s %s }" % (a, i, n, before, after + tail, jump))
        if loop:
            print(loop0)
            print(loop)
    print("    trap(0);\n}")
    return 0


if __name__ == "__main__":
    with open(sys.argv[1]) as f:
        sys.exit(translate(f.read().splitlines()))
