#!/usr/bin/env python3
"""按「重新克隆上游 → 覆盖汉化套件 → 重放补丁 → 验收」重建一份中文版。

上游：https://github.com/itsPLK/ps5-webkit-autoloader
本仓库是它的简体中文分支，**更新时不要在旧树上 merge/rebase**，用它重铺：

    python tools/zh-relocalize.py                    # 重建到本仓库（先 zip 备份再清空）
    python tools/zh-relocalize.py --check            # 只克隆+比对，报告上游改了什么
    python tools/zh-relocalize.py --into D:/tmp/zh    # 建到临时目录，本地原封不动
    python tools/zh-relocalize.py --source D:/clone   # 用已有的克隆，不联网
    python tools/zh-relocalize.py --ref v0.8.4        # 指定 tag / 分支

汉化分两处：

* `zh-kit/overlay/` —— 整份归我们的文件（中文 README / ARCHITECTURE / CHANGELOG / DONATE /
  pc-host 说明 / installer 页面），直接覆盖上游同名文件。
* `zh-kit/patches.json` —— 「原文 → 译文」的整块对照（页面文案 + 代码注释），
  每条都要求在上游文本里命中；对不上的列成"漂移"。

**只动自然语言**：所有补丁都写在注释或字符串字面量里，脚本最后会做一次
"两边去掉注释后代码必须一致"的断言（`frontend/autoloader/app.js` 例外，它的界面
文案本身在字符串里，比对时把字符串掏空）。
"""

from __future__ import annotations

import argparse
import json
import os
import shutil
import subprocess
import sys
import tempfile
import time
import zipfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
KIT = ROOT / "zh-kit"
UPSTREAM = "https://github.com/itsPLK/ps5-webkit-autoloader"
SKIP_DIRS = {".git", "__pycache__", "build", "zh-kit", "out", "node_modules"}

# 这些文件里连字符串内容都改过（界面文案），代码比对时把字符串掏空
STRING_TARGETS = {"frontend/autoloader/app.js", "src/main.c", "src/http_server.c"}

# 这些文件的断言本身就是界面文案（正则字面量），译了才对得上界面，跳过代码一致性比对
SKIP_CODE_CHECK = {"tools/test_installer.js", "tools/test_selection_flow.js"}


def log(msg: str = "") -> None:
    print(msg, flush=True)


def run(cmd: list[str], cwd: Path, env: dict | None = None) -> tuple[int, str]:
    p = subprocess.run(cmd, cwd=str(cwd), capture_output=True, text=True,
                       encoding="utf-8", errors="replace", env={**os.environ, **(env or {})})
    return p.returncode, (p.stdout or "") + (p.stderr or "")


def purge(path: Path) -> None:
    """逐文件删除（有些环境给 shutil.rmtree 套了回收站，会失败）。"""
    if not path.exists():
        return
    for e in sorted(path.rglob("*"), key=lambda x: len(x.parts), reverse=True):
        try:
            e.rmdir() if e.is_dir() and not e.is_symlink() else e.unlink()
        except OSError as err:
            log(f"  [warn] 删不掉 {e}: {err}")
    try:
        path.rmdir()
    except OSError as err:
        log(f"  [warn] 删不掉 {path}: {err}")


def backup(dest: Path) -> Path:
    target = dest.parent / f"{dest.name}_bak_{time.strftime('%Y%m%d-%H%M%S')}.zip"
    skipped = 0
    with zipfile.ZipFile(target, "w", zipfile.ZIP_DEFLATED) as zf:
        for p in dest.rglob("*"):
            if not p.is_file() or any(part in SKIP_DIRS for part in p.relative_to(dest).parts):
                continue
            try:
                zf.write(p, p.relative_to(dest))
            except OSError:
                # 第三方子模块里偶尔有读不了的怪文件，备份里跳过即可
                skipped += 1
    if skipped:
        log(f"  （备份跳过 {skipped} 个读不了的文件）")
    return target


