#!/usr/bin/env python3
"""Check port/src/lang_*.inc: every entry's English is really in the program,
the %s and %d agree, and none is there twice. Prints the settings' texts that
have no translation."""
import pathlib, re, sys
src = pathlib.Path(__file__).resolve().parent.parent / "port" / "src"
STR = r'"((?:[^"\\]|\\.)*)"'
def dec(s):
    b = re.sub(rb"\\x([0-9A-Fa-f]{2})", lambda m: bytes([int(m[1], 16)]), s.encode())
    return b.replace(b'\\"', b'"').replace(b"\\n", b"\n").replace(b"\\\\", b"\\").decode("utf-8", "replace")
def strings(t):
    return [dec("".join(re.findall(STR, m[0]))) for m in re.finditer(STR + r"(?:\s*" + STR + r")*", t)]
def bare(t):                                     # as the settings show a label
    t = t.replace(" (%)", "")
    return t[11:12].upper() + t[12:] if t.startswith("Controller ") else t
code = {f.name: f.read_text() for f in src.glob("*.c")}
have = {v for t in code.values() for s in strings(t) for v in (s, bare(s))}
fmt = lambda s: re.findall(r"%[-\d.]*[a-zA-Z]", s)
LIB = {"Unsupported", "Recently Unlocked", "Active Challenges"}       # rcheevos' names of its groups
bad = 0
for f in sorted(src.glob("lang_*.inc")):
    seen = {}
    for en, to in re.findall(r"\{" + STR + r",\s*" + STR + r"\}", f.read_text()):
        en, to = dec(en), dec(to)
        if en in seen: print(f"{f.name}: twice: {en!r}"); bad = 1
        seen[en] = to
        if fmt(en) != fmt(to): print(f"{f.name}: formats differ: {en!r} / {to!r}"); bad = 1
        if en not in have and en not in LIB: print(f"{f.name}: not in the program: {en!r}"); bad = 1
    for name in ("main_win32.c", "main_sdl.c"):
        for m in re.finditer(r"(?:add_item|sect|show_toast|draw_words|g_text|line_in|line_reg)\([^;]*;", code[name]):
            for s in strings(re.sub(r"rt_log\([^;]*", "", m[0])):
                if re.search(r"[A-Za-z]{3}", s) and bare(s) not in seen and s not in seen: print(f"{f.name}: {name}: no translation: {s!r}")
sys.exit(bad)
