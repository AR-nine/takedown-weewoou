"""Dry-run by default. Only generated files from the pre-9916 build layout."""
import argparse
from pathlib import Path
import hashlib
import re
import zipfile


def digest(p):
    return hashlib.sha256(p.read_bytes()).digest()


def candidates(build):
    work = build / "dual16"
    roots = [build, work, *(work / s for s in (
        "before9916", "before9816", "before9732", "before-9412", "before-latte-9323"))]
    for folder in roots:
        if not folder.exists():
            continue
        if folder.resolve() != folder or (folder / ".git").exists():
            raise ValueError(folder)
    seen = {}
    for folder in roots[2:]:
        for p in folder.glob("lib*.a"):
            if not p.is_file() or p.is_symlink():
                continue
            key = (p.name, digest(p))
            if key in seen and p.read_bytes() == seen[key].read_bytes():
                yield p
            else:
                seen[key] = p
    for p in work.glob("*.txt"):
        if not p.is_symlink() and p.is_file() and re.fullmatch(
                r"(apu|conn|ninja|runtime|nt)[0-9]{1,4}\.txt", p.name):
            if int(re.search(r"\d+", p.name)[0]) < 9900 and p.read_bytes().startswith(b"ninja: Entering"):
                yield p
    for p in build.glob("*.log"):
        if p.is_file() and not p.is_symlink() and not p.stat().st_size:
            yield p
    for name in ("finish-816.cmd", "visible-816.cmd"):
        p = build / name
        if p.is_file() and not p.is_symlink() and b"816.ps1" in p.read_bytes():
            yield p


def main():
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("--archive-and-remove", action="store_true")
    args = cli.parse_args()
    build = Path(__file__).resolve().parents[2] / "build-td-port"
    if not (build / "CMakeCache.txt").is_file():
        raise SystemExit("missing configured port build")
    paths = sorted(candidates(build))
    print(len(paths), "files,", sum(p.stat().st_size for p in paths), "bytes")
    if not args.archive_and_remove or not paths:
        return
    archive = build / "retired-pre9916.zip"
    with zipfile.ZipFile(archive, "x", zipfile.ZIP_DEFLATED) as z:
        for p in paths:
            z.write(p, p.relative_to(build).as_posix())
    with zipfile.ZipFile(archive) as z:
        if z.testzip():
            raise ValueError("archive verification failed")
        for p in paths:
            if p.resolve() != p or z.read(p.relative_to(build).as_posix()) != p.read_bytes():
                raise ValueError(p)
            p.unlink()


if __name__ == "__main__":
    main()
