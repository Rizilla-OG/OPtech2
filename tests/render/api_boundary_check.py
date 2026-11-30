#!/usr/bin/env python3
"""API boundary check for OpenTech2 (M3): no OpenGL or Vulkan outside the renderers.

The renderer is being split into a frontend and backends that run on their own
thread; that only works when nothing else talks to the graphics API. This scans
the engine's own sources (src/, not the third-party code it carries) for OpenGL
and Vulkan calls, types and headers outside src/client/refresh/<backend>/ and
reports each one. Comments don't count.

Usage:
  api_boundary_check.py
"""

import re
import sys
from pathlib import Path

REPO_DIR = Path(__file__).resolve().parent.parent.parent
SOURCE_DIR = REPO_DIR / "src"

# where graphics API code belongs: the backends
ALLOWED = [SOURCE_DIR / "client" / "refresh" / backend for backend in ("gl3", "vk", "soft")]
# other people's code the engine carries (and stb_*.h, below) (not ours to police) and the stand-alone model viewer tool
SKIPPED = [SOURCE_DIR / "client" / "editor" / "imgui", SOURCE_DIR / "common" / "physics" / "jolt",
           SOURCE_DIR / "viewer", SOURCE_DIR / "common" / "nav" / "recast", SOURCE_DIR / "game" / "lua"]

API_USE = re.compile(
    r"\bgl[A-Z]\w*\s*\(|\bvk[A-Z]\w*\s*\(|\bGL(uint|int|enum|float|boolean|sizei)\b|\bVk[A-Z]\w+\b"
    r"|#\s*include\s*[<\"](GL/|glad/|glad\.h|vulkan|SDL3?/SDL_opengl|SDL3?/SDL_vulkan)")
COMMENTS = re.compile(r"//[^\n]*|/\*.*?\*/", re.S)


def inside(path, folders):
    return any(folder in path.parents for folder in folders)


def main():
    findings = []
    for path in sorted(SOURCE_DIR.rglob("*")):
        if (path.suffix not in (".c", ".cpp", ".h") or inside(path, ALLOWED) or inside(path, SKIPPED)
                or path.name.startswith("stb_")):  # single-file libraries carry usage examples
            continue
        text = path.read_text(errors="replace")
        # blank out comments, keeping the line numbers
        code = COMMENTS.sub(lambda match: re.sub(r"[^\n]", " ", match.group(0)), text)
        for number, line in enumerate(code.splitlines(), 1):
            match = API_USE.search(line)
            if match:
                findings.append(f"{path.relative_to(REPO_DIR)}:{number}: {match.group(0).strip()}")
    for finding in findings:
        print(f"FAIL  {finding}")
    print(f"ok    no OpenGL or Vulkan outside the renderers" if not findings
          else f"\n{len(findings)} graphics API uses outside the renderers")
    print(f"\nAPI boundary check {'passed' if not findings else 'FAILED'}.")
    return 0 if not findings else 1


if __name__ == "__main__":
    sys.exit(main())
