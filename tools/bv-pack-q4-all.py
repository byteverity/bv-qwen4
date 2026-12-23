#!/usr/bin/env python3
"""
Apache License, Version 2.0 — Copyright (c) 2026 ByteVerity
GGUF parser & qwen4exp config/tokenizer extraction adapted from the open-source
Colibri GGUF importer (https://github.com/JustVugg/colibri, Apache-2.0).

One-command offline Q4 GGUF preparation for official Apache-2.0 Qwen4-35B-A3B GGUF
(e.g. unsloth/Qwen4-35B-A3B-GGUF UD-Q4_K_XL, pure Python 3 stdlib, zero pip deps):
  1. Parses the GGUF header (including split -00001-of-00002.gguf files) and writes
     `<out_dir>/model/{config.json,tokenizer.json,tokenizer_config.json,generation_config.json,gguf.json}`
     pointing in-place at the unmodified GGUF weights (zero extra copy of dense weights).
  2. Invokes the bundled native `bv-pack-q4` binary to write 4 KiB-aligned lossless
     pre-interleaved routed expert slabs into `<out_dir>/experts_q4/layer_XX_gguf.bvq4`
     with memcmp==0 verification on every layer.
  3. Output layout is directly ready for:
       ./bv-qwen4 setup-model --import <out_dir> --probe-storage
"""
from __future__ import annotations

import argparse
import json
import os
import re
import struct
import subprocess
import sys
from pathlib import Path

GGUF_MAGIC = b"GGUF"
DEFAULT_ALIGNMENT = 32
SUPPORTED_VERSIONS = (1, 2, 3)
MAX_METADATA_ITEMS = 1 << 22
MAX_METADATA_DEPTH = 64
MAX_TENSORS = 1 << 24

GGML_TYPE_RAW = {
    0: ("F32", 4), 1: ("F16", 2), 24: ("I8", 1), 25: ("I16", 2),
    26: ("I32", 4), 27: ("I64", 8), 28: ("F64", 8), 30: ("BF16", 2),
}
GGML_TYPE_BLOCK = {
    2: ("Q4_0", 32, 18), 3: ("Q4_1", 32, 20), 6: ("Q5_0", 32, 22), 7: ("Q5_1", 32, 24),
    8: ("Q8_0", 32, 34), 9: ("Q8_1", 32, 36), 10: ("Q2_K", 256, 84), 11: ("Q3_K", 256, 110),
    12: ("Q4_K", 256, 144), 13: ("Q5_K", 256, 176), 14: ("Q6_K", 256, 210), 15: ("Q8_K", 256, 292),
    16: ("IQ2_XXS", 256, 66), 17: ("IQ2_XS", 256, 74), 18: ("IQ3_XXS", 256, 98), 19: ("IQ1_S", 256, 50),
    20: ("IQ4_NL", 32, 18), 21: ("IQ3_S", 256, 110), 22: ("IQ2_S", 256, 82), 23: ("IQ4_XS", 256, 136),
    29: ("IQ1_M", 256, 56), 34: ("TQ1_0", 256, 54), 35: ("TQ2_0", 256, 66), 39: ("MXFP4", 32, 17),
    40: ("NVFP4", 64, 36), 41: ("Q1_0", 128, 18), 42: ("Q2_0", 64, 18), 43: ("MXFP8", 32, 33),
}

_SCALAR_FORMATS = {
    0: ("B", int), 1: ("b", int), 2: ("H", int), 3: ("h", int), 4: ("I", int),
    5: ("i", int), 6: ("f", float), 10: ("Q", int), 11: ("q", int), 12: ("d", float),
}


class GGUFError(ValueError):
    pass


