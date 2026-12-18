"""Reproduce the fixed-address CH20 module and verify its bytes."""

import argparse
import hashlib
from pathlib import Path
import subprocess
import tempfile


ROOT = Path(__file__).resolve().parents[1]
SOURCE = ROOT / "firmware"
PREFIX = "aarch64-linux-gnu-"
SIZE = 21608
SHA256 = "2fc9962cc3342599fb88460c28e67c3a6f160a8704f210290802ee11684d515d"

# Preserve option order from the integration build, including the C overrides.
COMMON = (
    "-ffixed-x18", "-DM8_PREACQUIRE", "-Os", "-ffreestanding", "-fno-builtin",
    "-fno-stack-protector", "-fno-pic", "-fno-pie", "-fno-asynchronous-unwind-tables",
    "-fno-unwind-tables", "-mgeneral-regs-only", "-mno-outline-atomics",
    "-mcmodel=large", "-Wall", "-Wextra", "-Werror", "-Oz", "-fno-tree-forwprop",
)
C_ONLY = (
    "-fno-shrink-wrap", "-fomit-frame-pointer", "-fno-guess-branch-probability",
    "-fno-tree-tail-merge", "-fno-optimize-sibling-calls", "-mcmodel=small",
    "-fno-tree-bit-ccp", "-fno-move-loop-invariants", "-fno-tree-pta",
    "-fno-tree-vrp", "-fno-tree-ccp", "-fno-tree-dominator-opts",
)


def build(work):
    def run(tool, *args):
        return subprocess.check_output([PREFIX + tool, *args], cwd=work, text=True)

    for tool in ("gcc", "ld", "objcopy"):
        print(run(tool, "--version").splitlines()[0], flush=True)

    run("gcc", *COMMON, *C_ONLY, "-c", SOURCE / "ch_precapture.c", "-o", "ch_precapture.c.o")
    run("gcc", *COMMON, "-c", SOURCE / "ch_precapture.S", "-o", "ch_precapture.S.o")
    run("ld", "--no-undefined", "-T", SOURCE / "ch20.ld", "-o", "CH20.elf",
        "ch_precapture.c.o", "ch_precapture.S.o")
    if run("nm", "-u", "CH20.elf").strip():
        raise SystemExit("CH20 contains unresolved symbols")
    run("objcopy", "-O", "binary", "CH20.elf", "text.bin")
    return (work / "text.bin").read_bytes()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--output", type=Path, help="save verified bytes to a new file outside the checkout")
    args = parser.parse_args()
    if args.output is not None:
        output = args.output
        if not output.parent.is_dir() or output.resolve().is_relative_to(ROOT):
            parser.error("choose an existing output directory outside the checkout")
        if output.exists() or output.is_symlink():
            parser.error("output must be a new file")

    with tempfile.TemporaryDirectory(prefix="ch20-") as directory:
        data = build(Path(directory))
    digest = hashlib.sha256(data).hexdigest()
    print(f"CH20  {len(data)} bytes  SHA-256 {digest}")
    if len(data) != SIZE or digest != SHA256:
        raise SystemExit(f"Mismatch. Expected {SIZE} bytes and SHA-256 {SHA256}")
    if args.output is not None:
        with output.open("xb") as stream:
            stream.write(data)
    print("Verified CH20 module")


if __name__ == "__main__":
    main()
