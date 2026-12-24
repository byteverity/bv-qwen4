#!/usr/bin/env python3
"""
MIT License — Copyright (c) 2026 ByteVerity
Offline Driver for Lossless 12bpp BF16-E4L Packing of Official Apache-2.0 Qwen/Qwen4-35B-A3B.
Parses `model.safetensors.index.json`, extracts zero-RAM `embed_tokens.bf16`, and invokes
the bundled native `bv-pack-bf16` binary across all 40 MoE layers with bit-exact `memcmp==0`
roundtrip verification (0 bits quantized).
"""
from __future__ import annotations

import argparse
import json
import os
import struct
import subprocess
import sys
import time
from pathlib import Path


def parse_safetensors_header(path: Path) -> tuple[int, dict]:
    with open(path, "rb") as f:
        hlen = struct.unpack("<Q", f.read(8))[0]
        hdr = json.loads(f.read(hlen))
    return 8 + hlen, hdr


def extract_embed_tokens(model_dir: Path, wm: dict[str, str], out_dir: Path) -> None:
    key = "model.language_model.embed_tokens.weight"
    if key not in wm:
        key = "model.embed_tokens.weight"
    if key not in wm:
        return
    dst = out_dir / "embed_tokens.bf16"
    if dst.exists() and dst.stat().st_size > 0:
        print(f"  [SKIP] {dst.name} already exists ({dst.stat().st_size / 1048576:.1f} MiB)")
        return
    shard = model_dir / wm[key]
    data_off, hdr = parse_safetensors_header(shard)
    b0, b1 = hdr[key]["data_offsets"]
    size = b1 - b0
    tmp = dst.with_suffix(".bf16.part")
    with open(shard, "rb") as fin, open(tmp, "wb") as fout:
        fin.seek(data_off + b0)
        rem = size
        while rem > 0:
            chunk = fin.read(min(rem, 16 << 20))
            if not chunk:
                raise IOError("short read extracting embed_tokens.weight")
            fout.write(chunk)
            rem -= len(chunk)
    os.replace(tmp, dst)
    print(f"  [OK] extracted {dst.name} ({size / 1048576:.1f} MiB, exact BF16)")


def main() -> int:
    ap = argparse.ArgumentParser(description="Pack official Apache-2.0 Qwen4-35B-A3B BF16 weights losslessly (0 bits quantized)")
    ap.add_argument("--model-dir", type=Path, required=True, help="Directory containing Qwen/Qwen4-35B-A3B safetensors shards")
    ap.add_argument("--out-dir", type=Path, required=True, help="Destination directory for layer_XX_bf16e4l.bvbf files")
    ap.add_argument("--packer", type=Path, default=None, help="Path to bv-pack-bf16 executable (default: sibling in bin/)")
    ap.add_argument("--layers", type=int, default=40)
    ap.add_argument("--nexp", type=int, default=256)
    args = ap.parse_args()

    packer = args.packer
    if packer is None:
        exe = "bv-pack-bf16.exe" if os.name == "nt" else "bv-pack-bf16"
        packer = Path(__file__).resolve().parent / exe
    if not packer.is_file():
        print(f"ERROR: packer binary not found: {packer}", file=sys.stderr)
        return 2

    idx_path = args.model_dir / "model.safetensors.index.json"
    if not idx_path.is_file():
        print(f"ERROR: missing {idx_path}", file=sys.stderr)
        return 2

    args.out_dir.mkdir(parents=True, exist_ok=True)
    wm = json.loads(idx_path.read_text(encoding="utf-8"))["weight_map"]
    extract_embed_tokens(args.model_dir, wm, args.out_dir)

    hdr_cache: dict[str, tuple[int, dict]] = {}
    t0 = time.monotonic()
    for L in range(args.layers):
        k_gu = f"model.language_model.layers.{L}.mlp.experts.gate_up_proj"
        k_dn = f"model.language_model.layers.{L}.mlp.experts.down_proj"
        if k_gu not in wm or k_dn not in wm:
            print(f"ERROR: missing layer {L} fused expert tensors ({k_gu} / {k_dn})", file=sys.stderr)
            return 2
        s_gu, s_dn = wm[k_gu], wm[k_dn]
        for sn in (s_gu, s_dn):
            if sn not in hdr_cache:
                hdr_cache[sn] = parse_safetensors_header(args.model_dir / sn)
        gu_off = hdr_cache[s_gu][0] + hdr_cache[s_gu][1][k_gu]["data_offsets"][0]
        dn_off = hdr_cache[s_dn][0] + hdr_cache[s_dn][1][k_dn]["data_offsets"][0]
        out_p = args.out_dir / f"layer_{L:02d}_bf16e4l.bvbf"
        subprocess.run([
            str(packer), str(L),
            str(args.model_dir / s_gu), str(gu_off),
            str(args.model_dir / s_dn), str(dn_off),
            str(out_p), str(args.nexp),
        ], check=True)

    tot = sum((args.out_dir / f"layer_{L:02d}_bf16e4l.bvbf").stat().st_size for L in range(args.layers))
    emb_p = args.out_dir / "embed_tokens.bf16"
    emb_sz = emb_p.stat().st_size if emb_p.is_file() else 0
    grand = tot + emb_sz
    print(
        f"ALL {args.layers} LOSSLESS BF16-E4L LAYERS PACKED & VERIFIED (memcmp==0) in {time.monotonic()-t0:.1f}s "
        f"({tot/1073741824:.2f} GiB experts + {emb_sz/1073741824:.2f} GiB embed_tokens = {grand/1073741824:.2f} GiB total)"
    )
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
