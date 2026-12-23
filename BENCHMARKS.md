# Benchmarks & Reproducible Evidence — ByteVerity `bv-qwen4` (v2.0.2)

All throughput and memory figures below were collected locally, **CPU-only, zero GPU, zero cloud calls**, inside strict Linux cgroup v2 `MemoryMax` + `MemorySwapMax=0` scopes/containers (`0 B` OS swap, `0` OOM kills).

---

## 1. Test Hosts & Methodology

| Parameter | Desktop Workstation ("Primary") | Consumer AVX2-Only Laptop ("Laptop") |
|---|---|---|
| CPU | AMD Ryzen 9 9950X3D2 | Intel Core i7-13620H |
| Threads used | 12 physical cores (`OMP_NUM_THREADS=12`) | 8 physical cores (`OMP_NUM_THREADS=8`) |
| Binary ISA | **`ZMM=0`** (strictly AVX2/FMA/F16C, zero AVX-512) | **`ZMM=0`** (CPU has no AVX-512 hardware) |
| Storage | Local PCIe NVMe SSD (`O_DIRECT`) | Local consumer NVMe SSD (`O_DIRECT`) |
| Memory enforcement | Linux cgroup v2 `MemoryMax` + `MemorySwapMax=0` | Linux cgroup v2 `MemoryMax` + `MemorySwapMax=0` |
| Determinism mode | Default `--profile exact` (`0-ULP` bit-exact) unless noted | Default `--profile exact` (`0-ULP` bit-exact) unless noted |

**Metric definitions (both reported transparently by `bv-qwen4 bench`):**
- **`decode_tps`:** Post-TTFT sustained decode speed (`(gen_tokens - 1) / (t_last - t_first)`).
- **`e2e_tps`:** End-to-end throughput including prompt prefill / TTFT (`gen_tokens / elapsed_s`).
- **`cold_boot_s`:** Process startup until engine `READY` (~9–12 s on local NVMe).
- **Functional prompts audited by `bin/verify_qwen4_parity.py`:**
  - `U1_code_merge`: Python `merge_intervals(intervals)` executed against 7 edge-case unit tests in an isolated `python3 -I` subprocess.
  - `U4_sys_prose`: 4-bullet technical explanation of Linux `epoll` vs `io_uring` for NVMe random reads.

---

## 2. Qwen4-35B-A3B Throughput & Memory Matrix (`0 B` Swap, `0` OOM)

### 2.1 Lossless Unquantized BF16 (`Qwen/Qwen4-35B-A3B`, `61.5 GiB` routed experts -> `45.2 GiB` lossless `12 bpp` pack + `0.95 GiB` `embed_tokens.bf16` = `47 GiB` pack; `106 GiB` repo stays on disk for PLE/trunk, `~153 GiB` total, 0 bits quantized)

| Host | RAM Cap | Draft (`DFlash2`) | Peak Cgroup RAM | `U1` Code Decode tok/s | `U4` Prose Decode tok/s | `0-ULP` Parity |
|---|---:|:---:|---:|---:|---:|---|
| Desktop (9950X3D2, 12t) | 16 GiB | **No (plain)** | 12.90–13.80 GiB | **8.37–9.05** | **7.14–7.44** | Baseline exact SHA-256 |
| Desktop (9950X3D2, 12t) | 16 GiB | **Yes (`790 MB`)** | 12.87–15.13 GiB | **11.89–13.63** | **6.22–6.92** | `0-ULP` identical SHA-256 to plain |
| Laptop (i7-13620H, 8t, AVX2) | 16 GiB | **No (plain)** | 13.55 GiB | **3.34** | **3.27** | `U1` SHA-256 matches AMD desktop |
| Laptop (i7-13620H, 8t, AVX2) | 16 GiB | **Yes (`790 MB`)** | 13.43–14.01 GiB | **5.08–5.88** | **2.86–3.14** | `0-ULP` identical SHA-256 to plain & desktop |

*Observation on DFlash2 draft:* Attaching the optional Apache-2.0 `RadixArk/Qwen4-35B-A3B-Dflash2` draft improves structured code decode by **+36–52%** with identical output SHA-256 (`--profile exact`), while open-ended prose (`U4`) can be ~8–15% faster without draft because speculative acceptance is lower on prose.

### 2.2 Official Apache-2.0 FP8 (`Qwen/Qwen4-35B-A3B-FP8`, 56 GiB -> 31 GiB local pack, zero re-quant)

| Host | RAM Cap | Draft (`DFlash2`) | Peak Cgroup RAM | `U1` Code Decode tok/s | `U4` Prose Decode tok/s | `0-ULP` Parity |
|---|---:|:---:|---:|---:|---:|---|
| Desktop (9950X3D2, 12t) | 16 GiB | **No (plain)** | 14.31 GiB | **13.22** | — | Baseline exact SHA-256 |
| Desktop (9950X3D2, 12t) | 16 GiB | **Yes (`790 MB`)** | 14.55 GiB | **19.53–20.11** | **11.55** | `0-ULP` identical SHA-256 to plain |

### 2.3 UD-Q4_K_XL GGUF (`unsloth/Qwen4-35B-A3B-GGUF`, 34 GiB -> 21 GiB local pack, 8–16 GiB RAM)