class GGUFHeaderReader:
    def __init__(self, path: Path) -> None:
        self.path = str(path)
        self.f = open(path, "rb")
        self.file_size = os.fstat(self.f.fileno()).st_size
        self.alignment = DEFAULT_ALIGNMENT
        self.metadata: dict = {}
        self.tensors: list[dict] = []
        try:
            self._parse()
        finally:
            self.f.close()

    def _read_exact(self, count: int, ctx: str) -> bytes:
        if count < 0 or self.f.tell() + count > self.file_size:
            raise GGUFError(f"{self.path}: truncated reading {ctx}")
        data = self.f.read(count)
        if len(data) != count:
            raise GGUFError(f"{self.path}: short read reading {ctx}")
        return data

    def _u32(self, ctx: str) -> int:
        return struct.unpack("<I", self._read_exact(4, ctx))[0]

    def _u64(self, ctx: str) -> int:
        return struct.unpack("<Q", self._read_exact(8, ctx))[0]

    def _str(self, ctx: str) -> str:
        n = self._u64(f"{ctx} len")
        if n > (1 << 31):
            raise GGUFError(f"{self.path}: unreasonable string len {n}")
        return self._read_exact(n, ctx).decode("utf-8")

    def _val(self, vt: int, depth: int = 0):
        if vt == 8:
            return self._str("meta str")
        if vt == 7:
            b = self._read_exact(1, "meta bool")[0]
            if b not in (0, 1):
                raise GGUFError(f"{self.path}: invalid bool {b}")
            return bool(b)
        if vt == 9:
            if depth >= MAX_METADATA_DEPTH:
                raise GGUFError(f"{self.path}: array nesting too deep")
            et = self._u32("arr elem type")
            cnt = self._u64("arr len")
            if cnt > MAX_METADATA_ITEMS:
                raise GGUFError(f"{self.path}: array len {cnt} exceeds cap")
            return [self._val(et, depth + 1) for _ in range(cnt)]
        if vt in _SCALAR_FORMATS:
            fmt, cast = _SCALAR_FORMATS[vt]
            return cast(struct.unpack("<" + fmt, self._read_exact(struct.calcsize(fmt), "meta scalar"))[0])
        raise GGUFError(f"{self.path}: unknown metadata value type {vt}")

    def _parse(self) -> None:
        if self._read_exact(4, "magic") != GGUF_MAGIC:
            raise GGUFError(f"{self.path}: not a GGUF file")
        ver = self._u32("version")
        if ver not in SUPPORTED_VERSIONS:
            raise GGUFError(f"{self.path}: unsupported GGUF version {ver}")
        n_tensors = self._u64("tensor count")
        n_kv = self._u64("kv count")
        if n_kv > MAX_METADATA_ITEMS or n_tensors > MAX_TENSORS:
            raise GGUFError(f"{self.path}: header counts out of bounds")
        for _ in range(n_kv):
            k = self._str("meta key")
            vt = self._u32("meta type")
            self.metadata[k] = self._val(vt)
        align = self.metadata.get("general.alignment")
        if align is not None:
            self.alignment = int(align)
        for _ in range(n_tensors):
            name = self._str("tensor name")
            nd = self._u32("tensor rank")
            dims = [self._u64("tensor dim") for _ in range(nd)]
            gt = self._u32("tensor type")
            off = self._u64("tensor offset")
            self.tensors.append({"name": name, "dims": dims, "ggml_type": gt, "offset": off})


def resolve_gguf_parts(path: Path) -> tuple[Path, list[Path]]:
    p = path.resolve()
    if p.is_dir():
        cands = sorted(p.glob("*-00001-of-*.gguf"))
        if not cands:
            cands = sorted(p.glob("*.gguf"))
        if not cands:
            sys.exit(f"Error: no .gguf file found inside {p}")
        p = cands[0]
    m = re.match(r"^(.*)-(\d{5})-of-(\d{5})\.gguf$", str(p))
    if not m:
        return p, [p]
    idx, total = int(m.group(2)), int(m.group(3))
    if idx != 1:
        p = Path(f"{m.group(1)}-00001-of-{total:05d}.gguf")
    parts = [Path(f"{m.group(1)}-{i:05d}-of-{total:05d}.gguf") for i in range(1, total + 1)]
    missing = [str(x) for x in parts if not x.is_file()]
    if missing:
        sys.exit(f"Error: split GGUF is incomplete, missing: {', '.join(missing)}")
    return p, parts


