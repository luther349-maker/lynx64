#!/usr/bin/env python3
"""Generate a C source file defining start_url[] for autostart builds."""
import sys


def c_escape(s: str) -> str:
    out = []
    for ch in s:
        if ch == "\\":
            out.append("\\\\")
        elif ch == '"':
            out.append('\\"')
        elif 32 <= ord(ch) < 127:
            out.append(ch)
        else:
            out.append("\\x%02x" % ord(ch))
    return "".join(out)


def main() -> int:
    if len(sys.argv) != 3:
        print("usage: mkstarturl.py URL OUT.c", file=sys.stderr)
        return 2
    url, path = sys.argv[1], sys.argv[2]
    src = 'const char start_url[] = "%s";\n' % c_escape(url)
    with open(path, "w", encoding="ascii") as f:
        f.write(src)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
