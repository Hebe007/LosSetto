#!/bin/bash
# Syntax-checks the Windows-only GTA sources on Linux (g++ with small stub Windows/ScriptHookV headers in winstub/),
# so compile errors show up before GitHub's Windows build. Not a real Windows build: it can't link or run anything.
# Usage (from anywhere): tools/dev/winchk.sh gta/src/game_shv.cpp gta/src/main.cpp
R=$(cd "$(dirname "$0")/../.." && pwd)
T=$(mktemp -d)
for f in "$@"; do
  b=$(basename "$f")
  sed -e 's/__try/if (true)/g' -e 's/__except *(EXCEPTION_EXECUTE_HANDLER)/else/g' \
      -e 's/__except *(noteCrash(GetExceptionCode()))/else/g' "$R/$f" > "$T/$b"
  g++ -std=c++20 -fsyntax-only -Wall -I"$R/tools/dev/winstub" -I"$R/gta/src" -I"$R/common" "$T/$b" 2>&1 \
    | grep -E "error|warning" | grep -v '"IMPORT" redefined' | head -20
  echo "checked $b"
done
rm -rf "$T"