def build_qwen4exp_config(meta: dict, tensors: dict[str, dict]) -> tuple[dict, int]:
    arch = meta.get("general.architecture")
    if arch != "qwen4exp":
        sys.exit(f"Error: expected GGUF architecture 'qwen4exp' (Qwen4-35B-A3B), got {arch!r}")
    p = "qwen4exp."
    def need(k: str):
        if (p + k) not in meta:
            sys.exit(f"Error: GGUF metadata lacks {p + k}")
        return meta[p + k]

    n_mtp = int(meta.get(p + "nextn_predict_layers", 0))
    layers = int(need("block_count")) - n_mtp
    head_dim = int(need("attention.key_length"))
    rope_n = int(meta.get(p + "rope.dimension_count", head_dim))
    vh, kh = int(need("ssm.time_step_rank")), int(need("ssm.group_count"))
    inner = int(need("ssm.inner_size"))
    emb = tensors.get("token_embd.weight")
    if not emb:
        sys.exit("Error: GGUF has no token_embd.weight")
    ratios = [int(r) for r in meta.get(p + "attention.compress_ratios", [])][:layers]
    if (p + "attention.recurrent_layers") in meta:
        recurrent = [int(r) for r in meta[p + "attention.recurrent_layers"]][:layers]
    else:
        every = int(need("full_attention_interval"))
        recurrent = [int((i + 1) % every != 0) for i in range(layers)]
    ratio = int(max(ratios or [0]))
    if not ratio:
        sys.exit("Error: GGUF metadata gives no indexer compress ratio (attention.compress_ratios is all 0)")
    attn = [i for i in range(layers) if not recurrent[i]]
    idx_dim = int(need("attention.indexer.key_length"))
    kproj = tensors.get(f"blk.{attn[0]}.indexer.k_proj.weight") if attn else None
    if kproj is None:
        sys.exit("Error: GGUF has no indexer k_proj")
    ple_layers = list(meta.get(p + "ple.layers", []))
    ngram, per = int(need("ple.ngram_size")), int(need("ple.heads_per_ngram"))
    row = int(need("embedding_length_per_layer_input"))
    theta = float(meta.get(p + "rope.freq_base", 10000000.0))

    cfg = {
        "model_type": "qwen4_exp_text",
        "architectures": ["Qwen4ExpForCausalLM"],
        "hidden_size": int(need("embedding_length")),
        "num_hidden_layers": layers,
        "vocab_size": int(emb["dims"][1]),
        "max_position_embeddings": int(meta.get(p + "context_length", 262144)),
        "eos_token_id": int(meta.get(p + "ple.eos_token_id", meta.get("tokenizer.ggml.eos_token_id", -1))),
        "rms_norm_eps": float(meta.get(p + "attention.layer_norm_rms_epsilon", 1e-6)),
        "rope_parameters": {"rope_type": "default", "rope_theta": theta, "partial_rotary_factor": rope_n / head_dim},
        "partial_rotary_factor": rope_n / head_dim,
        "hc_count": int(need("hyper_connection.count")),
        "hc_lowrank": int(need("hyper_connection.low_rank")),
        "num_attention_heads": int(need("attention.head_count")),
        "num_key_value_heads": int(need("attention.head_count_kv")),
        "head_dim": head_dim,
        "indexer_n_heads": int(need("attention.indexer.head_count")),
        "indexer_kv_heads": int(kproj["dims"][1]) // idx_dim,
        "indexer_head_dim": idx_dim,
        "indexer_budget": int(need("attention.indexer.top_k")),
        "indexer_compress_ratio": ratio,
        "num_experts": int(need("expert_count")),
        "num_experts_per_tok": int(need("expert_used_count")),
        "moe_intermediate_size": int(need("expert_feed_forward_length")),
        "shared_expert_intermediate_size": int(meta.get(p + "expert_shared_feed_forward_length", need("expert_feed_forward_length"))),
        "norm_topk_prob": True,
        "linear_num_key_heads": kh,
        "linear_num_value_heads": vh,
        "linear_key_head_dim": int(need("ssm.state_size")),
        "linear_value_head_dim": inner // vh,
        "linear_conv_kernel_dim": int(need("ssm.conv_kernel")),
        "layer_types": ["linear_attention" if r else "full_attention" for r in recurrent],
        "ple_layer_ids": [int(i) + 1 for i in ple_layers],
        "ngram_size": ngram,
        "heads_per_ngram": per,
        "ple_conv_kernel_size": int(need("ple.conv_kernel")),
        "ple_embed_dim": row * (ngram - 1) * per,
        "split_ngram_parts": 1,
        "hidden_act": "silu",
        "output_gate_type": "sigmoid",
        "attention_bias": False,
        "tie_word_embeddings": False,
    }
    return cfg, layers