def clone(ref: str | None) -> Path:
    tmp = Path(tempfile.mkdtemp(prefix="zh-upstream-")) / "repo"
    cmd = ["git", "clone", "--depth", "1"] + (["--branch", ref] if ref else []) + [UPSTREAM, str(tmp)]
    proxy = os.environ.get("HTTPS_PROXY") or os.environ.get("https_proxy")
    if proxy:
        cmd = ["git", "-c", f"http.proxy={proxy}", "-c", f"https.proxy={proxy}", *cmd[1:]]
    log(f"$ {' '.join(cmd)}")
    p = subprocess.run(cmd, capture_output=True, text=True)
    if p.returncode:
        log(p.stdout + p.stderr)
        raise SystemExit("克隆上游失败。网络不通先设 HTTPS_PROXY（本机常用 http://127.0.0.1:10808）。")
    head = subprocess.run(["git", "log", "-1", "--format=%h %ad %s", "--date=short"],
                          cwd=str(tmp), capture_output=True, text=True).stdout.strip()
    log(f"上游版本：{head}")
    return tmp


def copy_tree(src: Path, dst: Path) -> None:
    shutil.copytree(src, dst, dirs_exist_ok=True, ignore=shutil.ignore_patterns(".git"))


def apply_overlay(dest: Path) -> int:
    n = 0
    for src in sorted((KIT / "overlay").rglob("*")):
        if src.is_file():
            rel = src.relative_to(KIT / "overlay")
            (dest / rel).parent.mkdir(parents=True, exist_ok=True)
            shutil.copy2(src, dest / rel)
            n += 1
    log(f"覆盖汉化文件：{n} 个")
    return n


def normalise_ws(text: str) -> str:
    return "\n".join(l.rstrip() for l in text.split("\n") if l.strip())


def strip_comments(src: str, hash_style: bool) -> str:
    if hash_style:
        out = []
        for line in src.split("\n"):
            if line.startswith("#!"):
                out.append(line)
                continue
            q, cut = None, len(line)
            for i, ch in enumerate(line):
                if q:
                    if ch == q:
                        q = None
                    continue
                if ch in "\"'":
                    q = ch
                elif ch == "#":
                    cut = i
                    break
            out.append(line[:cut])
        return "\n".join(out)
    out, i, n = [], 0, len(src)
    while i < n:
        c = src[i]
        if c in "\"'`":
            q = c
            out.append(c)
            i += 1
            while i < n:
                if src[i] == "\\":
                    out.append(src[i:i + 2])
                    i += 2
                    continue
                out.append(src[i])
                i += 1
                if src[i - 1] == q:
                    break
            continue
        if c == "/" and i + 1 < n and src[i + 1] == "/":
            while i < n and src[i] not in "\r\n":
                i += 1
            continue
        if c == "/" and i + 1 < n and src[i + 1] == "*":
            i += 2
            while i + 1 < n and not (src[i] == "*" and src[i + 1] == "/"):
                i += 1
            i += 2
            continue
        out.append(c)
        i += 1
    return "".join(out)


def collapse_strings(src: str) -> str:
    out, i, n = [], 0, len(src)
    while i < n:
        c = src[i]
        if c in "\"'`":
            q = c
            out.append(q + q)
            i += 1
            while i < n:
                if src[i] == "\\":
                    i += 2
                    continue
                if src[i] == q:
                    i += 1
                    break
                i += 1
            continue
        out.append(c)
        i += 1
    return "".join(out)


CODE_SUFFIX = {".c", ".h", ".js", ".py", ".sh"}


