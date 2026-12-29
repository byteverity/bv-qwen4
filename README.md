# Run Qwen4-35B-A3B on Your Existing Computer (`bv-qwen4` v2.0.5)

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

Download a single ~5.5 MB platform archive from [GitHub Releases (`v2.0.5`)](https://github.com/byteverity/bv-qwen4/releases/tag/v2.0.5) (below), or clone the repo (`git clone --depth 1 https://github.com/byteverity/bv-qwen4.git && cd bv-qwen4`, where all 6 archives and `.sig` files live in `releases/`).

### Linux (`x86_64` or `arm64` — 100% statically linked, `ZMM=0` AVX2-only)
```bash
curl -fLO https://github.com/byteverity/bv-qwen4/releases/download/v2.0.5/bv-qwen4-2.0.5-linux-x86_64.tar.gz
tar -xzf bv-qwen4-2.0.5-linux-x86_64.tar.gz && cd bv-qwen4-2.0.5-linux-x86_64
./verify_offline.sh
./bv-qwen4 web --port 17840   # opens loopback-only http://127.0.0.1:17840 (works at 0 GB weights!)
```

### macOS (`darwin-arm64` Apple Silicon M1–M6 with runtime-dispatched `SME2` on M4–M6, or `darwin-x86_64` Intel)
```bash
curl -fLO https://github.com/byteverity/bv-qwen4/releases/download/v2.0.5/bv-qwen4-2.0.5-darwin-arm64.tar.gz
tar -xzf bv-qwen4-2.0.5-darwin-arm64.tar.gz && cd bv-qwen4-2.0.5-darwin-arm64
# If downloaded via Safari/Chrome instead of curl (binaries are ad-hoc signed, not Apple-notarized):
#   xattr -dr com.apple.quarantine .
./verify_offline.sh
./bv-qwen4 web --port 17840
```

### Windows (`windows-x86_64` PowerShell)
```powershell
Invoke-WebRequest -Uri https://github.com/byteverity/bv-qwen4/releases/download/v2.0.5/bv-qwen4-2.0.5-windows-x86_64.zip -OutFile bv-qwen4-2.0.5-windows-x86_64.zip
Expand-Archive bv-qwen4-2.0.5-windows-x86_64.zip -DestinationPath .\bv-qwen4-run
cd .\bv-qwen4-run\bv-qwen4-2.0.5-windows-x86_64
.\verify_offline.ps1
.\bv-qwen4.exe web --port 17840
```

<details>
<summary>Verify SHA-256 &amp; detached Ed25519 signatures before extracting (optional — full zero-trust audit in SECURITY_AND_PRIVACY.md)</summary>

```bash
# If you cloned the repo (all 6 archives + signatures are in releases/):
(cd releases && sha256sum -c SHA256SUMS.txt)   # macOS: shasum -a 256 -c SHA256SUMS.txt
openssl pkeyutl -verify -pubin -inkey releases/BYTEVERITY_RELEASE_PUBKEY.pem -rawin \
  -in releases/bv-qwen4-2.0.5-linux-x86_64.tar.gz \
  -sigfile releases/bv-qwen4-2.0.5-linux-x86_64.tar.gz.sig
# macOS note: /usr/bin/openssl is LibreSSL (lacks -rawin); use `"$(brew --prefix openssl@3)/bin/openssl"`.
```

</details>

**What `./verify_offline.sh` looks like (< 1 second, 0 GB weights, Wi-Fi off):**
```text
bv-qwen4 2.0.5 (linux/amd64)
[1/4] Checking train boundary...          OK: Training is available for enterprises.
[2/4] Verifying all bundled capsules...   OK: All 7 capsules AEAD-verified and licence valid.
[3/4] Running offline self-test...        PASS .../bvcert-*.bvcert [soundness=VERIFIED_EXACT 14.9 us]
[4/4] Checking MIT verifier self-test...  === ALL OFFLINE VERIFICATION CHECKS PASSED ===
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
| **FP8** (Official) | `Qwen/Qwen4-35B-A3B-FP8` | 56 GiB | 31 GiB | **~87 GiB** | **16 GB** | **Recommended for daily 16 GB desktops** (zero re-quantization) |
| **Q4** (`UD-Q4_K_XL`) | `unsloth/Qwen4-35B-A3B-GGUF` | 34 GiB | 21 GiB | **~55 GiB** | **8–16 GB** | **Fastest setup, 8 GB machines & AVX2 laptops** |
| **BF16** (Unquantized) | `Qwen/Qwen4-35B-A3B` | 106 GiB | 47 GiB | **~153 GiB** | **16 GB** | **Flagship exact `0`-bits-quantized BF16** (`memcmp == 0`) |
| *Optional DFlash2 Draft* | `RadixArk/Qwen4-35B-A3B-Dflash2` | 0.74 GiB | — | **+0.74 GiB** | *(included)* | +36–83% faster structured code decode, `0-ULP` identical output |

> **Already have `Qwen4-35B-A3B` weights on disk** (Hugging Face cache, `llama.cpp`, or LM Studio)? Skip `hf download` below and pass your existing local folder or `.gguf` path directly to `--model-dir` / `--gguf`. Original files are read in place, read-only, and never modified.
>
> **Fast local NVMe SSD (`>= 2 GB/s`) strongly recommended.** Check your drive speed anytime with `./bv-qwen4 setup-model --probe-storage`.

---

## 3. Run Qwen4-35B-A3B Locally (Choose One Tier)

*(All verification and packing scripts use **Python 3 stdlib only**—zero `pip` dependencies beyond `pip install huggingface_hub` for `hf download`, or `huggingface-cli download` on older installs. In `--verify-weights`, `--quick` checks exact byte sizes for all shards plus full SHA-256 on metadata `< 50 MiB`; omit `--quick` to SHA-256 hash every multi-GB shard.)*

### Option A — Official Apache-2.0 FP8 (`~87 GiB` total disk, 16 GB RAM — *recommended daily desktop tier*, ~2–4 min 1-time pack on NVMe)
```bash
hf download Qwen/Qwen4-35B-A3B-FP8 --revision 96ea0a8503cae69ab63ba4710bce595e50d2998e --local-dir ./weights/Qwen4-35B-A3B-FP8
python3 ./bin/verify_qwen4_parity.py --verify-weights ./weights/Qwen4-35B-A3B-FP8 --weight-profile fp8_hf --quick
python3 ./bin/bv-pack-fp8.py --model-dir ./weights/Qwen4-35B-A3B-FP8 --out-dir ./packed/fp8
./bv-qwen4 setup-model --import ./weights/Qwen4-35B-A3B-FP8 --pack-dir ./packed/fp8 --pack-mode fp8 --probe-storage
```

### Option B — UD-Q4_K_XL GGUF (`~55 GiB` total disk, 8–16 GB RAM — *fastest setup & 8 GB / laptop tier*, ~1–3 min 1-time pack on NVMe)
```bash
hf download unsloth/Qwen4-35B-A3B-GGUF --revision 93903a4ac761af2b3f55e5f42e42a5264031f542 \
  --include "UD-Q4_K_XL/*" --local-dir ./weights/Qwen4-35B-A3B-GGUF
python3 ./bin/verify_qwen4_parity.py --verify-weights ./weights/Qwen4-35B-A3B-GGUF/UD-Q4_K_XL --weight-profile q4_gguf --quick
python3 ./bin/bv-pack-q4-all.py \
  --gguf ./weights/Qwen4-35B-A3B-GGUF/UD-Q4_K_XL/Qwen4-35B-A3B-UD-Q4_K_XL-00001-of-00002.gguf \
  --out-dir ./packed/q4_ready
./bv-qwen4 setup-model --import ./packed/q4_ready --probe-storage
```

### Option C — Lossless Unquantized BF16 (`~153 GiB` total disk, 16 GB RAM, `0` bits quantized — *flagship exact BF16*, ~3–6 min 1-time pack on NVMe)
```bash
hf download Qwen/Qwen4-35B-A3B --revision c93e56b88723044caa5fb44d752795e41f7a0cc8 --local-dir ./weights/Qwen4-35B-A3B
python3 ./bin/verify_qwen4_parity.py --verify-weights ./weights/Qwen4-35B-A3B --weight-profile bf16_hf --quick
python3 ./bin/bv-pack-bf16-all.py --model-dir ./weights/Qwen4-35B-A3B --out-dir ./packed/bf16
./bv-qwen4 setup-model --import ./weights/Qwen4-35B-A3B --pack-dir ./packed/bf16 --pack-mode bf16 --probe-storage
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
Start with a short plain-model prompt so you see tokens streaming within seconds, or launch an interactive multi-turn session (keeps the engine warm across turns):
```bash
./bv-qwen4 chat --prompt "Write a concise 10-line Python binary search function."

# Interactive multi-turn terminal chat (avoids repeating cold boot between prompts):
./bv-qwen4 chat
# Or open the local browser UI (automatically uses your newly imported model):
./bv-qwen4 web --port 17840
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

# 3. Save & cold-restart restore a SHA-256-verified .fpq38 conversation snapshot (~300 ms snapshot I/O; fresh CLI also includes engine boot)
./bv-qwen4 chat --prompt "Remember this secret codename: ORION-9. Reply OK." --save-state session.fpq38
./bv-qwen4 chat --load-state session.fpq38 --prompt "What is the secret codename?"
```

---

## 5. Measured Performance Summary (Zero GPU, Zero Swap Growth, `0` OOM)

Linux rows were measured inside strict cgroup v2 `MemoryMax` + `MemorySwapMax=0` scopes (`0 B` OS swap); Apple Silicon rows were measured on a bare-metal **24 GiB Apple M6 Mac mini** (`0.00 MiB` swap growth, CPU-only, zero manual flags, `otool -L` = `/usr/lib/libSystem.B.dylib` only). All default **`--profile exact`** runs pass independent MIT receipt & SHA-256 verification. Full tables—including **`e2e_tps` (with TTFT)**, cold boot times, `llama.cpp 1.2.0-dev` head-to-head results, and the 8 GiB `SWE-bench_Verified` 6-task subset—are in [`BENCHMARKS.md`](BENCHMARKS.md).

| Host (CPU / Threads / ISA) | Tier | RAM Limit (`0` Swap Growth) | DFlash2 | Peak RAM | Code (`U1`) Decode (E2E) | Prose (`U4`) Decode (E2E) | Notes |
|---|---|---:|:---:|---:|---|---|---|
| **Desktop** Ryzen 9 9950X3D2 (12t, `ZMM=0`) | **Lossless BF16** | **16 GiB** cgroup | No | 12.9–13.8 GiB | **8.4–9.1** tok/s | **7.1–7.4** tok/s | Unmodified `Qwen/Qwen4-35B-A3B` |
| **Desktop** Ryzen 9 9950X3D2 (12t, `ZMM=0`) | **Lossless BF16** | **16 GiB** cgroup | Yes | 12.9–15.1 GiB | **11.9–13.6** (`7.7–8.7` e2e) | **6.4–6.9** (`5.8–6.3` e2e) | Same-host `0-ULP` identical to plain |
| **Apple M6** Mac mini (10t, NEON + `SME2`) | **Lossless BF16** | **24 GiB** bare-metal | Yes | 13.9–14.3 GiB | **12.2–14.2** (`7.6–9.2` e2e) | **7.1–8.3** (`7.4` e2e) | `0.00 MiB` swap growth; bit-exact `U1` & `U4` match with AMD Ryzen |
| **Desktop** Ryzen 9 9950X3D2 (12t, `ZMM=0`) | **Official FP8** | **16 GiB** cgroup | Yes | 14.3–14.6 GiB | **19.5** (`13.2` e2e; plain `13.2`) | **11.6** (`10.5` e2e) | Recommended daily 16 GB desktop tier (`Qwen/Qwen4-35B-A3B-FP8`) |
| **Apple M6** Mac mini (10t, NEON + `SME2`) | **Official FP8** | **24 GiB** bare-metal | Yes | 14.8–15.0 GiB | **21.1–24.3** (`13.0–15.2` e2e; plain `14.3`) | **11.0–14.8** (`10.3–13.2` e2e; plain `15.6`) | 3-way bit-exact `U1` & `U4` match (AMD↔Intel↔M6); `25.6` code in `fast` |
| **Laptop** Intel i7-13620H (8t, AVX2-only) | **Official FP8** | **16 GiB** cgroup | Yes | 13.4–13.9 GiB | **7.56** (`4.89` e2e; plain `4.14`) | **4.29** (`3.90` e2e; plain `4.14`) | `v2.0.5` `+11.5–15.9%` vs `v2.0.4`; 3-way bit-exact SHA (`0 B` swap) |
| **Apple M6** Mac mini (10t, NEON + `SME2`) | **UD-Q4_K_XL** | **24 GiB** bare-metal | Yes | 14.7–15.1 GiB | **22.0–31.2** (`14.7–18.2` e2e; up to `35.3` pk) | **16.2–17.8** (`14.5–15.5` e2e; plain `19.1`) | `0.00 MiB` swap growth; thermal range across cool vs. sustained runs |
| **Laptop** Intel i7-13620H (8t, AVX2-only) | **UD-Q4_K_XL** | **16 GiB** cgroup | Yes | 14.11 GiB | **12.98** (`8.21` e2e) | **7.01** (`6.44` e2e) | `llama.cpp 1.2.0-dev`: OOM (26s) / timeout (240s) |
| **Desktop** Ryzen 9 9950X3D2 (12t, `ZMM=0`) | **UD-Q4_K_XL** | **8 GiB** cgroup | Yes | 6.40 GiB | **21.33** (`14.77` e2e) | **11.57** (`10.64` e2e) | Same-host `0-ULP` identical to 16 GiB |

> **Important clarification:** Linux measurements above used strict kernel cgroup v2 `MemoryMax` + `MemorySwapMax=0` scopes on machines with larger physical RAM (`O_DIRECT` bypassing OS page cache for packed experts), while Apple M6 measurements ran on bare-metal macOS (`24 GiB` unified RAM, `F_NOCACHE`, `0.00 MiB` swap growth). In multi-pass `bench`, Run 1 warms the S3-FIFO expert cache while Run 2+ reflects warm steady-state throughput. We welcome independent reports from bare-metal 16 GB desktops and laptops.

### What's New in `v2.0.5`
- **Native Apple Silicon (`darwin-arm64`) engine overhaul:** Runtime-dispatched 512-bit **`SME2`** prefill (`M4–M6`, single binary M1–M6 safe, `/usr/lib/libSystem.B.dylib` only), multi-row NEON FP8/BF16 + `SDOT` Q4 decode, heterogeneous dynamic scheduling, and fixed non-dropping async next-layer NVMe prefetching (`46.7%` FP8 / `57.8%` BF16 lookahead hits; **5.2–8.6× faster** than `v2.0.4` on Apple M6).
- **Expert-cache probation & adaptive DFlash2 pre-draft gating:** Preserving probation residency in the global expert cache lifted Linux x86-64 Official FP8 throughput **`+11.5%` to `+15.9%`** (up to `+29.7%` peak, `-8.2%` to `-14.5%` TTFT) and Apple M6 BF16+DFlash2 prose **`+24.9%`** (`6.59 → 8.23` med, beating BF16 plain) with `0-ULP` exact parity.
- **Correctness & security hardening:** Restored full verbatim `minbpe/base.py` `def merge` context in Connect capsule prompting, enforced exact FP32 recurrent-state checkpoints under `--profile exact`, chunked `io_uring` batches `>256`, added fail-closed weight-provenance checks for optional acceleration caches, skipped zero-weight inactive experts in `--profile fast`, checked full SHA-256 integrity first on `.fpq38` snapshot loads, hardened local Web UI with loopback `Origin`/`Content-Type: application/json`/`POST` CSRF checks & lock-free `/api/status`, and extended build-time `ZMM=0` checks to Windows x86-64.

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
| `bv-qwen4`, `bin/bv-qwen4-engine`, `bin/bv-pack-{bf16,q4}`, `bin/bv-connect-run`, `capsules/{ask-byteverity,personal-finance-toolkit}.bvcap` | **ByteVerity Licence v2.0.5** | Compiled binary | Perpetual free offline personal use (Schedule A) & free evaluation/benchmarking (Schedule C) |

*(Repo `tools/` contains byte-identical copies of the MIT/Apache-2.0 scripts, manifests, and `bv_cert_verify.cpp` bundled inside each archive's `bin/` directory.)*

---

## 7. Known Limitations, Platforms & Broader Research

- **Platform verification status:**
  - **Linux x86-64:** Verified end-to-end across full 40-layer BF16/FP8/Q4 benchmarks (`16 GiB` and `8 GiB` zero-swap cgroups, AMD desktop + Intel AVX2-only laptop).
  - **macOS Apple Silicon (`darwin-arm64`):** Verified end-to-end on physical **Apple M6 (`24 GiB` RAM, macOS 27.3.1, CPU-only, `0.00 MiB` swap growth)** across full 40-layer **BF16, Official FP8, UD-Q4_K_XL** (36/36 exact runs MIT-audited PASS), native `bv-pack-bf16` & `bv-pack-q4` (`memcmp == 0`), and offline `minbpe` BF16 demo (`8.77 tok/s` decode), plus GitHub Actions `macos-15` CI checks.
  - **macOS Intel (`darwin-x86_64`), Linux ARM64 (`linux-arm64`, ARMv8.2-A `+dotprod`), and Windows x86-64 (`windows-x86_64`, `ZMM=0` audited):** Verified on real hardware (`macos-15-intel`, `ubuntu-24.04-arm`, Windows 11 & Windows Server) for signatures, `verify_offline`, all 6 native binaries loading cleanly, live OpenMP packing (`memcmp == 0`), live 2-layer BF16-E4L inference + `.fpq38` reload, native `bv_cert_verify.cpp` compile, and loopback Web UI (plus live Windows 11 40-layer BF16 check).
  - **Windows ARM64 (`windows-arm64`, ARMv8.2-A `+dotprod`):** Cross-compiled and signature-audited; not yet boot-tested on physical hardware.
- **Cold boot & scope:** Engine cold boot takes ~0.7–5.6 s on Apple Silicon NVMe and ~9–12 s on Linux x86-64 (use `chat` REPL, `web`, or `.fpq38` snapshots to amortize). Inference-only and read-only capsules (`./bv-qwen4 train` prints `Training is available for enterprises.`). Personal Non-Commercial Use (Schedule A) is **perpetual offline** (`perpetual_read_after_expiry: true`, `expires_utc: 2099-12-29`, zero phone-home).
- **Broader ByteVerity research:** Local LLM inference is one application of our broader computational-reduction work across SQL, vector search, pattern matching, compression, optimal transport, and deterministic rules (~7.04 MB combined evaluation archives across 5 tracks) — see [`PORTFOLIO.md`](PORTFOLIO.md) or query `./bv-qwen4 guide` offline.
- **Security & licensing:** Zero telemetry, explicit ISA/network inspection permission in [`LICENSE.txt`](LICENSE.txt) § 4.1(c), audit steps in [`SECURITY_AND_PRIVACY.md`](SECURITY_AND_PRIVACY.md). Commercial/enterprise enquiries: `mohit@byteverity.com`.
