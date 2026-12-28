"""Build the same portable simulation and scene as the native release."""
from pathlib import Path
import os
import subprocess
import sys

root = Path(__file__).resolve().parents[1]
sdk = Path(sys.argv[1] if len(sys.argv) > 1 else os.environ["WASI_SDK_PATH"]).resolve()
suffix = ".exe" if os.name == "nt" else ""
compiler = sdk / "bin" / ("clang++" + suffix)
if not compiler.exists():
    compiler = sdk / "bin" / ("clang" + suffix)
subprocess.run([
    str(compiler), "--driver-mode=g++", "--target=wasm32-wasip1",
    "--sysroot=" + Path(os.path.relpath(sdk / "share/wasi-sysroot",root)).as_posix(),
    "-std=c++20", "-O3", "-ffp-contract=off", "-fno-exceptions", "-fno-rtti",
    "-mexec-model=reactor", "-Isrc", "-Wl,--strip-all", "-Wl,--stack-first",
    "-Wl,-z,stack-size=1048576", "browser/bridge.cpp", "src/combat.cpp",
    "src/animation.cpp", "src/city.cpp", "src/fighter.cpp", "src/mesh.cpp",
    "-o", "web/shard.wasm",
], cwd=root, check=True)
print("WebAssembly bytes", (root/"web/shard.wasm").stat().st_size)