def verify(dest: Path, src: Path) -> tuple[int, list[str]]:
    """1) 编码 2) 去注释后代码必须与上游一致。"""
    bad = 0
    notes = []
    for p in sorted(dest.rglob("*")):
        if not p.is_file() or p.suffix not in {".c", ".h", ".js", ".py", ".sh", ".html", ".md", ".json"}:
            continue
        rel = p.relative_to(dest)
        if any(part in SKIP_DIRS for part in rel.parts):
            continue
        raw = p.read_bytes()
        if raw.startswith(b"\xef\xbb\xbf"):
            notes.append(f"{rel}: 带 BOM")
            bad += 1
            continue
        try:
            text = raw.decode("utf-8")
        except UnicodeDecodeError as err:
            notes.append(f"{rel}: 非 UTF-8（{err}）")
            bad += 1
            continue
        if "\ufffd" in text:
            notes.append(f"{rel}: 含 U+FFFD")
            bad += 1
            continue
        if p.suffix not in CODE_SUFFIX and p.name != "Makefile":
            continue
        if rel.as_posix() in SKIP_CODE_CHECK:
            continue
        upstream = src / rel
        if not upstream.is_file():
            continue
        a = normalise_ws(strip_comments(text, p.suffix in {".py", ".sh"}))
        b = normalise_ws(strip_comments(upstream.read_bytes().decode("utf-8"), p.suffix in {".py", ".sh"}))
        if rel.as_posix() in STRING_TARGETS:
            a, b = collapse_strings(a), collapse_strings(b)
        if a != b:
            notes.append(f"{rel}: 去注释后与上游不一致")
            bad += 1
    return bad, notes


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__,
                                 formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--ref", default=None)
    ap.add_argument("--dest", default=str(ROOT))
    ap.add_argument("--into", default=None)
    ap.add_argument("--source", default=None)
    ap.add_argument("--check", action="store_true")
    args = ap.parse_args()

    if not (KIT / "overlay").is_dir() or not (KIT / "patches.json").is_file():
        raise SystemExit(f"zh-kit 不完整：{KIT}")

    src = Path(args.source).resolve() if args.source else clone(args.ref)
    if not (src / "frontend" / "installer-page" / "index.html").is_file():
        raise SystemExit(f"{src} 看起来不是这个项目的源码树")

    dest = Path(args.into or args.dest).resolve()
    if args.check:
        log("\n--check：只报告，不写任何文件")
        diffs = []
        for p in sorted(src.rglob("*")):
            rel = p.relative_to(src)
            if not p.is_file() or any(part in SKIP_DIRS for part in rel.parts):
                continue
            q = dest / rel
            if not q.is_file():
                diffs.append(f"只有上游有：{rel}")
            elif q.read_bytes() != p.read_bytes():
                diffs.append(f"两边不同：{rel}")
        for d in diffs[:60]:
            log("  " + d)
        log(f"  …共 {len(diffs)} 处（含我们改过的 115 条文案/注释）" if len(diffs) > 60 else f"  共 {len(diffs)} 处")
        return 0

    if args.into:
        purge(dest)
        dest.parent.mkdir(parents=True, exist_ok=True)
    else:
        if dest.is_dir():
            log(f"已备份：{backup(dest)}")
            # 自己的工具和 zh-kit 不能跟着被清掉：清完就没法重放了
            keep = {}
            for rel in ("tools/zh-relocalize.py", "tools/refresh-zh-kit.py"):
                if (dest / rel).is_file():
                    keep[rel] = (dest / rel).read_bytes()
            for child in dest.iterdir():
                if child.name in {".git", "zh-kit"}:
                    continue
                purge(child) if child.is_dir() and not child.is_symlink() else child.unlink()
            for rel, data in keep.items():
                (dest / rel).parent.mkdir(parents=True, exist_ok=True)
                (dest / rel).write_bytes(data)
        else:
            dest.parent.mkdir(parents=True, exist_ok=True)
    copy_tree(src, dest)
    log("上游代码已铺好")

    apply_overlay(dest)

    # README.en.md = 上游 README.md 原文（这样它永远跟得上上游）
    if (src / "README.md").is_file():
        shutil.copy2(src / "README.md", dest / "README.en.md")
        log("README.en.md：由上游 README.md 生成")

    table = json.loads((KIT / "patches.json").read_text("utf-8"))["patches"]
    ok = drift = 0
    for item in table:
        path = dest / item["file"]
        if not path.is_file():
            drift += 1
            log(f"[MISS] {item['file']}（上游删了/改名了）")
            continue
        raw = path.read_bytes()
        text = raw.decode("utf-8")
        crlf = "\r\n" in text
        body = text.replace("\r\n", "\n")
        if item["new"] in body and item["old"] not in body:
            ok += 1
            continue
        if item["old"] not in body:
            drift += 1
            log(f"[CHANGED UPSTREAM] {item['file']}: {item['old'].splitlines()[0][:70]}")
            continue
        body = body.replace(item["old"], item["new"])
        path.write_bytes((body.replace("\n", "\r\n") if crlf else body).encode("utf-8"))
        ok += 1
    log(f"补丁：{ok}/{len(table)} 条已就位" + (f"，{drift} 条对不上" if drift else ""))

    bad, notes = verify(dest, src)
    log(f"校验：{'全部通过' if not bad else f'{bad} 个问题'}")
    for n in notes:
        log("  " + n)

    if drift:
        log("\n有补丁对不上 —— 上游改过那些文案/注释，对着 `git diff` 改 zh-kit/patches.json 再重跑。")
    return 1 if (bad or drift) else 0


if __name__ == "__main__":
    sys.exit(main())
