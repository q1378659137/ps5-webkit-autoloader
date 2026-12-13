#!/usr/bin/env python3
"""把这份源码打成一个 zip，放到 out/ 下。

    python tools/pack-source-zip.py

包名带版本号和日期。版本号取 `python tools/gen_version.py --print` 输出的 base 段
（本机没有 git 时会输出 `0.8.4-dev-unknown`，这里取 `0.8.4`），
所以不会和 CHANGELOG / gen_version 的口径对不上。

排除掉的东西：版本库元数据（`.git`、子模块的 gitlink 指针文件）、`__pycache__`/`*.pyc`、
构建产物（`build/ dist/ frontend/dist/`）、`out/` 自己、`*.bak`、`*.zip`、日志与 `.for_reference/`。

**不排除 `third_party/` 里的 `*.elf` / `*.bin`** —— 那是子模块自带的构建输入
（`ps5-webkit-remote-loader/shared/elfldr-ps5-v0.26.elf`、`kexp-v0.8-*.bin`），
少了它们打包出来的树编不出 payload。根目录的 `*.elf` / `*.bin` 才是产物，会排掉。

zip 里有一个顶层目录，解压不会散一地。
"""

from __future__ import annotations

import subprocess
import sys
import zipfile
from datetime import date
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
OUT = ROOT / "out"

SKIP_DIRS = {
    ".git",
    "__pycache__",
    "out",
    "build",
    "dist",
    "frontend/dist",
    "node_modules",
    ".for_reference",
}
SKIP_SUFFIX = {".pyc", ".bak", ".zip", ".log"}
SKIP_NAMES = {".DS_Store", "Thumbs.db"}
# 只排根目录下的构建产物；third_party 里的同名文件是子模块源码的一部分
ROOT_ONLY_OUTPUT = {".elf", ".bin", ".o", ".exe"}


def base_version() -> str:
    """问 gen_version 要版本，只取 base 段（丢 -dev-unknown 这类后缀）。"""
    try:
        out = subprocess.run(
            [sys.executable, str(ROOT / "tools" / "gen_version.py"), "--print"],
            cwd=ROOT, capture_output=True, text=True, timeout=60,
        ).stdout.strip()
    except Exception as exc:                      # noqa: BLE001
        raise SystemExit(f"跑不动 tools/gen_version.py：{exc}") from exc
    if not out:
        raise SystemExit("tools/gen_version.py --print 没有输出")
    return out.splitlines()[0].split("-")[0]


def skipped(path: Path, rel: Path) -> bool:
    if any(part in SKIP_DIRS for part in rel.parts):
        return True
    if any(str(rel).replace("\\", "/").startswith(d + "/") for d in SKIP_DIRS if "/" in d):
        return True
    if path.name in SKIP_NAMES or ".git" == path.name:
        return True                       # 子模块是指针文件，不是目录
    if path.suffix in SKIP_SUFFIX:
        return True
    if len(rel.parts) == 1 and path.suffix in ROOT_ONLY_OUTPUT:
        return True
    return False


def main() -> int:
    OUT.mkdir(exist_ok=True)
    name = f"ps5-webkit-autoloader-zh_v{base_version()}_{date.today():%Y%m%d}"
    target = OUT / f"{name}.zip"

    files = []
    for path in sorted(ROOT.rglob("*")):
        rel = path.relative_to(ROOT)
        if skipped(path, rel):
            continue
        if not path.is_file():
            continue
        files.append((path, rel))

    with zipfile.ZipFile(target, "w", zipfile.ZIP_DEFLATED, compresslevel=9) as zf:
        for path, rel in files:
            zf.write(path, f"{name}/{rel.as_posix()}")

    with zipfile.ZipFile(target) as zf:
        bad = zf.testzip()

    print(f"输出：{target}")
    print(f"文件数：{len(files)}   大小：{target.stat().st_size / 1024:.1f} KB   CRC：{'OK' if bad is None else bad}")
    tops = sorted({rel.parts[0] for _, rel in files})
    print("顶层：" + "  ".join(tops))
    return 0 if bad is None else 1


if __name__ == "__main__":
    sys.exit(main())
