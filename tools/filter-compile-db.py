#!/usr/bin/env python3
"""Turn arduino-cli's compile_commands.json into something clangd / clang-tidy
can use: expand @response files, drop xtensa-gcc-only flags, rewrite sketch
paths back to firmware/, and retarget the compile for host clang (no xtensa
backend). Implicit gcc include paths are inlined so the toolchain headers
resolve without QueryDriver.
"""
from __future__ import annotations

import json
import os
import re
import subprocess
import sys
from functools import lru_cache
from pathlib import Path

DROP = re.compile(
    r"^("
    r"-mlongcalls|-mtext-section-literals|-mdisable-hardware-atomics|"
    r"-mno-target-align|-mmcu=.*|-mdynconfig=.*|"
    r"-fstrict-volatile-bitfields|-fno-tree-switch-conversion|"
    r"-fzero-init-padding-bits=.*|-fno-widen-mul|-fno-jump-tables|"
    r"-mfix-esp32-psram-cache-issue|-mfix-esp32-psram-cache-strategy=.*|"
    r"-Wno-error=maybe-uninitialized"
    r")$"
)

# clang has no xtensa target. i686 is 32-bit (matches ESP32) and accepts the
# '=a' asm constraints used in ESP-IDF headers. -nostdlibinc keeps host libc
# out of the search path; toolchain includes are added as -isystem.
HOST_PREFIX = [
    "clang++",
    "--target=i686-unknown-linux-gnu",
    "-nostdlibinc",
    "-D__XTENSA__=1",
    "-D__xtensa__=1",
    "-D__XTENSA_EL__=1",
    "-Wno-unknown-warning-option",
    "-Wno-unknown-argument",
]


def tokenize(text: str):
    tokens, token, in_q = [], "", False
    for ch in text:
        if ch == '"':
            in_q = not in_q
            token += ch
        elif ch.isspace() and not in_q:
            if token:
                tokens.append(token)
            token = ""
        else:
            token += ch
    if token:
        tokens.append(token)
    return tokens


def unquote(t: str) -> str:
    if len(t) >= 2 and t[0] == t[-1] == '"':
        return t[1:-1]
    return t


def unescape_rsp(token: str) -> str:
    """Interpret backslash escapes the way gcc does in @response files."""
    out, i = [], 0
    while i < len(token):
        if token[i] == "\\" and i + 1 < len(token):
            out.append(token[i + 1])
            i += 2
        else:
            out.append(token[i])
            i += 1
    return "".join(out)


def expand(args, seen=None, from_rsp=False):
    if seen is None:
        seen = set()
    out = []
    for a in args:
        raw = unquote(a)
        if raw.startswith("@") and Path(raw[1:]).is_file():
            path = str(Path(raw[1:]).resolve())
            if path in seen:
                continue
            seen.add(path)
            text = Path(path).read_text()
            out.extend(expand(tokenize(text), seen, from_rsp=True))
        else:
            out.append(unescape_rsp(a) if from_rsp else a)
    return out


def remap(path: str, sketch: Path, firmware: Path) -> str:
    p = Path(path)
    try:
        rel = p.resolve().relative_to(sketch.resolve())
    except ValueError:
        return path
    if rel.name == "firmware.ino.cpp":
        return str((firmware / "firmware.ino").resolve())
    return str((firmware / rel).resolve())


@lru_cache(maxsize=8)
def implicit_includes(compiler: str) -> list[str]:
    """Return gcc's default C++ include dirs (libstdc++ / newlib)."""
    if not compiler or not Path(compiler).is_file() and not which(compiler):
        # try compiler as-is on PATH
        if not which(compiler):
            return []
    try:
        proc = subprocess.run(
            [compiler, "-std=gnu++2a", "-E", "-x", "c++", "-", "-v"],
            input="",
            capture_output=True,
            text=True,
            check=False,
        )
    except OSError:
        return []
    paths: list[str] = []
    take = False
    for line in (proc.stderr or "").splitlines():
        if line.startswith("#include <...> search starts here:"):
            take = True
            continue
        if line.startswith("End of search list."):
            break
        if take:
            p = line.strip()
            if p and Path(p).is_dir():
                paths.append(p)
    return paths


def which(name: str) -> str | None:
    if os.path.sep in name and Path(name).is_file():
        return name
    for d in os.environ.get("PATH", "").split(os.pathsep):
        cand = Path(d) / name
        if cand.is_file() and os.access(cand, os.X_OK):
            return str(cand)
    return None


def rewrite_args(args: list[str], sketch: Path | None, firmware: Path) -> list[str]:
    compiler = unquote(args[0]) if args else ""
    sys_inc = implicit_includes(compiler)
    args = [a for a in expand(args) if not DROP.match(unquote(a))]
    args = [a for a in args if unquote(a) != "-std=gnu++26"]
    if sketch is not None:
        args = [
            remap(unquote(a), sketch, firmware)
            if unquote(a).startswith(str(sketch)) or "/sketch/" in unquote(a)
            else a
            for a in args
        ]
    # drop the original compiler; HOST_PREFIX starts with clang++
    body = args[1:] if args else []
    # inject -isystem toolchain dirs just before the source file (last path
    # that is not a flag). Also force -x c++ for .ino sketches.
    src_idx = None
    for i, a in enumerate(body):
        raw = unquote(a)
        if raw.startswith("-"):
            continue
        if raw.endswith((".cpp", ".cc", ".cxx", ".c", ".ino", ".S", ".s")):
            src_idx = i
    extra: list[str] = []
    for p in sys_inc:
        extra += ["-isystem", p]
    ino = False
    if src_idx is not None and unquote(body[src_idx]).endswith(".ino"):
        ino = True
    if src_idx is None:
        rewritten = HOST_PREFIX + extra + body
    else:
        head, src_and_rest = body[:src_idx], body[src_idx:]
        xflag = ["-x", "c++"] if ino else []
        rewritten = HOST_PREFIX + xflag + head + extra + src_and_rest
    return rewritten


def under_firmware(path: str, firmware: Path) -> bool:
    try:
        Path(path).resolve().relative_to(firmware.resolve())
        return True
    except ValueError:
        return False


def main():
    if len(sys.argv) < 3:
        sys.exit("usage: filter-compile-db.py <src.json> <dst.json> [firmware-dir]")
    src, dst = Path(sys.argv[1]), Path(sys.argv[2])
    firmware = Path(sys.argv[3]).resolve() if len(sys.argv) > 3 else src.parent
    db = json.loads(src.read_text())
    sketch = None
    for ent in db:
        f = ent.get("file", "")
        if "/sketch/" in f:
            sketch = Path(f[: f.index("/sketch/") + len("/sketch")])
            break
    out = []
    seen = set()
    for ent in db:
        args = ent.get("arguments") or tokenize(ent.get("command", ""))
        args = rewrite_args(list(args), sketch, firmware)
        file_path = ent.get("file", "")
        if sketch is not None:
            file_path = remap(file_path, sketch, firmware)
        else:
            file_path = str(Path(file_path).resolve())
        if not under_firmware(file_path, firmware):
            continue
        if file_path in seen:
            continue
        seen.add(file_path)
        out.append(
            {
                "directory": str(firmware.parent),
                "file": file_path,
                "arguments": args,
            }
        )
    dst.parent.mkdir(parents=True, exist_ok=True)
    dst.write_text(json.dumps(out, indent=2) + "\n")
    print(f"wrote {len(out)} entries to {dst}")


if __name__ == "__main__":
    main()
