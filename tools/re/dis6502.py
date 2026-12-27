"""Recursive-descent 6502 disassembler for a mapper 34 (32 KiB bank) image.

usage: dis6502.py ROM BANK OUT [--seeds cyc_seeds.txt]
"""
import argparse
import pathlib

IMP, ACC, IMM, ZP, ZPX, ZPY, ABS, ABX, ABY, IND, INX, INY, REL = range(13)
SIZE = [1, 1, 2, 2, 2, 2, 3, 3, 3, 3, 2, 2, 2]
FMT = ["", "A", "#${0:02X}", "${0:02X}", "${0:02X},X", "${0:02X},Y", "{0}", "{0},X", "{0},Y", "({0})",
       "(${0:02X},X)", "(${0:02X}),Y", "{0}"]
OPS = {}


def add(name, **modes):
    names = dict(imp=IMP, acc=ACC, imm=IMM, zp=ZP, zpx=ZPX, zpy=ZPY, abs=ABS, abx=ABX, aby=ABY, ind=IND,
                 inx=INX, iny=INY, rel=REL)
    for mode, op in modes.items():
        OPS[op] = (name, names[mode])


for n, b in (("ORA", 0x00), ("AND", 0x20), ("EOR", 0x40), ("ADC", 0x60), ("LDA", 0xA0), ("CMP", 0xC0), ("SBC", 0xE0)):
    add(n, inx=b + 1, zp=b + 5, imm=b + 9, abs=b + 13, iny=b + 17, zpx=b + 21, aby=b + 25, abx=b + 29)
add("STA", inx=0x81, zp=0x85, abs=0x8D, iny=0x91, zpx=0x95, aby=0x99, abx=0x9D)
for n, b in (("ASL", 0x00), ("ROL", 0x20), ("LSR", 0x40), ("ROR", 0x60)):
    add(n, zp=b + 6, acc=b + 10, abs=b + 14, zpx=b + 22, abx=b + 30)
for n, b in (("DEC", 0xC0), ("INC", 0xE0)):
    add(n, zp=b + 6, abs=b + 14, zpx=b + 22, abx=b + 30)
add("STX", zp=0x86, abs=0x8E, zpy=0x96)
add("LDX", imm=0xA2, zp=0xA6, abs=0xAE, zpy=0xB6, aby=0xBE)
add("STY", zp=0x84, abs=0x8C, zpx=0x94)
add("LDY", imm=0xA0, zp=0xA4, abs=0xAC, zpx=0xB4, abx=0xBC)
add("CPY", imm=0xC0, zp=0xC4, abs=0xCC)
add("CPX", imm=0xE0, zp=0xE4, abs=0xEC)
add("BIT", zp=0x24, abs=0x2C)
add("JMP", abs=0x4C, ind=0x6C)
add("JSR", abs=0x20)
for n, o in zip("BPL BMI BVC BVS BCC BCS BNE BEQ".split(), range(0x10, 0x100, 0x20)):
    add(n, rel=o)
for n, o in dict(BRK=0, PHP=8, CLC=0x18, PLP=0x28, SEC=0x38, RTI=0x40, PHA=0x48, CLI=0x58, RTS=0x60, PLA=0x68,
                 SEI=0x78, DEY=0x88, TXA=0x8A, TYA=0x98, TXS=0x9A, TAY=0xA8, TAX=0xAA, CLV=0xB8, TSX=0xBA, INY=0xC8,
                 DEX=0xCA, CLD=0xD8, INX=0xE8, NOP=0xEA, SED=0xF8).items():
    add(n, imp=o)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("rom")
    ap.add_argument("bank", type=int)
    ap.add_argument("out")
    ap.add_argument("--seeds")
    ap.add_argument("--entry", nargs="*", default=[], help="extra code addresses, hex")
    a = ap.parse_args()
    prg = pathlib.Path(a.rom).read_bytes()[16:]
    mem = prg[a.bank * 0x8000:(a.bank + 1) * 0x8000]
    byte = lambda x: mem[x - 0x8000]
    word = lambda x: byte(x) | byte(x + 1) << 8
    ap_extra = [int(x, 16) for x in a.entry]
    work = ap_extra + [word(v) for v in (0xFFFA, 0xFFFC, 0xFFFE)]
    if a.seeds:
        for line in open(a.seeds):
            if line.startswith("4k:"):
                _, page, rest = line.split(":")
                page, addr = int(page, 16), int(rest.split()[0], 16)
                if page // 8 == a.bank:
                    work.append(addr)
    code, labels = {}, set(work)
    while work:
        pc = work.pop()
        while 0x8000 <= pc <= 0xFFFF and pc not in code:
            if byte(pc) not in OPS:
                break
            name, mode = OPS[byte(pc)]
            size = SIZE[mode]
            if pc + size > 0x10000:
                break
            arg = byte(pc + 1) if size == 2 else word(pc + 1) if size == 3 else None
            if mode == REL:
                arg = (pc + 2 + (arg ^ 0x80) - 0x80) & 0xFFFF
            code[pc] = (name, mode, size, arg)
            if mode == REL or name == "JSR" or (name == "JMP" and mode == ABS):
                if arg >= 0x8000:
                    work.append(arg)
                    labels.add(arg)
            if name in ("RTS", "RTI", "BRK", "JMP"):
                break
            pc += size
    with open(a.out, "w") as f:
        pc = 0x8000
        while pc <= 0xFFFF:
            if pc in code:
                name, mode, size, arg = code[pc]
                shown = f"${arg:04X}" if arg is not None and mode in (ABS, ABX, ABY, IND, REL) else arg
                if pc in labels:
                    f.write(f"L{pc:04X}:\n")
                raw = " ".join(f"{byte(pc + i):02X}" for i in range(size))
                f.write(f"  {pc:04X}  {raw:<9} {name} {FMT[mode].format(shown)}\n")
                pc += size
            else:
                end = pc
                while end <= 0xFFFF and end not in code and end - pc < 16:
                    end += 1
                f.write(f"  {pc:04X}  .db " + " ".join(f"{byte(i):02X}" for i in range(pc, end)) + "\n")
                pc = end
    print(f"bank {a.bank}: {len(code)} instructions, {sum(c[2] for c in code.values())} code bytes")


if __name__ == "__main__":
    main()
