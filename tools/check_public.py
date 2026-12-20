"""Check the release inventory in a checkout or a source archive."""
import hashlib
import json
from pathlib import Path
import re

ROOT = Path(__file__).resolve().parents[1]
MANIFEST = "public-files.json"
ALLOWED = {
    ".gitattributes", ".gitignore", ".github/workflows/check.yml",
    "LICENSE", "NOTICE", "README.md", "docs/design.zh-CN.md", "docs/validation.zh-CN.md",
    "firmware/ch20.ld", "firmware/ch20_policy.h", "firmware/native_window.h",
    "firmware/afon.c", "firmware/afon_entry.S", "firmware/afon.ld", "tests/test_afon.c",
    "firmware/ch_precapture.c", "firmware/ch_precapture.S", "firmware/ch_precapture_icon.inc",
    "firmware/ch_precapture_counter.h", "firmware/ch_precapture_icon.h",
    "firmware/ch_precapture_limit.h", "firmware/ch_precapture_publish.h",
    "firmware/ch_precapture_series.h", "tests/run.py", "tests/test_ch20.c",
    "tools/build.py", "tools/check_public.py",
}


def inventory():
    found = set()
    for path in ROOT.rglob("*"):
        rel = path.relative_to(ROOT)
        if rel.parts[0] == ".git":
            continue
        if path.is_symlink():
            raise SystemExit(f"Unexpected symbolic link: {rel}")
        if not path.is_dir():
            found.add(rel.as_posix())
    unexpected = found - ALLOWED - {MANIFEST}
    missing = ALLOWED - found
    if unexpected or missing:
        raise SystemExit(f"Unexpected files: {sorted(unexpected)}. Missing: {sorted(missing)}")
    records = {}
    for name in sorted(ALLOWED):
        data = (ROOT / name).read_bytes()
        text = data.decode("utf8")
        if len(data) > 160000 or "\0" in text or "\r" in text:
            raise SystemExit(f"Expected small LF-delimited text: {name}")
        if re.search(r"(?<!\w)(?:[A-Za-z]:[\\/]|/mnt/[a-z]/|/(?:home|Users)/)", text):
            raise SystemExit(f"Local path: {name}")
        if name.endswith(".md"):
            for link in re.findall(r"\]\(([^)]+)\)", text):
                if link.startswith("https://"):
                    continue
                target = ((ROOT / name).parent / link.split("#")[0]).resolve()
                if not target.is_relative_to(ROOT) or not target.is_file():
                    raise SystemExit(f"Unresolved link in {name}: {link}")
        records[name] = {"bytes": len(data), "sha256": hashlib.sha256(data).hexdigest()}
    return records


if __name__ == "__main__":
    files = inventory()
    expected = json.loads((ROOT / MANIFEST).read_bytes())
    if expected != files:
        changed = [name for name in files if files[name] != expected.get(name)]
        raise SystemExit(f"Release inventory mismatch. Changed or missing: {changed}")
    print(f"Verified {len(files)} source files plus {MANIFEST}")
