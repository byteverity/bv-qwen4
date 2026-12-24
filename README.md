# Run Qwen4-35B-A3B on Your Existing Computer (`bv-qwen4` v2.0.4)

**CPU-only. Zero GPU. Zero OS swap. 100% offline after setup.**

Run unmodified Apache-2.0 **Qwen4-35B-A3B** (35B main parameters, ~3B activated per token; **106 GiB** original BF16 repository) under a **16 GiB RAM** limit with **zero weight quantization** (`0` bits dropped), or run the official **FP8** edition in 16 GiB or **Q4** edition in **8–16 GiB RAM**—alongside 7 prebuilt offline **Connect 2.0** knowledge & repository capsules, a loopback-only Web UI, and open-source MIT verification tools.

**Start where you are:**
- [Try the 10-second offline demo & local Web UI (0 GB model download)](#1-try-it-in-10-seconds-0-gb-model-download)
- [Check whether your computer can run Qwen4 (RAM & disk table)](#2-pick-a-weight-tier-ram--total-disk-required)
- [Download, pack & get your first model response](#3-run-qwen4-35b-a3b-locally-choose-one-tier)
- [Let a coding agent install & verify it automatically (`AGENTS.md`)](AGENTS.md)
- [Inspect full benchmarks (`BENCHMARKS.md`)](BENCHMARKS.md) · [Security & audit guide (`SECURITY_AND_PRIVACY.md`)](SECURITY_AND_PRIVACY.md) · [Broader 7 MB research portfolio (`PORTFOLIO.md`)](PORTFOLIO.md)

---

## 1. Try It in 10 Seconds (0 GB Model Download)

All 7 offline capsules (`ask-byteverity`, `minbpe`, `nanogpt`, `llama-cpp`, `sqlite`, `valkey`, `personal-finance-toolkit`), deterministic rule evaluation, MIT `bv-cert-verify`, and the local browser Web UI work **immediately with zero model weights downloaded**.

### Linux (`x86_64` or `arm64` — 100% statically linked, `ZMM=0` AVX2-only)
```bash
# Optional: verify SHA-256 & detached Ed25519 signature
(cd releases && sha256sum -c SHA256SUMS.txt)
openssl pkeyutl -verify -pubin -inkey releases/BYTEVERITY_RELEASE_PUBKEY.pem -rawin \
  -in releases/bv-qwen4-2.0.4-linux-x86_64.tar.gz -sigfile releases/bv-qwen4-2.0.4-linux-x86_64.tar.gz.sig

# Extract cleanly outside releases/, run < 1s offline self-test, and open the local Web UI
mkdir -p ./bv-qwen4-run && tar -xzf releases/bv-qwen4-2.0.4-linux-x86_64.tar.gz -C ./bv-qwen4-run
cd ./bv-qwen4-run/bv-qwen4-2.0.4-linux-x86_64
./verify_offline.sh
./bv-qwen4 web --port 17840   # opens loopback-only http://127.0.0.1:17840 (works at 0 GB weights!)
```

### macOS (`darwin-arm64` Apple Silicon M1–M4 or `darwin-x86_64` Intel)
```bash
# Optional: verify checksum & Ed25519 signature (macOS /usr/bin/openssl is LibreSSL and lacks -rawin; use Homebrew OpenSSL 3)
(cd releases && shasum -a 256 -c SHA256SUMS.txt)
"$(brew --prefix openssl@3)/bin/openssl" pkeyutl -verify -pubin -inkey releases/BYTEVERITY_RELEASE_PUBKEY.pem -rawin \
  -in releases/bv-qwen4-2.0.4-darwin-arm64.tar.gz -sigfile releases/bv-qwen4-2.0.4-darwin-arm64.tar.gz.sig

mkdir -p ./bv-qwen4-run && tar -xzf releases/bv-qwen4-2.0.4-darwin-arm64.tar.gz -C ./bv-qwen4-run
cd ./bv-qwen4-run/bv-qwen4-2.0.4-darwin-arm64
./verify_offline.sh
./bv-qwen4 web --port 17840
```

### Windows (`windows-x86_64` PowerShell)
```powershell
Expand-Archive releases\bv-qwen4-2.0.4-windows-x86_64.zip -DestinationPath .\bv-qwen4-run
cd .\bv-qwen4-run\bv-qwen4-2.0.4-windows-x86_64
.\verify_offline.ps1
.\bv-qwen4.exe web --port 17840
```

### Or Explore From the Terminal (Disconnect Wi-Fi First!)
```bash
# Interview ByteVerity offline, inspect Karpathy's minbpe source, or check your hardware/disk tier
./bv-qwen4 guide "How are you running an unquantized 106 GiB model in 16 GB RAM?"
./bv-qwen4 guide "Is this open source or closed source?"
./bv-qwen4 guide "Where do DuckDB and ripgrep outperform ByteVerity?"
./bv-qwen4 capsules query --capsule minbpe --level full "get_stats merge"
./bv-qwen4 capsules eval --capsule ask-byteverity --rule preflight_hardware_check \
  --inputs '{"ram_gb":16,"free_disk_gb":100}'
./bv-qwen4 setup-model --check-hardware
```
*(Linux x86-64 ISA & static-linkage check: `python3 ./bin/verify_qwen4_parity.py --check-binary-avx2 ./bin/bv-qwen4-engine` and `ldd ./bin/bv-qwen4-engine` -> `not a dynamic executable`.)*

---

## 2. Pick a Weight Tier (RAM & Total Disk Required)

ByteVerity distributes **zero model weights** and never downloads anything automatically. Your original upstream Apache-2.0 files remain untouched on disk alongside a one-time local pack:

| Tier | Upstream Apache-2.0 Repo | Download | Local Pack (1-time) | Total Disk Needed | System RAM | Best For |
|---|---|---:|---:|---:|---:|---|
| **Q4** (`UD-Q4_K_XL`) | `unsloth/Qwen4-35B-A3B-GGUF` | 34 GiB | 21 GiB | **~55 GiB** | **8–16 GB** | Fastest setup & 8 GB laptops |
| **FP8** (Official) | `Qwen/Qwen4-35B-A3B-FP8` | 56 GiB | 31 GiB | **~87 GiB** | **16 GB** | High speed with zero re-quantization |
| **BF16** (Unquantized) | `Qwen/Qwen4-35B-A3B` | 106 GiB | 47 GiB | **~153 GiB** | **16 GB** | Exact `0`-bits-quantized BF16 (`memcmp == 0`) |
| *Optional DFlash2 Draft* | `RadixArk/Qwen4-35B-A3B-Dflash2` | 0.74 GiB | — | **+0.74 GiB** | *(included)* | +37–52% faster code decode, `0-ULP` identical output |

> **Already have `Qwen4-35B-A3B` weights on disk** (Hugging Face cache, `llama.cpp`, or LM Studio)? Skip `hf download` below and pass your existing local folder or `.gguf` path directly to `--model-dir` / `--gguf`. Original files are read in place, read-only, and never modified.
>
> **Fast local NVMe SSD (`>= 2 GB/s`) strongly recommended.** Check your drive speed anytime with `./bv-qwen4 setup-model --probe-storage`.

---

## 3. Run Qwen4-35B-A3B Locally (Choose One Tier)

*(The `hf` CLI comes from `huggingface_hub`: `pip install huggingface_hub`; older installs use `huggingface-cli download`. In `--verify-weights`, `--quick` checks exact byte sizes for all shards plus full SHA-256 on metadata `< 50 MiB`; omit `--quick` to compute full SHA-256 across every multi-GB shard.)*

### Option A — Lossless Unquantized BF16 (`~153 GiB` total disk, 16 GB RAM, 0 bits quantized)
```bash
hf download Qwen/Qwen4-35B-A3B --revision c93e56b88723044caa5fb44d752795e41f7a0cc8 --local-dir ./weights/Qwen4-35B-A3B
python3 ./bin/verify_qwen4_parity.py --verify-weights ./weights/Qwen4-35B-A3B --weight-profile bf16_hf --quick
python3 ./bin/bv-pack-bf16-all.py --model-dir ./weights/Qwen4-35B-A3B --out-dir ./packed/bf16
./bv-qwen4 setup-model --import ./weights/Qwen4-35B-A3B --pack-dir ./packed/bf16 --pack-mode bf16 --probe-storage
```

### Option B — Official Apache-2.0 FP8 (`~87 GiB` total disk, 16 GB RAM, zero re-quantization)
```bash
hf download Qwen/Qwen4-35B-A3B-FP8 --revision 96ea0a8503cae69ab63ba4710bce595e50d2998e --local-dir ./weights/Qwen4-35B-A3B-FP8
python3 ./bin/verify_qwen4_parity.py --verify-weights ./weights/Qwen4-35B-A3B-FP8 --weight-profile fp8_hf --quick
python3 ./bin/bv-pack-fp8.py --model-dir ./weights/Qwen4-35B-A3B-FP8 --out-dir ./packed/fp8
./bv-qwen4 setup-model --import ./weights/Qwen4-35B-A3B-FP8 --pack-dir ./packed/fp8 --pack-mode fp8 --probe-storage
```

### Option C — UD-Q4_K_XL GGUF (`~55 GiB` total disk, 8–16 GB RAM)
```bash
hf download unsloth/Qwen4-35B-A3B-GGUF --revision 93903a4ac761af2b3f55e5f42e42a5264031f542 \
  --include "UD-Q4_K_XL/*" --local-dir ./weights/Qwen4-35B-A3B-GGUF
python3 ./bin/verify_qwen4_parity.py --verify-weights ./weights/Qwen4-35B-A3B-GGUF/UD-Q4_K_XL --weight-profile q4_gguf --quick
python3 ./bin/bv-pack-q4-all.py \
  --gguf ./weights/Qwen4-35B-A3B-GGUF/UD-Q4_K_XL/Qwen4-35B-A3B-UD-Q4_K_XL-00001-of-00002.gguf \
  --out-dir ./packed/q4_ready
./bv-qwen4 setup-model --import ./packed/q4_ready --probe-storage
```

### Optional — Attach 0-ULP Exact DFlash2 Speculative Draft (`0.74 GiB`, Apache-2.0)
```bash
hf download RadixArk/Qwen4-35B-A3B-Dflash2 --revision 162f0a55c9d0649a91eaf7d4514df15f6c5c95c8 --local-dir ./weights/dflash2
python3 ./bin/verify_qwen4_parity.py --verify-weights ./weights/dflash2 --weight-profile dflash2_draft
./bv-qwen4 setup-model --draft-dir ./weights/dflash2   # disable anytime with: ./bv-qwen4 setup-model --no-draft
```
*(If `./bv-qwen4 web` is already running in another terminal, simply refresh the browser—it automatically reloads `config.json` without restarting the server.)*

---

## 4. First Model Response & Offline Verification

### Step 4.1 — Fast First Response (~4–10 s TTFT)
Start with a short plain-model prompt so you see tokens streaming within seconds:
```bash
./bv-qwen4 chat --prompt "Write a concise 10-line Python binary search function."
```

### Step 4.2 — Deep Offline Code-Capsule Demo (`minbpe` Tokenizer)
Now disconnect Wi-Fi and test grounded source-code reasoning *(note: grounded repository prompts include ~1–2K tokens of verbatim source context, so CPU prefill takes ~20–55 s before streaming tokens—progress prints to stderr)*:
```bash
./bv-qwen4 chat --capsule minbpe --prompt \
  "Why does the tokenizer count four occurrences of aa in aaaaa, but perform only two replacements during the first merge? Show the exact implementation in minbpe/base.py responsible and state the resulting integer token ID sequence."
```

### Step 4.3 — Reproducible Benchmark, 16 GiB Zero-Swap Proof & `.fpq38` Snapshots
```bash
# 1. Run a 2-pass local benchmark and independently audit outputs + SHA-256 repeatability (MIT script)
./bv-qwen4 bench --runs 2 --profile exact --json > bench_receipt.json
python3 ./bin/verify_qwen4_parity.py --audit-receipt bench_receipt.json

# 2. Enforce hard 16 GiB RAM + 0-swap on Linux (or Docker --network=none --memory=16g --memory-swap=16g)
systemd-run --user --scope -p MemoryMax=16G -p MemorySwapMax=0 \
  ./bv-qwen4 bench --runs 2 --profile exact

# 3. Save & cold-restart restore a SHA-256-verified .fpq38 conversation snapshot (~300 ms)
./bv-qwen4 chat --prompt "Remember this secret codename: ORION-9. Reply OK." --save-state session.fpq38
./bv-qwen4 chat --load-state session.fpq38 --prompt "What is the secret codename?"
```

---

## 5. Measured Performance Summary (Strict Cgroup RAM Cap, `0 B` Swap, `0` OOM, `0` GPU)

Every row below was measured under a hard Linux cgroup v2 `MemoryMax` + `MemorySwapMax=0` limit with `0` OOM kills and `100%` functional pass rates under default **`--profile exact` (`0-ULP` same-host determinism)**. Full tables—including **`e2e_tps` (with TTFT)**, cold boot times, `llama.cpp 1.2.0-dev` head-to-head results, and the 8 GiB `SWE-bench_Verified` 6-task subset—are in [`BENCHMARKS.md`](BENCHMARKS.md).

| Host (CPU / Threads / ISA) | Tier | RAM Cap (`0 B` Swap) | Optional DFlash2 | Peak RAM | Code (`U1`) Decode / E2E tok/s | Prose (`U4`) Decode / E2E tok/s | Notes |
|---|---|---:|:---:|---:|---:|---:|---|
| **Desktop** Ryzen 9 9950X3D2 (12t, `ZMM=0`) | **Lossless BF16** | **16 GiB** | No (plain) | 12.9–13.8 GiB | **8.4–9.1** / — | **7.1–7.4** / — | Unmodified `Qwen/Qwen4-35B-A3B` |
| **Desktop** Ryzen 9 9950X3D2 (12t, `ZMM=0`) | **Lossless BF16** | **16 GiB** | Yes (`0.74 GiB`) | 12.9–15.1 GiB | **11.9–13.6** / **7.7–8.7** | **6.4–6.9** / **5.8–6.3** | Same-host `0-ULP` identical to plain |
| **Laptop** Intel i7-13620H (8t, AVX2-only) | **Lossless BF16** | **16 GiB** | No / Yes | 13.4–14.0 GiB | **3.34 / 5.88** (**3.72** e2e) | **3.27 / 3.14** (**2.86** e2e) | `U1` code SHA matches desktop; prose hash can differ across CPU vendors |
| **Desktop** Ryzen 9 9950X3D2 (12t, `ZMM=0`) | **Official FP8** | **16 GiB** | No / Yes | 14.3–14.6 GiB | **13.2 / 19.5** (**13.2** e2e) | **11.6** (**10.5** e2e) | Official `Qwen/Qwen4-35B-A3B-FP8` |
| **Laptop** Intel i7-13620H (8t, AVX2-only) | **UD-Q4_K_XL** | **16 GiB** | Yes | 14.11 GiB | **12.98** (**8.21** e2e) | **7.01** (**6.44** e2e) | `llama.cpp 1.2.0-dev`: OOM (26s) / timeout (240s) |
| **Desktop** Ryzen 9 9950X3D2 (12t, `ZMM=0`) | **UD-Q4_K_XL** | **8 GiB** | Yes | 6.40 GiB | **21.33** (**14.77** e2e) | **11.57** (**10.64** e2e) | Same-host `0-ULP` identical to 16 GiB |

> **Important clarification:** Throughput measurements above were collected inside strict Linux cgroup v2 `MemoryMax` + `MemorySwapMax=0` scopes/containers on machines with larger physical RAM (with `O_DIRECT` bypassing OS page cache for packed experts). We welcome independent reports from bare-metal 16 GB desktops and laptops.

---

## 6. Why Connect 2.0 Capsules (`.bvcap`) & Disclosure Boundary

Each bundled `.bvcap` file (`18–358 KB`) is a **portable, single-file, AEAD-authenticated offline knowledge and deterministic-rule capsule**—not a fine-tuned weight delta or naive vector DB:
- **Zero forgetting & verbatim accuracy:** Keeps exact source code, citations, and numeric rules outside weights; works at **0 GB of model weights** in `< 50 ms`; emits explicit `EXACT_FACT`, `CONTRADICTION`, and `UNASSESSED_IN_CORPUS` verdicts; separates `capsule_facts` from `model_output` (`--json`); and pairs with `.fpq38` KV+DeltaNet prefix snapshots (~300 ms cold resume). Parameter-space training is separate for enterprises (`./bv-qwen4 train`).

We keep the underlying mathematical constructions and compiled native engine proprietary, while open-sourcing every verification, provenance, and packing driver:

| Component | Licence | Source Included? | Purpose |
|---|---|:-:|---|
| `bin/verify_qwen4_parity.py` + `pinned_weight_manifests.json` | **MIT** | Yes (Python stdlib) | Independent receipt/functional/SHA-256/AVX2/weight-shard verifier |
| `bin/bv-cert-verify` + `bin/bv_cert_verify.cpp` | **MIT** | Yes (single C++20 file) | Independent tamper-evident `.bvcert` SHA-256 receipt & witness verifier |
| `bin/bv-pack-bf16-all.py`, `bin/bv-pack-fp8.py` | **MIT** | Yes (Python stdlib) | Local BF16 & FP8 safetensors packing drivers |
| `bin/bv-pack-q4-all.py` | **Apache-2.0** | Yes (Python stdlib) | Local Q4 GGUF header/tokenizer extractor + packer driver (credits `JustVugg/colibri`) |
| `capsules/{minbpe,nanogpt,llama-cpp,sqlite,valkey}.bvcap` | **MIT / PD / BSD-3** | Verbatim upstream source inside | Offline repository reference capsules (exact SHAs in `THIRD_PARTY_NOTICES.txt`) |
| `bv-qwen4`, `bin/bv-qwen4-engine`, `bin/bv-pack-{bf16,q4}`, `bin/bv-connect-run`, `capsules/{ask-byteverity,personal-finance-toolkit}.bvcap` | **ByteVerity Licence v2.0.4** | Compiled binary | Perpetual free offline personal use (Schedule A) & free evaluation/benchmarking (Schedule C) |

*(Repo `tools/` contains byte-identical copies of the MIT/Apache-2.0 scripts, manifests, and `bv_cert_verify.cpp` bundled inside each archive's `bin/` directory.)*

---

## 7. Known Limitations, Platforms & Broader Research

- **Platform verification status:**
  - **Linux x86-64:** Verified end-to-end across full 40-layer BF16/FP8/Q4 benchmarks (`16 GiB` and `8 GiB` zero-swap cgroups, AMD desktop + Intel AVX2-only laptop).
  - **macOS Apple Silicon (`darwin-arm64`), macOS Intel (`darwin-x86_64`), Linux ARM64 (`linux-arm64`), and Windows x86-64 (`windows-x86_64`):** Verified on real hardware (`macos-15`, `macos-15-intel`, `ubuntu-24.04-arm`, Windows 11 & Windows Server) for signatures, `verify_offline`, all 6 native binaries loading cleanly, live single- & multi-threaded OpenMP BF16/Q4 packing (`memcmp == 0`), live 2-layer Qwen4 BF16-E4L inference + `.fpq38` cold reload, native `bv_cert_verify.cpp` compile, and loopback Web UI. Full 40-layer throughput benchmarks have so far been measured on Linux x86-64 (plus live Windows 11 40-layer BF16 check).
  - **Windows ARM64 (`windows-arm64`):** Cross-compiled and signature-audited; not yet boot-tested on physical hardware.
- **Cold boot & scope:** Engine cold boot takes ~9–12 s (use `chat` REPL, `web`, or `.fpq38` snapshots to amortize). Inference-only and read-only capsules (`./bv-qwen4 train` prints `Training is available for enterprises.`). Personal Non-Commercial Use (Schedule A) is **perpetual offline** (`perpetual_read_after_expiry: true`, `expires_utc: 2099-12-29`, zero phone-home).
- **Broader ByteVerity research:** Local LLM inference is one application of our broader computational-reduction work across SQL, vector search, pattern matching, compression, optimal transport, and deterministic rules (~7.04 MB combined evaluation archives across 5 tracks) — see [`PORTFOLIO.md`](PORTFOLIO.md) or query `./bv-qwen4 guide` offline.
- **Security & licensing:** Zero telemetry, explicit ISA/network inspection permission in [`LICENSE.txt`](LICENSE.txt) § 4.1(c), audit steps in [`SECURITY_AND_PRIVACY.md`](SECURITY_AND_PRIVACY.md). Commercial/enterprise enquiries: `mohit@byteverity.com`.
