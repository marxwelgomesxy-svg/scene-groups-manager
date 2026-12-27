#!/usr/bin/env python3
"""Generate MSVC import libraries from OBS runtime DLL export tables."""
from __future__ import annotations
import argparse
import pathlib
import shutil
import subprocess
import sys
import pefile

def make_import_library(dll_path: pathlib.Path, output_dir: pathlib.Path, library_name: str) -> None:
    if not dll_path.is_file():
        raise FileNotFoundError(f"DLL not found: {dll_path}")
    pe = pefile.PE(str(dll_path), fast_load=True)
    pe.parse_data_directories(directories=[pefile.DIRECTORY_ENTRY["IMAGE_DIRECTORY_ENTRY_EXPORT"]])
    directory = getattr(pe, "DIRECTORY_ENTRY_EXPORT", None)
    if directory is None or not directory.symbols:
        raise RuntimeError(f"No exports found in {dll_path}")
    entries = []
    for symbol in directory.symbols:
        ordinal = int(symbol.ordinal)
        if symbol.name:
            name = symbol.name.decode("ascii", errors="strict")
            entries.append(f"    {name} @{ordinal}")
        else:
            entries.append(f"    @{ordinal} NONAME")
    output_dir.mkdir(parents=True, exist_ok=True)
    def_path = output_dir / f"{library_name}.def"
    lib_path = output_dir / f"{library_name}.lib"
    def_path.write_text(f"LIBRARY {dll_path.name}\nEXPORTS\n" + "\n".join(entries) + "\n", encoding="ascii")
    lib_tool = shutil.which("lib.exe") or shutil.which("lib")
    if not lib_tool:
        raise RuntimeError("MSVC lib.exe not found; run from an MSVC developer environment.")
    subprocess.run([lib_tool, "/nologo", f"/def:{def_path}", "/machine:x64", f"/out:{lib_path}"], check=True)
    if not lib_path.is_file():
        raise RuntimeError(f"Import library was not generated: {lib_path}")
    print(f"Generated {lib_path} ({len(entries)} exports)")

def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--obs-bin", required=True, type=pathlib.Path)
    parser.add_argument("--frontend-dll", required=True, type=pathlib.Path)
    parser.add_argument("--out", required=True, type=pathlib.Path)
    args = parser.parse_args()
    make_import_library(args.obs_bin / "obs.dll", args.out, "obs")
    make_import_library(args.frontend_dll, args.out, "obs-frontend-api")
    return 0

if __name__ == "__main__":
    try:
        raise SystemExit(main())
    except Exception as exc:
        print(f"ERROR: {exc}", file=sys.stderr)
        raise SystemExit(1)