| Host | RAM Cap | Profile | Peak Cgroup RAM | `U1` Code Decode tok/s | `U4` Prose Decode tok/s | Notes |
|---|---:|---|---:|---:|---:|---|
| Laptop (i7-13620H, 8t) | 16 GiB | `exact` (default) | 14.11 GiB | **12.98** | **7.01** | `10/10` pass, bit-exact |
| Laptop (i7-13620H, 8t) | 16 GiB | `fast` (opt-in) | 14.11 GiB | **14.08** | **7.54** | Explicitly badged bounded-error |
| Laptop (i7-13620H, 8t) | **12 GiB** | `exact` (default) | 9.99 GiB | **10.92** | — | `0-ULP` identical SHA-256 to 16 GiB |
| Desktop (9950X3D2, 12t) | 16 GiB | `exact` (default) | 13.98 GiB | **32.01** | **18.92** | `10/10` pass, bit-exact |
| Desktop (9950X3D2, 12t) | 16 GiB | `fast` (opt-in) | 13.98 GiB | **37.58** | **21.11** | Explicitly badged bounded-error |
| Desktop (9950X3D2, 12t) | **8 GiB** | `exact` (default) | 6.40 GiB | **21.33** | — | `0-ULP` identical SHA-256 to 16 GiB |

### 2.4 Head-to-Head vs. `llama.cpp 1.2.0-dev` (Same Consumer Laptop, `16 GiB / 0 B Swap`)

On the identical Intel Core i7-13620H laptop (`MemoryMax=16G`, `MemorySwapMax=0`, same `Qwen4-35B-A3B-UD-Q4_K_XL` GGUF files):
- **`llama.cpp 1.2.0-dev` (`-lm none`):** Killed by Linux OOM killer in **26.2 s** (`oom_kill=1`).
- **`llama.cpp 1.2.0-dev` (default `mmap`):** Page-cache thrashing inside the 16 GiB cap; timed out at **240.4 s** before completing `U1_code_merge`.
- **ByteVerity `bv-qwen4` (`--profile exact`):** Completed `U1_code_merge` at **12.98 tok/s** (`14.11 GiB` peak RAM, `0 B` swap, `0` OOM, `7/7` Python tests passed).

---

## 3. Additional Validations (Long Context, Snapshots & Autonomous Coding)

- **Constant-RAM Long Context (`--infctx --max-ctx 1048576`):** Verified on a 9,757-token 3-needle recall workload at **13.11 GiB** peak RAM, `3/3` needles recalled, `0` exactness mismatches.
- **Cryptographic Prefix Snapshots (`.fpq38`):** ~300 ms save/load (~64 MiB for short context), built-in SHA-256 tamper rejection, verified cold-restart recall across fresh engine processes.
- **8.0 GiB Offline Autonomous Coding (`SWE-bench_Verified` 6-task canonical subset):** Running strictly inside `--memory=8g --memory-swap=8g --network=none` (desktop 12 vCPUs, `$0.00` GPU) resolved **4 / 6 (66.7%)** official test patches at **7.601 GiB** peak RAM (`0 B` swap, `0` OOM). *(Qualification: 6-task canonical validation subset, not a full 500-task leaderboard score.)*

---

## 4. Broader ByteVerity Public Benchmark Portfolio (`github.com/byteverity`)

Outside LLMs, ByteVerity publishes reproducible benchmarks, MIT evaluation harnesses, and signed Linux x86-64 binaries (~**7.04 MB** combined download across 5 standalone archives, excluding datasets/indexes) at `https://github.com/byteverity` (portal: `https://byteverity.github.io/byteverity-benchmarks/`):

| Domain | Repo / Track | Published Result | Honest Qualification / Negative Control |
|---|---|---|---|
| Analytical SQL (`MDM v6.0`, 4.29 MB) | `byteverity/byteverity-mdm` | 866M-row TPC-H-derived workload (`22/22` correct) under **4 GiB RAM** | DuckDB is simpler/faster when datasets fit comfortably in ample RAM |
| Vector Search (`VectorDB v0.3`, 161 KB) | `byteverity-benchmarks` Track 3 | 769K × 1,024-d vectors, **98.85% recall@10** under **512 MiB RAM** | Uses quantized vector indexes (no-quantization claim is specific to Qwen4 BF16) |
| Pattern Search (`Stream-Search v2.0`, 956 KB) | `byteverity-benchmarks` Track 5 | **5.8–9.64× faster than `ripgrep`** on repeated indexed repo searches; **189×** dynamic rule update vs Vectorscan | `ripgrep` is faster on one-shot unindexed cold directory scans |
| Compression (`fpzstd 2.0.0`, 956 KB) | `byteverity-benchmarks` Track 6 | Up to **3.6×** faster decompression / **1.52×** compression vs `zstd 1.6.0` (12t Silesia, RFC 8878 interoperable) | Measured on 12-thread Silesia corpus |
| Optimal Transport (`BDT-COT v5.0.1`, 670 KB) | `byteverity-benchmarks` Track 4 | Trillion-pairing exact OT solved in **2.36 GiB RAM** with duality certificate | Specialized exact OT problem class |
| Deterministic Rules (`Validity`) | `byteverity/rulearena-evidence` | **617 / 816 (75.6%)** zero-label RuleArena problems with frozen rescorable outputs | Official reference scorer scripts included |
