#!/usr/bin/env python3
"""Parse .tel netlist files and extract package/net connectivity summary.

Designed for segmented text netlists with sections like:
$PACKAGES
$NETS
$END
"""

from __future__ import annotations

import argparse
import json
import re
from collections import defaultdict
from pathlib import Path
from typing import Dict, List


def read_text_with_fallback(path: Path) -> str:
    encodings = ["utf-8-sig", "utf-8", "gb18030", "gbk", "latin-1"]
    for enc in encodings:
        try:
            return path.read_text(encoding=enc)
        except UnicodeDecodeError:
            continue
    return path.read_text(errors="replace")


def sectionize(lines: List[str]) -> Dict[str, List[str]]:
    sections: Dict[str, List[str]] = defaultdict(list)
    current = ""
    for raw in lines:
        line = raw.rstrip("\n\r")
        if not line.strip():
            continue
        if line.startswith("$"):
            current = line.strip().upper()
            sections[current]
            continue
        if current:
            sections[current].append(line)
    return sections


def parse_packages(lines: List[str]) -> List[dict]:
    out = []
    for line in lines:
        if ";" not in line or "!" not in line:
            continue
        left, refs = line.split(";", 1)
        parts = [p.strip() for p in left.split("!")]
        if len(parts) < 2:
            continue
        footprint = parts[0]
        mfr_part = parts[1]
        value = parts[2] if len(parts) > 2 else ""
        refdes = [r.strip() for r in refs.split() if r.strip()]
        out.append(
            {
                "footprint": footprint,
                "part": mfr_part,
                "value": value,
                "refdes": refdes,
            }
        )
    return out


def _split_nodes(text: str) -> List[str]:
    # Nodes look like U1.14, R3.2, H1.7 and are comma/space separated.
    text = text.replace(",", " ")
    return [t for t in text.split() if t]


def parse_nets(lines: List[str]) -> Dict[str, List[str]]:
    nets: Dict[str, List[str]] = {}
    current_net = None
    buf = ""

    def flush() -> None:
        nonlocal current_net, buf
        if current_net is None:
            return
        nodes = _split_nodes(buf)
        if current_net in nets:
            nets[current_net].extend(nodes)
        else:
            nets[current_net] = nodes
        current_net = None
        buf = ""

    for line in lines:
        if ";" in line:
            flush()
            name_part, nodes_part = line.split(";", 1)
            net_name = name_part.strip().strip("'")
            current_net = net_name
            buf = nodes_part.strip()
            continue

        # Continuation of previous net, often starts with spaces and commas.
        if current_net is not None:
            buf += " " + line.strip()

    flush()

    # Normalize duplicate nodes while preserving order.
    for net, nodes in list(nets.items()):
        seen = set()
        dedup = []
        for n in nodes:
            if n not in seen:
                dedup.append(n)
                seen.add(n)
        nets[net] = dedup

    return nets


def build_component_to_nets(nets: Dict[str, List[str]]) -> Dict[str, List[dict]]:
    comp_map: Dict[str, List[dict]] = defaultdict(list)
    pat = re.compile(r"^([A-Za-z_][A-Za-z0-9_-]*)\.(\d+)$")
    for net, nodes in nets.items():
        for node in nodes:
            m = pat.match(node)
            if not m:
                continue
            ref, pin = m.group(1), m.group(2)
            comp_map[ref].append({"pin": pin, "net": net})

    for ref, items in list(comp_map.items()):
        items.sort(key=lambda x: int(x["pin"]))
        comp_map[ref] = items

    return dict(comp_map)


def summarize(packages: List[dict], nets: Dict[str, List[str]]) -> dict:
    total_refdes = sum(len(p["refdes"]) for p in packages)
    return {
        "package_rows": len(packages),
        "components": total_refdes,
        "nets": len(nets),
        "max_fanout_net": max(
            ({"name": n, "nodes": len(v)} for n, v in nets.items()),
            key=lambda x: x["nodes"],
            default={"name": "", "nodes": 0},
        ),
    }


def main() -> None:
    parser = argparse.ArgumentParser(description="Parse .tel netlist and emit JSON summary")
    parser.add_argument("input", type=Path, help="Path to .tel file")
    parser.add_argument(
        "--output",
        type=Path,
        default=None,
        help="Output JSON path (default: <input>.parsed.json)",
    )
    args = parser.parse_args()

    text = read_text_with_fallback(args.input)
    sections = sectionize(text.splitlines())

    packages = parse_packages(sections.get("$PACKAGES", []))
    nets = parse_nets(sections.get("$NETS", []))
    comp_map = build_component_to_nets(nets)

    data = {
        "source": str(args.input),
        "summary": summarize(packages, nets),
        "packages": packages,
        "nets": nets,
        "component_to_nets": comp_map,
    }

    out_path = args.output or args.input.with_suffix(args.input.suffix + ".parsed.json")
    out_path.write_text(json.dumps(data, ensure_ascii=False, indent=2), encoding="utf-8")
    print(f"Wrote: {out_path}")
    print(
        f"Summary: components={data['summary']['components']}, nets={data['summary']['nets']}, "
        f"max_fanout={data['summary']['max_fanout_net']['name']}({data['summary']['max_fanout_net']['nodes']})"
    )


if __name__ == "__main__":
    main()