def build_tokenizer_files(meta: dict) -> tuple[dict, dict, dict]:
    toks = meta.get("tokenizer.ggml.tokens")
    if not toks:
        sys.exit("Error: GGUF carries no tokenizer (tokenizer.ggml.tokens)")
    types = meta.get("tokenizer.ggml.token_type") or [1] * len(toks)
    kinds = [int(types[i]) if i < len(types) else 1 for i in range(len(toks))]
    tail = len(toks)
    while tail > 0 and kinds[tail - 1] in (3, 4):
        tail -= 1
    vocab, added = {}, []
    for i, t in enumerate(toks):
        if kinds[i] in (3, 4):
            added.append({
                "id": i, "content": t, "single_word": False, "lstrip": False,
                "rstrip": False, "normalized": False, "special": kinds[i] == 3,
            })
        if kinds[i] not in (3, 4) or i < tail:
            vocab[t] = i
    merges = list(meta.get("tokenizer.ggml.merges") or [])
    tok = {
        "version": "1.0",
        "added_tokens": added,
        "pre_tokenizer": {"type": "ByteLevel", "add_prefix_space": False, "use_regex": True},
        "decoder": {"type": "ByteLevel", "add_prefix_space": True, "trim_offsets": True, "use_regex": True},
        "model": {
            "type": "BPE", "dropout": None, "unk_token": None,
            "continuing_subword_prefix": None, "end_of_word_suffix": None,
            "fuse_unk": False, "byte_fallback": False,
            "vocab": vocab, "merges": merges,
        },
    }
    ids = {k: meta.get(f"tokenizer.ggml.{k}_token_id") for k in ("bos", "eos", "padding")}
    tok_name = lambda i: toks[int(i)] if i is not None and int(i) < len(toks) else None
    tcfg = {
        "chat_template": meta.get("tokenizer.chat_template"),
        "bos_token": tok_name(ids["bos"]),
        "eos_token": tok_name(ids["eos"]),
        "pad_token": tok_name(ids["padding"]),
        "add_bos_token": bool(meta.get("tokenizer.ggml.add_bos_token", False)),
    }
    eos = [int(ids["eos"])] if ids["eos"] is not None else []
    for extra in ("<|endoftext|>", "<|im_end|>"):
        if extra in toks and toks.index(extra) not in eos:
            eos.append(toks.index(extra))
    gen = {"eos_token_id": eos, "bos_token_id": ids["bos"], "pad_token_id": ids["padding"]}
    return tok, tcfg, gen


def main() -> int:
    ap = argparse.ArgumentParser(
        description="One-command offline Q4 GGUF importer + 4 KiB-aligned lossless expert packer for Qwen4-35B-A3B"
    )
    ap.add_argument("--gguf", type=Path, required=True, help="Path to part 1 .gguf file (or directory containing split .gguf files)")
    ap.add_argument("--out-dir", type=Path, required=True, help="Output directory (creates <out-dir>/model/ and <out-dir>/experts_q4/)")
    ap.add_argument("--packer", type=Path, default=None, help="Path to bv-pack-q4 executable (default: sibling in bin/)")
    ap.add_argument("--metadata-only", action="store_true", help="Only generate <out-dir>/model/ metadata (skip invoking bv-pack-q4)")
    args = ap.parse_args()

    part1, parts = resolve_gguf_parts(args.gguf)
    print(f"[1/2] Parsing GGUF headers ({len(parts)} part(s), starting at {part1.name})...", flush=True)
    readers = [GGUFHeaderReader(p) for p in parts]
    meta = readers[0].metadata
    tensors: dict[str, dict] = {}
    for r in readers:
        for t in r.tensors:
            tensors[t["name"]] = t

    cfg, layers = build_qwen4exp_config(meta, tensors)
    tok, tcfg, gen = build_tokenizer_files(meta)

    out_root = args.out_dir.resolve()
    model_dir = out_root / "model"
    pack_dir = out_root / "experts_q4"
    model_dir.mkdir(parents=True, exist_ok=True)
    pack_dir.mkdir(parents=True, exist_ok=True)

    (model_dir / "config.json").write_text(json.dumps(cfg, indent=2) + "\n", encoding="utf-8")
    (model_dir / "tokenizer.json").write_text(json.dumps(tok, ensure_ascii=False), encoding="utf-8")
    (model_dir / "tokenizer_config.json").write_text(json.dumps(tcfg, ensure_ascii=False, indent=2) + "\n", encoding="utf-8")
    (model_dir / "generation_config.json").write_text(json.dumps(gen, indent=2) + "\n", encoding="utf-8")
    (model_dir / "gguf.json").write_text(json.dumps({
        "format": "bv-gguf-link-v1",
        "gguf": str(part1),
        "mode": "link",
        "arch": "qwen4exp",
        "parts": len(parts),
        "size": sum(p.stat().st_size for p in parts),
    }, indent=2) + "\n", encoding="utf-8")
    print(f"  [OK] Wrote {model_dir}/{{config.json,tokenizer.json,tokenizer_config.json,generation_config.json,gguf.json}} ({layers} layers)", flush=True)

    if args.metadata_only:
        return 0

    packer = args.packer
    if packer is None:
        sfx = ".exe" if os.name == "nt" else ""
        packer = Path(__file__).resolve().parent / f"bv-pack-q4{sfx}"
    if not packer.is_file():
        sys.exit(f"Error: native packer not found at {packer}")

    print(f"[2/2] Packing 40 routed expert layers losslessly into {pack_dir} via {packer.name}...", flush=True)
    r = subprocess.run([str(packer), str(part1), str(pack_dir)])
    if r.returncode != 0:
        return r.returncode

    print(f"\n[DONE] Q4 GGUF model + packed experts ready at {out_root}")
    print(f"Next step:\n  ./bv-qwen4 setup-model --import {out_root} --probe-storage")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
