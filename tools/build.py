"""Reproduce the fixed-address CH20 module and verify its bytes."""

import argparse
import hashlib
from pathlib import Path
import subprocess
import tempfile


ROOT = Path(__file__).resolve().parents[1]
SOURCE = ROOT / "firmware"
PREFIX = "aarch64-linux-gnu-"
# Four non-contiguous R21 sections, excluding the two NOPs after CH20 text.
SECTIONS = {
    "ch20": ("CH20.elf", ".text", 21600, "b2bfa1863e3fcb96b8292116ddb7f50e39005c2387efca2953cace00d1f44236"),
    "slow": ("CH20.elf", ".slow", 4444, "aa118875b295d31a5862703266116685af3c02b02e3d591a15d5323136236b98"),
    "post": ("CH20.elf", ".post", 1872, "f1ecfdae38927be1bf816c1a4161e47a68d17a79046eba6c6f5549c3baab8f08"),
    "afon": ("afon.elf", ".text", 924, "97e53e49cdeed2d3518bed64a6a3669813c1b048dab3f53c8bc2e7c0382f6bdf"),
}
AF_IMPORTS = {
    "ch_gpio": "m8_GPIO_input",
    "ch_allowed": "m82_af_scope",
    "ch_af_half": "m82_af_half",
    "ch_af_live": "m82_af_live",
    "ch_direct": "m82_gpio_direct",
    "ch_original": "m8_original_GPIO_input",
}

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
AF_FLAGS = (
    "-Oz", "-std=c11", "-ffixed-x18", "-ffreestanding", "-fno-builtin",
    "-fno-stack-protector", "-fno-pic", "-fno-pie", "-fno-asynchronous-unwind-tables",
    "-fno-unwind-tables", "-mgeneral-regs-only", "-mno-outline-atomics",
    "-Wall", "-Wextra", "-Werror",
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

    # Bind to this link's addresses, including entries in .slow.
    symbols = {}
    for line in run("nm", "--defined-only", "CH20.elf").splitlines():
        address, _, name = line.split()
        symbols[name] = int(address, 16)
    imports = [f"--defsym={alias}={symbols[name]:#x}" for alias, name in AF_IMPORTS.items()]
    run("gcc", *AF_FLAGS, "-c", SOURCE / "afon.c", "-o", "afon.o")
    run("gcc", "-c", SOURCE / "afon_entry.S", "-o", "entry.o")
    run("ld", "--no-undefined", *imports, "-T", SOURCE / "afon.ld", "-o", "afon.elf",
        "afon.o", "entry.o")
    if run("nm", "-u", "afon.elf").strip():
        raise SystemExit("AF-ON contains unresolved symbols")

    for name, (elf, section, size, expected) in SECTIONS.items():
        path = work / (name + ".bin")
        run("objcopy", "-O", "binary", "-j", section, elf, path)
        data = path.read_bytes()
        digest = hashlib.sha256(data).hexdigest()
        print(f"{name}  {len(data)} bytes  SHA-256 {digest}")
        if len(data) != size or digest != expected:
            raise SystemExit(f"{name} mismatch. Expected {size} bytes and SHA-256 {expected}")
    return (work / "ch20.bin").read_bytes()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--output", type=Path, help="save verified CH20 .text only to a new file outside the checkout")
    args = parser.parse_args()
    if args.output is not None:
        output = args.output
        if not output.parent.is_dir() or output.resolve().is_relative_to(ROOT):
            parser.error("choose an existing output directory outside the checkout")
        if output.exists() or output.is_symlink():
            parser.error("output must be a new file")

    with tempfile.TemporaryDirectory(prefix="ch20-") as directory:
        data = build(Path(directory))
    if args.output is not None:
        with output.open("xb") as stream:
            stream.write(data)
    print("Verified all four R21 sections")


if __name__ == "__main__":
    main()
