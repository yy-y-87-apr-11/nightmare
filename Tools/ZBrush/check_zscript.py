"""Offline static check for GothicOrnament.txt (no ZBrush needed).

Checks bracket balance (ignoring strings/comments), VarDef placement,
RoutineDef/RoutineCall matching, and lists every interface path the
script presses/sets so they can be verified with Ctrl+hover in ZBrush.

Usage: python check_zscript.py [path-to-zscript.txt]
Exit code 0 = no structural errors (warnings may still print).
"""

import re
import sys
from pathlib import Path

DEFAULT = Path(__file__).with_name("GothicOrnament.txt")


def strip_strings_and_comments(text):
    out = []
    i = 0
    in_string = False
    while i < len(text):
        ch = text[i]
        nxt = text[i + 1] if i + 1 < len(text) else ""
        if in_string:
            if ch == '"':
                in_string = False
                out.append('"')
            else:
                out.append(" ")
        elif ch == '"':
            in_string = True
            out.append('"')
        elif ch == "/" and nxt == "/":
            while i < len(text) and text[i] != "\n":
                out.append(" ")
                i += 1
            continue
        else:
            out.append(ch)
        i += 1
    return "".join(out)


def main():
    path = Path(sys.argv[1]) if len(sys.argv) > 1 else DEFAULT
    text = path.read_text(encoding="utf-8")
    stripped = strip_strings_and_comments(text)
    errors = []
    warnings = []

    # Bracket balance with line numbers.
    depth = 0
    for lineno, line in enumerate(stripped.splitlines(), 1):
        for ch in line:
            if ch == "[":
                depth += 1
            elif ch == "]":
                depth -= 1
                if depth < 0:
                    errors.append("line %d: closing bracket without opener" % lineno)
                    depth = 0
    if depth != 0:
        errors.append("unbalanced brackets: final depth %d" % depth)

    # VarDef must be top level (depth 0 before its opening bracket).
    depth = 0
    for lineno, line in enumerate(stripped.splitlines(), 1):
        for match in re.finditer(r"\[VarDef\b", line):
            before = line[: match.start()]
            line_depth = depth + before.count("[") - before.count("]")
            if line_depth != 0:
                errors.append(
                    "line %d: VarDef nested at depth %d (must be top level)"
                    % (lineno, line_depth)
                )
        depth += line.count("[") - line.count("]")

    # Routine definitions vs calls.
    defined = re.findall(r"\[RoutineDef,\s*([A-Za-z0-9_]+)", stripped)
    called = re.findall(r"\[RoutineCall,\s*([A-Za-z0-9_]+)", stripped)
    for name in sorted(set(called) - set(defined)):
        errors.append("RoutineCall to undefined routine: " + name)
    for name in sorted(set(defined) - set(called)):
        warnings.append("routine defined but never called: " + name)

    # Routine arity: args after the commands group are hard to parse
    # statically; instead report each definition's trailing arg names
    # for a human eyeball against its call sites.
    # Forbidden locations / actions.
    for token in ["ZStartup", "ZPlugs64", "license", "License"]:
        if token in text:
            warnings.append("mentions %r - confirm it is only a warning" % token)

    # Interface paths used, for Ctrl+hover verification in ZBrush.
    paths = sorted(
        set(
            re.findall(
                r'"((?:Tool|Transform|Texture|Alpha|ZPlugin):[^"]+)"', text
            )
            + re.findall(
                r"\[(?:IPress|IUnPress|IGet|ISet|IModSet|IExists),\s*"
                r"((?:Tool|Transform|Texture|Alpha|ZPlugin):[^\s,\]]+(?: [^\s,\]]+)*)",
                stripped,
            )
        )
    )

    print("file: %s" % path)
    print("routines defined: %s" % ", ".join(defined))
    print("interface paths to verify in ZBrush (Ctrl+hover):")
    for p in paths:
        print("  " + p)
    for w in warnings:
        print("WARNING: " + w)
    for e in errors:
        print("ERROR: " + e)
    print("result: %s" % ("FAIL" if errors else "OK (structural only)"))
    return 1 if errors else 0


if __name__ == "__main__":
    sys.exit(main())
