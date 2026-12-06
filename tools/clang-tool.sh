#!/usr/bin/env bash
# Print the path of clang-format or clang-tidy. Prefers PATH, then Homebrew
# llvm prefixes, then versioned binaries (clang-format-19, ...).
set -euo pipefail
name="${1:?usage: clang-tool.sh clang-format|clang-tidy}"
if command -v "$name" >/dev/null 2>&1; then
  command -v "$name"
  exit 0
fi
for prefix in /opt/homebrew/opt/llvm/bin /usr/local/opt/llvm/bin; do
  if [ -x "$prefix/$name" ]; then
    echo "$prefix/$name"
    exit 0
  fi
done
for ver in 22 21 20 19 18 17; do
  if command -v "${name}-${ver}" >/dev/null 2>&1; then
    command -v "${name}-${ver}"
    exit 0
  fi
done
echo "error: $name not found." >&2
echo "On macOS: brew install llvm   # binaries in /opt/homebrew/opt/llvm/bin" >&2
echo "On Debian/Ubuntu: apt install clang-format clang-tidy" >&2
exit 1
