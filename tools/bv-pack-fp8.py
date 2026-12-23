#!/usr/bin/env python3
"""
MIT License — Copyright (c) 2026 ByteVerity
Bit-Exact Official Apache-2.0 FP8 (`BVF8`) Packer for Qwen/Qwen4-35B-A3B-FP8.
Copies raw F8_E4M3FN weights + [128, 128] FP32 weight_scale_inv tensors with ZERO
re-quantization into 4 KiB-aligned `layer_XX_fp8.bvf8` slabs (`3.004 MiB/expert`).
"""
from __future__ import annotations

import argparse
import concurrent.futures
import json
import os
import struct
import sys
import time
from pathlib import Path

H = 2048
INTER = 512
BLK = 128
NEXP = 256
NLAYERS = 40
W_BYTES = H * INTER
S_BYTES = (INTER // BLK) * (H // BLK) * 4
REC_HDR_PAGE = 4096
REC_BYTES = REC_HDR_PAGE + 3 * W_BYTES

OFF_GATE_S = 64
OFF_UP_S   = OFF_GATE_S + S_BYTES
OFF_DOWN_S = OFF_UP_S + S_BYTES
OFF_GATE_W = REC_HDR_PAGE
OFF_UP_W   = OFF_GATE_W + W_BYTES
OFF_DOWN_W = OFF_UP_W + W_BYTES


def load_shard_headers(fp8_dir: Path, shard_names: set[str]) -> dict[str, tuple[int, dict]]:
    out = {}
    for sn in sorted(shard_names):
        with open(fp8_dir / sn, "rb") as f:
            hlen = struct.unpack("<Q", f.read(8))[0]
            hdr = json.loads(f.read(hlen))
            out[sn] = (8 + hlen, hdr)
    return out


def read_tensor_bytes(fhs: dict[str, object], headers: dict[str, tuple[int, dict]], wm: dict[str, str], name: str) -> bytes:
    sn = wm[name]
    data_off, hdr = headers[sn]
    b0, b1 = hdr[name]["data_offsets"]
    fh = fhs[sn]
    fh.seek(data_off + b0)
    raw = fh.read(b1 - b0)
    if len(raw) != b1 - b0:
        raise IOError(f"short read {name}: {len(raw)} != {b1 - b0}")
    return raw


def pack_layer(fp8_dir: Path, out_dir: Path, layer: int, wm: dict[str, str], headers: dict[str, tuple[int, dict]]) -> tuple[int, float]:
    t0 = time.monotonic()
    out_path = out_dir / f"layer_{layer:02d}_fp8.bvf8"
    tmp_path = out_path.with_suffix(".bvf8.part")

    shards = set()
    for e in range(NEXP):
        for proj in ("gate_proj", "up_proj", "down_proj"):
            shards.add(wm[f"model.language_model.layers.{layer}.mlp.experts.{e}.{proj}.weight"])
            shards.add(wm[f"model.language_model.layers.{layer}.mlp.experts.{e}.{proj}.weight_scale_inv"])

    fhs = {sn: open(fp8_dir / sn, "rb") for sn in shards}
    try:
        file_hdr = bytearray(4096)
        struct.pack_into(
            "<8sIIIIIIQQQ", file_hdr, 0,
            b"BVFP8E43", 1, layer, NEXP, H, INTER, BLK, REC_BYTES, 0, 0,
        )
        rec_hdr = struct.pack(
            "<IIIIIIIIIIII4I",
            0x38465642, H, INTER, BLK,
            OFF_GATE_W, OFF_UP_W, OFF_DOWN_W,
            OFF_GATE_S, OFF_UP_S, OFF_DOWN_S,
            H // BLK, INTER // BLK,
            0, 0, 0, 0,
        )
        pad_tail = bytes(REC_HDR_PAGE - (OFF_DOWN_S + S_BYTES))
        with open(tmp_path, "wb") as out:
            out.write(file_hdr)
            for e in range(NEXP):
                pfx = f"model.language_model.layers.{layer}.mlp.experts.{e}"
                gw = read_tensor_bytes(fhs, headers, wm, f"{pfx}.gate_proj.weight")
                gs = read_tensor_bytes(fhs, headers, wm, f"{pfx}.gate_proj.weight_scale_inv")
                uw = read_tensor_bytes(fhs, headers, wm, f"{pfx}.up_proj.weight")
                us = read_tensor_bytes(fhs, headers, wm, f"{pfx}.up_proj.weight_scale_inv")
                dw = read_tensor_bytes(fhs, headers, wm, f"{pfx}.down_proj.weight")
                ds = read_tensor_bytes(fhs, headers, wm, f"{pfx}.down_proj.weight_scale_inv")
                assert len(gw) == W_BYTES and len(uw) == W_BYTES and len(dw) == W_BYTES
                assert len(gs) == S_BYTES and len(us) == S_BYTES and len(ds) == S_BYTES
                out.write(rec_hdr)
                out.write(gs)
                out.write(us)
                out.write(ds)
                out.write(pad_tail)
                out.write(gw)
                out.write(uw)
                out.write(dw)
        os.replace(tmp_path, out_path)
    finally:
        for fh in fhs.values():
            fh.close()
    return layer, time.monotonic() - t0


def extract_embed_tokens(fp8_dir: Path, wm: dict[str, str], out_dir: Path) -> None:
    key = "model.language_model.embed_tokens.weight"
    if key not in wm:
        key = "model.embed_tokens.weight"
    if key not in wm:
        return
    dst = out_dir / "embed_tokens.bf16"
    if dst.exists() and dst.stat().st_size > 0:
        return
    sn = wm[key]
    with open(fp8_dir / sn, "rb") as fin:
        hlen = struct.unpack("<Q", fin.read(8))[0]
        hdr = json.loads(fin.read(hlen))
        b0, b1 = hdr[key]["data_offsets"]
        fin.seek(8 + hlen + b0)
        tmp = dst.with_suffix(".bf16.part")
        rem = b1 - b0
        with open(tmp, "wb") as fout:
            while rem > 0:
                chunk = fin.read(min(rem, 16 << 20))
                if not chunk:
                    raise IOError("short read extracting embed_tokens.weight")
                fout.write(chunk)
                rem -= len(chunk)
    os.replace(tmp, dst)
    print(f"  [OK] extracted {dst.name} ({dst.stat().st_size / 1048576:.1f} MiB)")


def main() -> int:
    ap = argparse.ArgumentParser(description="Pack official Apache-2.0 Qwen4-35B-A3B-FP8 weights bit-exact")
    ap.add_argument("--model-dir", type=Path, required=True, help="Directory containing Qwen/Qwen4-35B-A3B-FP8 shards")
    ap.add_argument("--out-dir", type=Path, required=True, help="Destination directory for layer_XX_fp8.bvf8 files")
    ap.add_argument("--workers", type=int, default=4)
    args = ap.parse_args()

    args.out_dir.mkdir(parents=True, exist_ok=True)
    idx_path = args.model_dir / "model.safetensors.index.json"
    if not idx_path.is_file():
        print(f"ERROR: missing {idx_path}", file=sys.stderr)
        return 2
    wm = json.loads(idx_path.read_text(encoding="utf-8"))["weight_map"]
    needed_shards = {wm[k] for k in wm if ".language_model.layers." in k and ".experts." in k}
    missing = [s for s in sorted(needed_shards) if not (args.model_dir / s).exists()]
    if missing:
        print(f"ERROR: {len(missing)} shards missing (first={missing[0]})", file=sys.stderr)
        return 2

    extract_embed_tokens(args.model_dir, wm, args.out_dir)
    t0 = time.monotonic()
    headers = load_shard_headers(args.model_dir, needed_shards)
    print(f"Loaded {len(headers)} FP8 shard headers in {time.monotonic()-t0:.2f}s. Packing {NLAYERS} layers...", flush=True)
    with concurrent.futures.ThreadPoolExecutor(max_workers=max(1, args.workers)) as ex:
        futs = [ex.submit(pack_layer, args.model_dir, args.out_dir, l, wm, headers) for l in range(NLAYERS)]
        for fut in concurrent.futures.as_completed(futs):
            l, dt = fut.result()
            print(f"  [OK] layer_{l:02d}_fp8.bvf8 ({REC_BYTES * NEXP / 1048576:.1f} MiB in {dt:.2f}s)", flush=True)
    tot = sum((args.out_dir / f"layer_{l:02d}_fp8.bvf8").stat().st_size for l in range(NLAYERS))
    print(f"ALL {NLAYERS} OFFICIAL FP8 LAYERS PACKED BIT-EXACT in {time.monotonic()-t0:.1f}s ({tot/1073741824:.2f} GiB)")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
