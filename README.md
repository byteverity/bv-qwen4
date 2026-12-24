# ByteVerity `bv-qwen4` (v2.0.3) — Unquantized Qwen4-35B-A3B on 16 GB RAM, CPU-Only, 100% Offline

Run unmodified Apache-2.0 **Qwen4-35B-A3B** (35B main parameters, ~3B activated per token; **106 GiB** original BF16 repository) on a **16 GB RAM** computer—**CPU-only, zero GPU, zero weight quantization, zero OS swap, zero cloud calls**—alongside 7 prebuilt offline **Connect 2.0** repository & FAQ capsules and MIT tamper-evident receipt verification (`bv-cert-verify`).

At ByteVerity, we study a simple question across computer science: *how much of the memory and computation behind large workloads is actually necessary?* Rather than shrinking models through lossy weight quantization or letting OS swap thrash, `bv-qwen4` applies mathematical memory-and-work reduction to preserve exact BF16 numerical precision (`0` bits quantized) strictly inside 16 GB of CPU RAM. Local LLM inference is one public demonstration of that broader research—see [§7 (Broader Public Evaluation Portfolio)](#7-broader-byteverity-public-evaluation-portfolio) for our other downloadable releases across databases, vector search, pattern matching, compression, optimal transport, and deterministic rules (or ask the bundled `ask-byteverity` capsule offline).

> **Using a coding agent?** Point your agent directly at [`AGENTS.md`](AGENTS.md) for non-interactive setup, `--json` contracts, exit codes, and automated verification recipes.
>
> **Short on time or don't want to download 34–106 GB of weights first?** Start with [Step 1 (10-second zero-model verification)](#1-try-it-in-10-seconds-0-gb-model-download). All 7 offline capsules (`ask-byteverity`, `minbpe`, `nanogpt`, `llama-cpp`, `sqlite`, `valkey`, `personal-finance-toolkit`), deterministic rule evaluation, and MIT `bv-cert-verify` work immediately with zero model weights.

---

## 1. Try It in 10 Seconds (0 GB Model Download)

Linux x86-64 and ARM64 release binaries are **100% statically linked** (musl + static Go; zero `glibc`, `libstdc++`, or `libgomp` version lock-in) and compiled strictly with **`ZMM=0` (AVX2 only, zero AVX-512)**.

```bash
# 1. Verify archive integrity & detached Ed25519 signature (optional but recommended)
#    (macOS note: /usr/bin/openssl is LibreSSL and lacks -rawin; use Homebrew OpenSSL 3:
#     "$(brew --prefix openssl@3)/bin/openssl" pkeyutl -verify ...)
(cd releases && sha256sum -c SHA256SUMS.txt)
openssl pkeyutl -verify -pubin -inkey releases/BYTEVERITY_RELEASE_PUBKEY.pem -rawin \
  -in releases/bv-qwen4-2.0.3-linux-x86_64.tar.gz -sigfile releases/bv-qwen4-2.0.3-linux-x86_64.tar.gz.sig

# 2. Extract into a clean directory (keeps releases/ tidy) and run the < 1 second offline self-test
mkdir -p ./bv-qwen4-run && tar -xzf releases/bv-qwen4-2.0.3-linux-x86_64.tar.gz -C ./bv-qwen4-run
cd ./bv-qwen4-run/bv-qwen4-2.0.3-linux-x86_64
./verify_offline.sh

# 3. Disconnect Wi-Fi and interview ByteVerity or inspect Karpathy's minbpe source offline
./bv-qwen4 guide "How are you running an unquantized 106 GiB model in 16 GB RAM?"
./bv-qwen4 guide "Why use Connect capsules instead of fine-tuning or RAG?"
./bv-qwen4 guide "Where do DuckDB and ripgrep outperform ByteVerity?"
./bv-qwen4 guide "Can ByteVerity revoke my personal license?"
./bv-qwen4 guide "What are you unwilling to disclose, and why?"
./bv-qwen4 capsules query --capsule minbpe --level full "get_stats merge"

# 4. Verify ISA portability (ZMM=0) and static linkage yourself
python3 ./bin/verify_qwen4_parity.py --check-binary-avx2 ./bin/bv-qwen4-engine
ldd ./bin/bv-qwen4-engine ./bin/bv-cert-verify   # expected: "not a dynamic executable"
```

---

## 2. Measured Performance (Strict Cgroup RAM Cap, `0 B` Swap, `0` OOM, `0` GPU)

Every row below was measured under a hard Linux cgroup v2 `MemoryMax` + `MemorySwapMax=0` limit with `0` OOM kills and `100%` functional pass rates under default **`--profile exact` (`0-ULP` bit-exact determinism)**.

Attaching the optional Apache-2.0 **`RadixArk/Qwen4-35B-A3B-Dflash2`** draft (`790 MB`) accelerates structured code generation by **+37–52%** with **bit-exact identical (`0-ULP`) output SHA-256** (`--profile exact`). On open prose, plain mode (no draft) can be slightly faster. Both configurations are reported transparently below.

| Host (CPU / Threads / ISA) | Precision & Local Pack Size | RAM Cap (`0 B` Swap) | Optional DFlash2 Draft | Peak Cgroup RAM | Code (`U1`) Decode tok/s | Prose (`U4`) Decode tok/s | Notes |
|---|---|---:|:---:|---:|---:|---:|---|
| **Desktop** Ryzen 9 9950X3D2 (12t, `ZMM=0`) | **Lossless BF16** (`61.5 GiB` experts -> `45.2 GiB` pack, **0 bits quantized**; + `106 GiB` repo on disk) | **16 GiB** | No (plain) | 12.9–13.8 GiB | **8.4–9.1** | **7.1–7.4** | Unmodified `Qwen/Qwen4-35B-A3B` |
| **Desktop** Ryzen 9 9950X3D2 (12t, `ZMM=0`) | **Lossless BF16** (`61.5 GiB` experts -> `45.2 GiB` pack, **0 bits quantized**; + `106 GiB` repo on disk) | **16 GiB** | Yes (`790 MB`) | 12.9–15.1 GiB | **11.9–13.6** | **6.2–6.9** | `0-ULP` identical SHA-256 to plain |
| **Consumer Laptop** Intel i7-13620H (8t, AVX2-only) | **Lossless BF16** (`61.5 GiB` experts -> `45.2 GiB` pack, **0 bits quantized**; + `106 GiB` repo on disk) | **16 GiB** | No / Yes | 13.4–14.0 GiB | **3.34 / 5.08–5.88** | **3.27 / 2.86–3.14** | AVX-512 physically absent; bit-exact SHA-256 matches AMD desktop |
| **Desktop** Ryzen 9 9950X3D2 (12t, `ZMM=0`) | **Official FP8** (56 GiB -> 31 GiB, zero re-quant) | **16 GiB** | No / Yes | 14.3–14.6 GiB | **13.2 / 19.5–20.1** | **11.6** | Official `Qwen/Qwen4-35B-A3B-FP8` |
| **Consumer Laptop** Intel i7-13620H (8t, AVX2-only) | **UD-Q4_K_XL** (34 GiB -> 21 GiB) | **16 GiB** | Yes (`790 MB`) | 14.11 GiB | **12.98** (`14.08` fast) | **7.01** (`7.54` fast) | `llama.cpp 1.2.0-dev`: OOM (26s) / timeout (240s) |
| **Consumer Laptop** Intel i7-13620H (8t, AVX2-only) | **UD-Q4_K_XL** (34 GiB -> 21 GiB) | **12 GiB** | Yes (`790 MB`) | 9.99 GiB | **10.92** | — | `0-ULP` identical SHA-256 to 16 GiB |
| **Desktop** Ryzen 9 9950X3D2 (12t, `ZMM=0`) | **UD-Q4_K_XL** (34 GiB -> 21 GiB) | **8 GiB** | Yes (`790 MB`) | 6.40 GiB | **21.33** | — | `0-ULP` identical SHA-256 to 16 GiB |

> **Full benchmark tables**—including end-to-end tok/s (`e2e_tps`, which includes TTFT), cold boot times (~9–12 s), `llama.cpp 1.2.0-dev` comparison details, the 8 GiB `SWE-bench_Verified` 6-task canonical subset (`4/6` resolved in `7.601 GiB`), and ByteVerity's broader 7.04 MB public portfolio—are in [`BENCHMARKS.md`](BENCHMARKS.md).
>
> **Important clarification:** Throughput measurements above were collected inside strict Linux cgroup v2 `MemoryMax` + `MemorySwapMax=0` containers/scopes on machines with larger physical RAM (with `O_DIRECT` bypassing OS page cache for packed experts). We welcome independent reports from bare-metal 16 GB physical desktops and laptops.

---

## 3. Run Qwen4-35B-A3B Locally (Choose One Weight Tier)

All weights are official upstream **Apache-2.0** checkpoints. ByteVerity distributes **zero model weights** and never downloads them automatically—you verify the exact upstream SHA-256 digests yourself using `bin/verify_qwen4_parity.py` (`MIT`). *(The `hf` CLI comes from `huggingface_hub`: `pip install huggingface_hub`; older setups can use `huggingface-cli download`.)*

> **Already have `Qwen4-35B-A3B` weights on disk** (for example, from your Hugging Face cache, `llama.cpp`, or LM Studio)? Skip the `hf download` step below and pass your existing local folder or `.gguf` path directly to `--model-dir` / `--gguf`. Your original files are read in place, read-only, and never modified.

### Option A — Lossless Unquantized BF16 (`Qwen/Qwen4-35B-A3B`, 16 GB RAM)
- **Disk needed:** `106 GiB` unmodified HF repo (kept on disk for PLE/dense trunk) **plus** `47 GiB` one-time lossless local pack (`61.5 GiB` routed experts packed at ~`1.33×` lossless `12 bpp` into `45.2 GiB` + `0.95 GiB` `embed_tokens.bf16`; `~153 GiB` total disk; `0` bits quantized; every layer self-verifies `memcmp == 0`).
```bash
hf download Qwen/Qwen4-35B-A3B --revision c93e56b88723044caa5fb44d752795e41f7a0cc8 --local-dir ./weights/Qwen4-35B-A3B
# Verify all 33 shards against pinned upstream SHA-256s (add --quick for exact sizes + metadata SHA-256)
python3 ./bin/verify_qwen4_parity.py --verify-weights ./weights/Qwen4-35B-A3B --weight-profile bf16_hf --quick
# One-time lossless local pack (~2-4 min on NVMe SSD)
python3 ./bin/bv-pack-bf16-all.py --model-dir ./weights/Qwen4-35B-A3B --out-dir ./packed/bf16
./bv-qwen4 setup-model --import ./weights/Qwen4-35B-A3B --pack-dir ./packed/bf16 --pack-mode bf16 --probe-storage
```

### Option B — Official Apache-2.0 FP8 (`Qwen/Qwen4-35B-A3B-FP8`, 16 GB RAM)
- **Disk needed:** `56 GiB` HF repo + `31 GiB` one-time lossless local pack (zero re-quantization).
```bash
hf download Qwen/Qwen4-35B-A3B-FP8 --revision 96ea0a8503cae69ab63ba4710bce595e50d2998e --local-dir ./weights/Qwen4-35B-A3B-FP8
python3 ./bin/verify_qwen4_parity.py --verify-weights ./weights/Qwen4-35B-A3B-FP8 --weight-profile fp8_hf --quick
python3 ./bin/bv-pack-fp8.py --model-dir ./weights/Qwen4-35B-A3B-FP8 --out-dir ./packed/fp8
./bv-qwen4 setup-model --import ./weights/Qwen4-35B-A3B-FP8 --pack-dir ./packed/fp8 --pack-mode fp8 --probe-storage
```

### Option C — UD-Q4_K_XL GGUF (`unsloth/Qwen4-35B-A3B-GGUF`, 8–16 GB RAM)
- **Disk needed:** `34 GiB` GGUF shards + `21 GiB` one-time lossless local pack. Runs inside **8 GB RAM** too.
```bash
hf download unsloth/Qwen4-35B-A3B-GGUF --revision 93903a4ac761af2b3f55e5f42e42a5264031f542 \
  --include "UD-Q4_K_XL/*" --local-dir ./weights/Qwen4-35B-A3B-GGUF
python3 ./bin/verify_qwen4_parity.py --verify-weights ./weights/Qwen4-35B-A3B-GGUF/UD-Q4_K_XL --weight-profile q4_gguf --quick
# One-command GGUF metadata extraction + 4 KiB-aligned lossless expert packing
python3 ./bin/bv-pack-q4-all.py \
  --gguf ./weights/Qwen4-35B-A3B-GGUF/UD-Q4_K_XL/Qwen4-35B-A3B-UD-Q4_K_XL-00001-of-00002.gguf \
  --out-dir ./packed/q4_ready
./bv-qwen4 setup-model --import ./packed/q4_ready --probe-storage
```

### Optional — Attach 0-ULP Exact DFlash2 Speculative Draft (`790 MB`, Apache-2.0)
```bash
hf download RadixArk/Qwen4-35B-A3B-Dflash2 --revision 162f0a55c9d0649a91eaf7d4514df15f6c5c95c8 --local-dir ./weights/dflash2
python3 ./bin/verify_qwen4_parity.py --verify-weights ./weights/dflash2 --weight-profile dflash2_draft
# Re-run setup-model with --draft-dir ./weights/dflash2 (use --no-draft to disable later)
```

---

## 4. Verify Every Claim Yourself (Completely Offline)

```bash
# 1. Disconnect Wi-Fi and run the offline minbpe tokenizer demo (cites minbpe/base.py -> [256, 256, 97])
./bv-qwen4 chat --capsule minbpe --prompt \
  "Why does the tokenizer count four occurrences of aa in aaaaa, but perform only two replacements during the first merge? Show the exact implementation in minbpe/base.py responsible and state the resulting integer token ID sequence."

# 2. Run a transparent local benchmark and audit outputs + SHA-256 repeatability with MIT script
./bv-qwen4 bench --runs 2 --profile exact --json > bench_receipt.json
python3 ./bin/verify_qwen4_parity.py --audit-receipt bench_receipt.json

# 3. Verify hard 16 GiB / 0-swap / zero-network execution (Linux systemd-run or Docker --network=none)
systemd-run --user --scope -p MemoryMax=16G -p MemorySwapMax=0 \
  ./bv-qwen4 bench --runs 2 --profile exact

# 4. Save & cold-restart restore a cryptographic .fpq38 conversation snapshot (~300 ms)
./bv-qwen4 chat --prompt "Remember this secret codename: ORION-9. Reply OK." --save-state session.fpq38
./bv-qwen4 chat --load-state session.fpq38 --prompt "What is the secret codename?"

# 5. Launch loopback-only (127.0.0.1) offline Web UI
./bv-qwen4 web --port 17840
```

### Why Pre-Compiled Connect 2.0 Capsules (`.bvcap`) — Architecture & Benefits

Each bundled `.bvcap` file is a **portable, single-file (`18–358 KB`), AEAD-authenticated offline knowledge and deterministic-rule capsule**—designed to give higher verbatim accuracy, instant composability, and cryptographic auditability than either weight fine-tuning or naive vector RAG:

- **Ultra-portable & hot-swappable:** Carry `minbpe` (`52 KB`), `nanogpt` (`56 KB`), `valkey` (`115 KB`), `sqlite` (`235 KB`), and `llama-cpp` (`358 KB`) as tiny signed files with zero vector DB server, zero embedding pipeline, and zero model reloads—switch domains in milliseconds or query across all capsules at once (`capsules cross-query`).
- **Higher factual fidelity & zero catastrophic forgetting:** Keeping exact source code, citations, and numeric rules in a compiled capsule preserves verbatim accuracy and lets you update knowledge cleanly without lossy weight memorization, hallucinated line numbers, or retraining a 35B model.
- **Beyond naive RAG:** Runs standalone with **0 GB of LLM weights** in `< 50 ms`; surfaces explicit `EXACT_FACT`, `CONTRADICTION`, and `UNASSESSED_IN_CORPUS` verdicts instead of bluffing through gaps; executes exact rational rules with tamper-evident SHA-256 `.bvcert` receipts & witness checks (`~10–25 µs` via open-source MIT `bv_cert_verify.cpp`); and separates `capsule_facts` from `model_output` (`--json` lets you audit every grounded answer).

For clarity on how each layer works (and what does or does not touch model weights):

| Artifact | Modifies Model Weights? | Role & Strengths |
|---|:---:|---|
| **Connect 2.0 Capsule (`.bvcap`, `18–358 KB`)** | **No** | Portable, tamper-evident offline knowledge, code, and deterministic-rule vault (`< 50 ms`, works at 0 GB weights, MIT `.bvcert` receipt checks, zero forgetting). |
| **Prefix Snapshot (`.fpq38`, `~64 MiB`)** | **No** | SHA-256-verified KV + DeltaNet hidden-state snapshot (`~300 ms` cold resume across restarts without re-prefilling raw text, fail-closed tamper rejection). |
| **Parameter-Space Training / Fine-Tuning** | **Yes** | Reserved for behavioral/skill adaptation rather than memorizing static facts; available separately for enterprises (`./bv-qwen4 train`). |

---

## 5. Open-Source vs. Proprietary Disclosure Boundary

We keep the underlying mathematical constructions and compiled inference engine proprietary, while open-sourcing **every verification, provenance, and packing driver** so every observable claim is independently auditable on hardware you own:

| Component | Licence | Source Included? | Purpose |
|---|---|:-:|---|
| `bin/verify_qwen4_parity.py` + `pinned_weight_manifests.json` | **MIT** | Yes (Python stdlib) | Independent receipt/functional/SHA-256/AVX2/weight-shard verifier |
| `bin/bv-cert-verify` + `bin/bv_cert_verify.cpp` | **MIT** | Yes (single C++20 file) | Independent tamper-evident `.bvcert` SHA-256 receipt & witness verifier (recompile yourself!) |
| `bin/bv-pack-bf16-all.py`, `bin/bv-pack-fp8.py` | **MIT** | Yes (Python stdlib) | Local BF16 & FP8 safetensors packing drivers |
| `bin/bv-pack-q4-all.py` | **Apache-2.0** | Yes (Python stdlib) | Local Q4 GGUF header/tokenizer extractor + packer driver (credits `JustVugg/colibri`) |
| `capsules/{minbpe,nanogpt,llama-cpp,sqlite,valkey}.bvcap` | **MIT / PD / BSD-3** | Verbatim upstream source inside | Offline repository reference capsules (exact SHAs in `THIRD_PARTY_NOTICES.txt`) |
| `bv-qwen4`, `bin/bv-qwen4-engine`, `bin/bv-pack-{bf16,q4}`, `bin/bv-connect-run`, `capsules/{ask-byteverity,personal-finance-toolkit}.bvcap` | **ByteVerity Licence v2.0.3** | Compiled binary | Perpetual free offline personal use (Schedule A) & free evaluation/benchmarking (Schedule C) |

*(Note: Repo `tools/` contains byte-identical copies of the open-source verifier, manifests, `bv_cert_verify.cpp`, and packer drivers bundled inside each release archive's `bin/` directory.)*

---

## 6. Known Limitations & Honest Trade-Offs

- **NVMe SSD strongly recommended:** Inactive experts stream via `O_DIRECT` on cache misses (`>= 2 GB/s` recommended; test your drive with `./bv-qwen4 setup-model --probe-storage`). Spinning HDDs or slow USB drives will severely bottleneck cache misses.
- **Cold boot latency:** First engine start takes ~9–12 s (trunk load + warm slot setup). Use interactive `bv-qwen4 chat`, `bv-qwen4 web`, or `.fpq38` snapshots to amortize startup.
- **Inference-only & consumer-only capsules:** This release has zero training/fine-tuning (`./bv-qwen4 train` prints `"Training is available for enterprises."`) and read-only Connect 2.0 capsules (custom capsule compilation is not included in this public build).
- **Platform verification matrix:**
  - **Linux x86-64:** Tested end-to-end (Tier-1 + live BF16/FP8/Q4 inference + `.fpq38` + `--network=none` + 16 GiB / 8 GiB zero-swap cgroups) on Ubuntu 22.04 LTS, AMD desktop (Ryzen 9 9950X3D2), and Intel AVX2-only laptop (i7-13620H).
  - **macOS Apple Silicon (`darwin-arm64`), macOS Intel (`darwin-x86_64`), Linux ARM64 (`linux-arm64`), and Windows x86-64 (`windows-x86_64`):** Verified on real hardware (`macos-15`, `macos-15-intel`, `ubuntu-24.04-arm`, Windows 11 & Windows Server) for Ed25519 signatures, `verify_offline`, all 6 native binaries loading cleanly (`libSystem.B.dylib`-only on macOS, 100% static musl on Linux ARM64), live single- & multi-threaded OpenMP BF16/Q4 packing (`memcmp == 0`, cross-OS identical SHA-256), live 2-layer Qwen4 BF16-E4L engine forward pass + `.fpq38` cold reload, native `bv_cert_verify.cpp` recompilation, and loopback Web UI (`v2.0.3` fixes the `v2.0.2` Apple Silicon Darwin ARM64 OpenMP variadic ABI crash and a Windows aligned-free teardown bug). Full 40-layer model throughput benchmarks have so far been measured on Linux x86-64 (plus live Windows 11 40-layer BF16 check).
  - **Windows ARM64 (`windows-arm64`):** Cross-compiled and signature/integrity audited; not yet boot-tested on physical Windows ARM64 hardware.
- **No license kill-switch:** Personal Non-Commercial Use (Schedule A) is **perpetual offline** (`perpetual_read_after_expiry: true`, `expires_utc: 2099-12-29`, zero network calls). See [`LICENSE.txt`](LICENSE.txt) and [`SECURITY_AND_PRIVACY.md`](SECURITY_AND_PRIVACY.md).

---

## 7. Broader ByteVerity Public Evaluation Portfolio

Running unquantized 35B AI models on 16 GB CPUs is one instance of a broader computational-reduction programme aimed at making existing hardware substantially more capable. Across [`github.com/byteverity`](https://github.com/byteverity) and our benchmark portal ([`byteverity.github.io/byteverity-benchmarks`](https://byteverity.github.io/byteverity-benchmarks/)), we publish open-source MIT evaluation harnesses, frozen receipts, and signed Linux x86-64 binaries (**~7.04 MB combined download** across 5 standalone archives, excluding datasets/indexes):

| Domain | Public Release | Reported Achievement | Honest Qualification |
|---|---|---|---|
| **Analytical SQL** (`MDM v6.0`, `4.29 MB`) | [`byteverity/byteverity-mdm`](https://github.com/byteverity/byteverity-mdm) | 866M-row TPC-H-derived workload (`22/22` correct) under **4 GiB RAM** | DuckDB is simpler/faster when datasets fit comfortably in ample RAM |
| **Vector Search** (`VectorDB v0.3`, `161 KB`) | [`byteverity/byteverity-benchmarks`](https://github.com/byteverity/byteverity-benchmarks) | 769K × 1,024-d vectors, **98.85% recall@10** under **512 MiB RAM** | Uses quantized vector indexes (no-quantization applies to Qwen4 BF16) |
| **Pattern Search** (`Stream-Search v2.0`, `956 KB`) | [`byteverity/byteverity-benchmarks`](https://github.com/byteverity/byteverity-benchmarks) | **5.8–9.64× faster than `ripgrep`** on repeated indexed repo searches; **189×** dynamic rule update vs. Vectorscan | `ripgrep` is faster on one-shot unindexed cold directory scans |
| **Compression** (`fpzstd 2.0.0`, `956 KB`) | [`byteverity/byteverity-benchmarks`](https://github.com/byteverity/byteverity-benchmarks) | Up to **3.6×** decompression / **1.52×** compression vs. `zstd 1.6.0` (12-thread Silesia, RFC 8878 interoperable) | Measured on 12-thread Silesia corpus |
| **Optimal Transport** (`BDT-COT v5.0.1`, `670 KB`) | [`byteverity/byteverity-benchmarks`](https://github.com/byteverity/byteverity-benchmarks) | Trillion-pairing exact OT solved in **2.36 GiB RAM** with verifiable duality certificate | Specialized exact OT problem class |
| **Deterministic Rules** (`Validity`) | [`byteverity/rulearena-evidence`](https://github.com/byteverity/rulearena-evidence) | **617 / 816 (75.6%)** zero-label RuleArena problems with frozen rescorable answers | Official reference scorer scripts included |

---

## 8. Security, Privacy & Licensing

- **Zero telemetry, zero cloud calls:** Verify inside `--network=none` (`lo`-only) or under `strace -e trace=network`. See [`SECURITY_AND_PRIVACY.md`](SECURITY_AND_PRIVACY.md).
- **Security/ISA inspection explicitly permitted:** `LICENSE.txt` § 4.1(c) explicitly permits running `objdump -d`, `readelf`, `ldd`, `strings`, checksum/signature verification, cgroup accounting, and network-isolation audits.
- **Commercial / Enterprise licensing:** Contact `mohit@byteverity.com`.
