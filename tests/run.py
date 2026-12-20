"""Compile and run the CH20 and AF-ON tests with a host C compiler."""

import os
from pathlib import Path
import subprocess
import tempfile


def main():
    root = Path(__file__).resolve().parents[1]
    with tempfile.TemporaryDirectory() as tmp:
        for name in ("test_ch20", "test_afon"):
            binary = Path(tmp) / name
            subprocess.run([
                os.environ.get("CC", "cc"), "-std=c11", "-Wall", "-Wextra", "-Werror",
                "-I", root / "firmware", root / "tests" / (name + ".c"), "-o", binary,
            ], check=True)
            subprocess.run([binary], check=True)


if __name__ == "__main__":
    main()
