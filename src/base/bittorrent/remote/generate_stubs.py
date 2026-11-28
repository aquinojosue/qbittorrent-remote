#!/usr/bin/env python3
"""Regenerate the remote backend interface stubs.

The native GUI is built on the abstract BitTorrent::Session / BitTorrent::Torrent
interfaces. When upstream adds, removes or changes a pure virtual method, rerun this
script so RemoteSessionBase / RemoteTorrentBase keep implementing the full interface:

    python3 src/base/bittorrent/remote/generate_stubs.py

It only (re)writes remotesessionbase.* and remotetorrentbase.* in this directory.
"""
import re
import sys
from pathlib import Path

REPO_ROOT = Path(__file__).resolve().parents[4]
SRC = REPO_ROOT / "src"
OUT = SRC / "base" / "bittorrent" / "remote"

NUMERIC = {
    "int", "qsizetype", "std::size_t", "size_t", "qreal", "qlonglong", "qint64",
    "quint64", "quint16", "quint32", "qint32", "int64_t", "uint64_t",
}


def strip_comments(text: str) -> str:
    text = re.sub(r"/\*.*?\*/", "", text, flags=re.S)
    text = re.sub(r"//[^\n]*", "", text)
    return text


def split_top_level(params: str) -> list[str]:
    parts, depth, current = [], 0, []
    for ch in params:
        if ch in "(<[{":
            depth += 1
        elif ch in ")>]}":
            depth -= 1
        if ch == "," and depth == 0:
            parts.append("".join(current).strip())
            current = []
        else:
            current.append(ch)
    tail = "".join(current).strip()
    if tail:
        parts.append(tail)
    return parts


def strip_defaults(params: str) -> str:
    out = []
    for part in split_top_level(params):
        # cut a top-level '=' default
        depth = 0
        cut = len(part)
        for i, ch in enumerate(part):
            if ch in "(<[{":
                depth += 1
            elif ch in ")>]}":
                depth -= 1
            elif ch == "=" and depth == 0:
                cut = i
                break
        out.append(part[:cut].strip())
    return ", ".join(out)


def default_body(ret: str, stars: str) -> str:
    r = ret.strip()
    if stars and "*" in stars:
        return "return {};"
    if stars and "&" in stars:
        base = r
        if base.startswith("const "):
            base = base[len("const "):].strip()
        return f"static const {base} defaultValue {{}};\n    return defaultValue;"
    if r == "void":
        return ""
    if r == "bool":
        return "return false;"
    if r in NUMERIC:
        return "return 0;"
    if r.endswith("&"):
        base = r[:-1].strip()
        if base.startswith("const "):
            base = base[len("const "):].strip()
        return f"static const {base} defaultValue {{}};\n    return defaultValue;"
    return "return {};"


def extract(header: Path) -> list[tuple[str, str, str, str, str]]:
    text = strip_comments(header.read_text())
    methods = []
    for m in re.finditer(r"\bvirtual\s+(.+?)=\s*0\s*;", text, flags=re.S):
        decl = " ".join(m.group(1).split())
        idx = decl.find("(")
        if idx < 0:
            continue
        before = decl[:idx].strip()
        nm = re.search(r"([*&]*)\s*(\w+)$", before)
        if not nm:
            continue
        stars, name = nm.group(1), nm.group(2)
        ret = before[: nm.start()].strip()
        depth, close = 0, -1
        for i in range(idx, len(decl)):
            if decl[i] == "(":
                depth += 1
            elif decl[i] == ")":
                depth -= 1
                if depth == 0:
                    close = i
                    break
        if close < 0:
            continue
        params = decl[idx + 1: close].strip()
        quals = decl[close + 1:].strip()
        quals = " ".join(q for q in quals.split() if q in ("const", "noexcept"))
        methods.append((ret, stars, name, params, quals))
    return methods


def emit(manager: str, bases: str, methods, header_extra: str, cpp_includes: list[str]):
    hdr = OUT / f"{manager.lower()}base.h"
    src = OUT / f"{manager.lower()}base.cpp"
    cls = f"{manager}Base"

    h = ["#pragma once", ""]
    h.append('#include "base/bittorrent/%s"' % header_extra)
    h.append("")
    h.append("namespace BitTorrent")
    h.append("{")
    h.append(f"class {cls} : public {bases}")
    h.append("{")
    h.append("public:")
    h.append(f"    explicit {cls}(QObject *parent = nullptr) : {bases}(parent) {{}}")
    h.append("")
    for ret, stars, name, params, quals in methods:
        q = f" {quals}" if quals else ""
        p = strip_defaults(params)
        h.append(f"    {ret} {stars}{name}({p}){q} override;")
    h.append("};")
    h.append("}")
    h.append("")
    hdr.write_text("\n".join(h))

    c = [f'#include "{hdr.name}"', ""]
    for inc in cpp_includes:
        c.append(f"#include {inc}")
    c.append("")
    c.append("namespace BitTorrent")
    c.append("{")
    c.append("")
    for ret, stars, name, params, quals in methods:
        q = f" {quals}" if quals else ""
        p = strip_defaults(params)
        body = default_body(ret, stars)
        if manager == "RemoteTorrent":
            ret = ret.replace("StopCondition", "Torrent::StopCondition")
            p = p.replace("StopCondition", "Torrent::StopCondition")
        c.append(f"{ret} {stars}{cls}::{name}({p}){q}")
        c.append("{")
        if body:
            c.append(f"    {body}")
        c.append("}")
        c.append("")
    c.append("}")
    c.append("")
    src.write_text("\n".join(c))
    print(f"wrote {hdr} ({len(methods)} methods) and {src.name}")


def main():
    OUT.mkdir(parents=True, exist_ok=True)

    session_methods = extract(SRC / "base" / "bittorrent" / "session.h")
    emit("RemoteSession", "Session", session_methods, "session.h", [
        '<QDateTime>', '<QUrl>', '<QVariant>',
        '"base/bittorrent/cachestatus.h"',
        '"base/bittorrent/sessionstatus.h"',
        '"base/bittorrent/sharelimits.h"',
        '"base/logger.h"',
        '"base/path.h"',
    ])

    torrent_methods = extract(SRC / "base" / "bittorrent" / "torrent.h")
    content_methods = extract(SRC / "base" / "bittorrent" / "torrentcontenthandler.h")
    emit("RemoteTorrent", "Torrent", content_methods + torrent_methods, "torrent.h", [
        '<QBitArray>', '<QDateTime>', '<QFuture>', '<QList>', '<QUrl>',
        '"base/bittorrent/infohash.h"',
        '"base/bittorrent/peerinfo.h"',
        '"base/bittorrent/sharelimits.h"',
        '"base/bittorrent/sslparameters.h"',
        '"base/bittorrent/torrentinfo.h"',
        '"base/bittorrent/trackerentrystatus.h"',
        '"base/path.h"',
    ])


if __name__ == "__main__":
    sys.exit(main())