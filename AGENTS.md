# `AGENTS.md` — Non-Interactive Guide for Coding Agents Evaluating ByteVerity `bv-qwen4` (v2.0.5)

If a human handed you this repository and asked *"Can you get this running on my machine and show me whether it does what they claim?"*, follow this workflow in order. Every command is **non-interactive**, emits **machine-readable JSON** (including structured `{"ok": false, "error": "...", "exit_code": N}` error payloads on `--json` / JSON-default commands), and separates **three independent completion milestones**:

1. **Milestone 1 — Package Health (0 GB download, < 5 seconds):** Signature/SHA-256 integrity, all 7 AEAD Connect capsules, MIT `bv-cert-verify`, ISA/static-linkage audit, perpetual offline licence, and loopback Web UI.
2. **Milestone 2 — Model Readiness (local weights + 1-time pack):** Upstream weight provenance (`verify_qwen4_parity.py --verify-weights`), local pack, and `setup-model --import` reporting `"ready": true`.
3. **Milestone 3 — Live Inference & Parity:** Fast plain prompt, 2-pass `bench --json` audited by MIT `verify_qwen4_parity.py`, offline `minbpe` grounded demo, cold `.fpq38` snapshot continuation, and zero-network proof.

---

## Step 0: Define Paths & Auto-Select the Safe Weight Tier (5 seconds)

**Critical storage guardrail:** Never write weights or packed layers (`21–47 GiB`) to RAM-backed `tmpfs` (on Linux check `df -Th /tmp`; on macOS check `df -h /tmp`). Pick a local NVMe disk directory for `WORK_DIR`:

```bash
export WORK_DIR="$PWD/work_eval"
export BV_QWEN4_HOME="$WORK_DIR/bv_home"       # isolates config/state from user's ~/.bv-qwen4
export PACK_DIR="$WORK_DIR/packed"
export BF16_DIR="$WORK_DIR/weights/Qwen4-35B-A3B"
export FP8_DIR="$WORK_DIR/weights/Qwen4-35B-A3B-FP8"
export GGUF_DIR="$WORK_DIR/weights/Qwen4-35B-A3B-GGUF/UD-Q4_K_XL"
export DFLASH2_DIR="$WORK_DIR/weights/Qwen4-35B-A3B-Dflash2"
mkdir -p "$WORK_DIR" "$PACK_DIR"
```

### Automatic Hardware + Free-Disk Tier Selection
Check installed RAM and free disk space on `$WORK_DIR` before downloading anything:

| Tier | Download | Pack | Total Disk Needed | Min RAM | Rule Output (`preflight_hardware_check`) |
|---|---:|---:|---:|---:|---|
| **BF16** (unquantized) | 106 GiB | 47 GiB | **~153 GiB** | 16 GiB | `READY_ALL_TIERS_INCL_LOSSLESS_BF16` |
| **FP8** (official) | 56 GiB | 31 GiB | **~87 GiB** | 16 GiB | `READY_FP8_OR_Q4_LOCAL_INFERENCE` |
| **Q4** (`UD-Q4_K_XL`) | 34 GiB | 21 GiB | **~55 GiB** | 8 GiB | `READY_Q4_ONLY_LOCAL_INFERENCE` / `READY_Q4_8GB_MODE` |
| *Under 55 GiB disk or 8 GiB RAM* | — | — | `< 55 GiB` | `< 8 GiB` | Complete **Milestone 1 only** (zero-model) |

```bash
# Quick cross-platform programmatic check (works identically on Linux & macOS) once $PKG is unpacked in Step 1:
FREE_GB=$(python3 -c "import shutil,sys; print(shutil.disk_usage(sys.argv[1]).free // (1024**3))" "$WORK_DIR")
RAM_GB=$("$PKG/bv-qwen4" setup-model --check-hardware | python3 -c "import sys,json; print(int(json.load(sys.stdin)['effective_ram_gib']))")
"$PKG/bv-qwen4" capsules eval --capsule ask-byteverity --rule preflight_hardware_check \
  --inputs "{\"ram_gb\":${RAM_GB},\"free_disk_gb\":${FREE_GB}}"
```

---

## Step 1: Fetch, Verify & Unpack Release Archive (Milestone 1 Prep)

Pick the archive matching OS/arch: `linux-x86_64`, `linux-arm64`, `darwin-arm64`, `darwin-x86_64` (`.tar.gz`), or `windows-x86_64`, `windows-arm64` (`.zip`).

```bash
# Option A: Clone the repository (includes all 6 archives, SHA256SUMS.txt, .sig files & tools/ in releases/):
git clone --depth 1 https://github.com/byteverity/bv-qwen4.git && cd bv-qwen4

# Option B: Fetch a single platform archive (~5.5 MB) + signature + pubkey from GitHub Releases (no git clone needed):
#   BASE="https://github.com/byteverity/bv-qwen4/releases/download/v2.0.5"
#   mkdir -p releases && (cd releases && curl -fLO "$BASE/bv-qwen4-2.0.5-linux-x86_64.tar.gz" \
#     -O "$BASE/bv-qwen4-2.0.5-linux-x86_64.tar.gz.sig" -O "$BASE/BYTEVERITY_RELEASE_PUBKEY.pem" -O "$BASE/SHA256SUMS.txt")

# Verify SHA-256 & Ed25519 signature (on macOS use `shasum -a 256 -c` and `"$(brew --prefix openssl@3)/bin/openssl"` for -rawin):
(cd releases && sha256sum -c --ignore-missing SHA256SUMS.txt)
openssl pkeyutl -verify -pubin -inkey releases/BYTEVERITY_RELEASE_PUBKEY.pem -rawin \
  -in releases/bv-qwen4-2.0.5-linux-x86_64.tar.gz \
  -sigfile releases/bv-qwen4-2.0.5-linux-x86_64.tar.gz.sig

tar -xzf releases/bv-qwen4-2.0.5-linux-x86_64.tar.gz -C "$WORK_DIR"
export PKG="$WORK_DIR/bv-qwen4-2.0.5-linux-x86_64"
```
*(Windows PowerShell note: `Expand-Archive releases\bv-qwen4-2.0.5-windows-x86_64.zip -DestinationPath .\work_eval` creates `.\work_eval\bv-qwen4-2.0.5-windows-x86_64\`, containing `verify_offline.ps1` and `bv-qwen4.exe`.)*

---

## Step 2: Milestone 1 — Package Health Verification (0 GB Model, < 2 seconds)

```bash
# 1. Full offline self-test (all 7 AEAD capsules, perpetual 2099 licence, MIT bv-cert-verify, train boundary)
"$PKG/verify_offline.sh"

# 2. Binary portability & ISA audit:
#    - Linux x86-64 (confirm ZMM=0 AVX2-only and 0 GLIBC/GLIBCXX deps):
python3 "$PKG/bin/verify_qwen4_parity.py" --check-binary-avx2 "$PKG/bin/bv-qwen4-engine"
readelf -V "$PKG/bin/bv-qwen4-engine" "$PKG/bin/bv-cert-verify" "$PKG/bin/bv-pack-bf16" "$PKG/bin/bv-pack-q4"
#    - macOS Apple Silicon (darwin-arm64; confirm zero external dylibs beyond /usr/lib/libSystem.B.dylib):
#      otool -L "$PKG/bin/bv-qwen4-engine" "$PKG/bin/bv-pack-bf16" "$PKG/bin/bv-pack-q4" "$PKG/bin/bv-cert-verify"
#      (If downloaded via a web browser on macOS, first run: xattr -dr com.apple.quarantine "$PKG")

# 3. Optional: recompile MIT bv_cert_verify.cpp from source & run its self-test
g++ -O3 -std=c++20 "$PKG/bin/bv_cert_verify.cpp" -o "$WORK_DIR/rebuilt_bv_cert_verify" && "$WORK_DIR/rebuilt_bv_cert_verify" --self-test

# 4. Machine-readable JSON checks
"$PKG/bv-qwen4" doctor
"$PKG/bv-qwen4" setup-model --check-hardware
"$PKG/bv-qwen4" guide --json "Can ByteVerity revoke my personal license?"
"$PKG/bv-qwen4" capsules list
"$PKG/bv-qwen4" capsules query --capsule minbpe --level full "get_stats merge"
"$PKG/bv-qwen4" capsules eval --capsule personal-finance-toolkit --rule simple_interest_maturity \
  --inputs '{"principal":10000,"annual_rate_pct":6.5,"years":3}'
```

### Optional: Built-In Read-Only Connect 2.0 MCP Stdio Server
`bv-qwen4` ships a native offline MCP stdio server over any bundled capsule (zero network, zero model weights required):
```bash
"$PKG/bv-qwen4" capsules mcp --capsule minbpe
```
Exposes read-only MCP capsule query/inspect/eval tools over JSON-RPC stdio so MCP-capable agents can query `ask-byteverity`, `minbpe`, `nanogpt`, `llama-cpp`, `sqlite`, `valkey`, or `personal-finance-toolkit` directly.

**Milestone 1 Pass Criteria:** `verify_offline.sh` exits `0`, `doctor` reports `"capsules_ok": true` and `"license_ok": true`, and `simple_interest_maturity` returns `11950` with `"cert_verified": true`.

---

## Step 3: Milestone 2 — Verify, Pack & Attach Weights (Pick Tier From Step 0)

Check for existing local weights first (original files are read-only and never modified). All verification and packing scripts use **Python 3 stdlib only** (zero `pip` packages beyond `huggingface_hub` for `hf download`). Typical 1-time local pack wall time on NVMe: **~1–3 min (Q4)**, **~2–4 min (FP8)**, **~3–6 min (BF16)**. In `--verify-weights`, `--quick` checks exact byte sizes of all shards + SHA-256 of metadata `< 50 MiB`; omit `--quick` to SHA-256 hash every multi-GB shard.

### Tier A: Lossless Unquantized BF16 (`~153 GiB` total disk, 16 GB RAM)
```bash
hf download Qwen/Qwen4-35B-A3B --revision c93e56b88723044caa5fb44d752795e41f7a0cc8 --local-dir "$BF16_DIR"
python3 "$PKG/bin/verify_qwen4_parity.py" --verify-weights "$BF16_DIR" --weight-profile bf16_hf --quick
python3 "$PKG/bin/bv-pack-bf16-all.py" --model-dir "$BF16_DIR" --out-dir "$PACK_DIR/bf16"
"$PKG/bv-qwen4" setup-model --import "$BF16_DIR" --pack-dir "$PACK_DIR/bf16" --pack-mode bf16 --probe-storage
```

### Tier B: Official FP8 (`~87 GiB` total disk, 16 GB RAM)
```bash
hf download Qwen/Qwen4-35B-A3B-FP8 --revision 96ea0a8503cae69ab63ba4710bce595e50d2998e --local-dir "$FP8_DIR"
python3 "$PKG/bin/verify_qwen4_parity.py" --verify-weights "$FP8_DIR" --weight-profile fp8_hf --quick
python3 "$PKG/bin/bv-pack-fp8.py" --model-dir "$FP8_DIR" --out-dir "$PACK_DIR/fp8"
"$PKG/bv-qwen4" setup-model --import "$FP8_DIR" --pack-dir "$PACK_DIR/fp8" --pack-mode fp8 --probe-storage
```

### Tier C: UD-Q4_K_XL GGUF (`~55 GiB` total disk, 8–16 GB RAM)
```bash
hf download unsloth/Qwen4-35B-A3B-GGUF --revision 93903a4ac761af2b3f55e5f42e42a5264031f542 \
  --include "UD-Q4_K_XL/*" --local-dir "$(dirname "$GGUF_DIR")"
python3 "$PKG/bin/verify_qwen4_parity.py" --verify-weights "$GGUF_DIR" --weight-profile q4_gguf --quick
python3 "$PKG/bin/bv-pack-q4-all.py" \
  --gguf "$GGUF_DIR/Qwen4-35B-A3B-UD-Q4_K_XL-00001-of-00002.gguf" \
  --out-dir "$PACK_DIR/q4_ready"
"$PKG/bv-qwen4" setup-model --import "$PACK_DIR/q4_ready" --probe-storage
```

### Optional 0-ULP Exact DFlash2 Draft (`0.74 GiB`)
```bash
hf download RadixArk/Qwen4-35B-A3B-Dflash2 --revision 162f0a55c9d0649a91eaf7d4514df15f6c5c95c8 --local-dir "$DFLASH2_DIR"
python3 "$PKG/bin/verify_qwen4_parity.py" --verify-weights "$DFLASH2_DIR" --weight-profile dflash2_draft
"$PKG/bv-qwen4" setup-model --draft-dir "$DFLASH2_DIR"    # disable later with --no-draft
```

**Milestone 2 Pass Criteria:** `setup-model` exits `0` and returns `"model": { "ready": true, "pack_mode": "bf16|fp8|q4", ... }`.

---

## Step 4: Milestone 3 — Live Inference, Parity & Zero-Network Proof

### 4.1 Fast Plain-Model Sanity Check (~4–10 s TTFT)
```bash
"$PKG/bv-qwen4" chat --profile exact --max-tokens 160 --json \
  --prompt "Write a concise Python 3 function binary_search(arr, target) returning index or -1."
```

### 4.2 Hard 16 GiB RAM + 0-Swap 2-Pass Benchmark + MIT Independent Audit
Uses canonical default `--max-tokens 280` so `U4_sys_prose` SHA-256 digests match `BENCHMARKS.md` *(note: Run 1 warms the S3-FIFO expert cache; Run 2+ reflects warm steady-state speed)*:

```bash
# Linux (hard kernel cgroup v2 16 GiB RAM + 0-swap enforcement; without systemd-run use Docker --network=none --memory=16g --memory-swap=16g):
systemd-run --user --scope -p MemoryMax=16G -p MemorySwapMax=0 \
  "$PKG/bv-qwen4" bench --runs 2 --profile exact --json > "$WORK_DIR/bench_receipt.json"

# macOS bare-metal equivalent (verify 0.00 MiB swap growth + OS peak RSS via /usr/bin/time -l):
#   sysctl vm.swapusage
#   /usr/bin/time -l "$PKG/bv-qwen4" bench --runs 2 --profile exact --json > "$WORK_DIR/bench_receipt.json"
#   sysctl vm.swapusage

# Independently executes 7 unit tests on U1_code_merge, validates U4 prose,
# recomputes SHA-256s, checks cross-run repeatability and cgroup peak <= 16 GiB / swap == 0 / oom == 0
python3 "$PKG/bin/verify_qwen4_parity.py" --audit-receipt "$WORK_DIR/bench_receipt.json"
```

### 4.3 Offline `minbpe` Grounded Code-Capsule Demo (~20–55 s CPU Prefill)
```bash
"$PKG/bv-qwen4" chat --capsule minbpe --profile exact --max-tokens 1024 --json \
  --prompt "Why does the tokenizer count four occurrences of aa in aaaaa, but perform only two replacements during the first merge? Show the exact implementation in minbpe/base.py responsible and state the resulting integer token ID sequence."
```
Verify: `capsule_facts` references `minbpe/base.py` with verbatim `def merge` (`L25–41`) and `get_stats` signature/docstring context (`L13–22`); `model_output` explains overlapping pair counting vs. non-overlapping replacement (`i += 2`) and states `[256, 256, 97]`.

### 4.4 Cold-Restart `.fpq38` Cryptographic Snapshot Continuation
```bash
"$PKG/bv-qwen4" chat --profile exact --max-tokens 32 --save-state "$BV_QWEN4_HOME/orion.fpq38" \
  --prompt "Remember this secret codename: ORION-9. Reply with only OK."
"$PKG/bv-qwen4" chat --profile exact --max-tokens 48 --load-state "$BV_QWEN4_HOME/orion.fpq38" --json \
  --prompt "What is the secret codename I asked you to remember?"
```
Verify: Turn 2 runs in a fresh process, restores the SHA-256-verified `orion.fpq38` snapshot (~300 ms snapshot I/O, plus cold engine boot + short prompt prefill), and `model_output` contains `ORION-9`. Flipping any byte in `orion.fpq38` fails closed with `SHA-256 integrity check failed (FPQ38_LOAD_REJECTED rc=-9)`.

### 4.5 Zero-Network Proof
- **Linux:** Run under `strace -f -e trace=connect,sendto,recvfrom,socket` or Docker `--network=none`: confirm `0` external `AF_INET`/`AF_INET6` `connect()` calls (`lo` only). *(Avoid `unshare -rn` on Ubuntu 24.04+ where AppArmor restricts unprivileged user namespaces.)*
- **macOS:** Disconnect Wi-Fi/Ethernet and confirm every offline command succeeds, or inspect active sockets with `lsof -nP -i -a -p <pid>` (`bv-qwen4 web` binds strictly `127.0.0.1:<port>`, inference engine opens zero sockets).

---

## Expected JSON Shapes (Success & Failure)

**`setup-model --import ...` (success, exit `0`):**
```json
{
  "hardware": { "os": "linux", "arch": "amd64", "effective_ram_gib": 16, "cgroup_limited": true },
  "model": { "ready": true, "pack_mode": "bf16", "draft_ready": false, "engine_ready": true },
  "threads": 12,
  "profile": "exact"
}
```

**`setup-model --import <incomplete_dir>` (non-destructive failure, exit `1`):**
```json
{
  "hardware": { "...": "..." },
  "model": { "ready": false, "message": "Incomplete BF16 expert pack ... found 0/40 valid layer files." },
  "saved": false
}
```

**Structured CLI JSON error (any `--json` command or JSON-default `capsules` / `setup-model` failure, non-zero exit):**
```json
{
  "ok": false,
  "error": "capsule \"bogus\" not found in .../capsules (available: ask-byteverity, llama-cpp, minbpe, nanogpt, personal-finance-toolkit, sqlite, valkey)",
  "exit_code": 1
}
```

---

## Troubleshooting & Recovery

- **Interrupted `hf download`:** Safe to re-run the exact same `hf download ... --local-dir ...` command; Hugging Face resumes partial shards automatically. Re-verify afterward with `verify_qwen4_parity.py --verify-weights ... --quick`.
- **Interrupted or partial pack (`found N/40 valid layer files`):** Re-run `bv-pack-bf16-all.py`, `bv-pack-fp8.py`, or `bv-pack-q4-all.py` pointing at the same `--out-dir`; existing verified `embed_tokens.bf16` is skipped and layers are overwritten cleanly.
- **Insufficient disk space mid-way:** Delete any partial `$PACK_DIR/bf16` or `$BF16_DIR` and fall back to **Tier C (`Q4`, ~55 GiB total)** or stop at **Milestone 1** (zero-model verification).
- **Web UI already running when model is imported:** No restart needed—`bv-qwen4 web` dynamically reloads `config.json` on `/api/status` and `/api/chat`.
- **macOS `openssl pkeyutl -rawin` error:** Apple's `/usr/bin/openssl` is LibreSSL; install via `brew install openssl@3` and run `"$(brew --prefix openssl@3)/bin/openssl"` (or Homebrew `openssl` on `PATH`) instead.
- **macOS Gatekeeper warning on browser downloads:** Binaries are ad-hoc signed (`Signature=adhoc`); if downloaded via Safari/Chrome instead of `curl`/`git clone`, clear the quarantine attribute with `xattr -dr com.apple.quarantine "$PKG"`.

---

## CLI Contract & Exit Codes Summary

| Command | JSON Output | Non-Interactive? | Expected Exit Code |
|---|---|:---:|:---:|
| `bv-qwen4` (no args) / `<cmd> --help` | — | Yes (prints usage) | `0` |
| `bv-qwen4 version` / `train` | — | Yes | `0` |
| `bv-qwen4 doctor` / `self-test --skip-model` | Default JSON | Yes | `0` on PASS, `1` on FAIL |
| `bv-qwen4 guide "<q>"` | `--json` | Yes | `0` (`1` + JSON error on fail with `--json`) |
| `bv-qwen4 capsules <list\|doctor\|query\|cross-query\|inspect\|eval>` | Default JSON (incl. errors) | Yes | `0` (`1` on error, `40` on tampered cert/lic) |
| `bv-qwen4 capsules mcp [--capsule <name>]` | JSON-RPC stdio | Yes (MCP server) | `0` on EOF |
| `bv-qwen4 setup-model --import ...` | Default JSON (incl. errors) | Yes | `0` if `ready: true`, `1` if incomplete (`saved: false`) |
| `bv-qwen4 bench --runs N [--threads T] --json` | `--json` (incl. errors) | Yes | `0` (`1` on fail) |
| `bv-qwen4 chat --prompt "..." [--threads T] --json` | `--json` (incl. errors) | Yes (omit `--prompt` for REPL) | `0` (`1` on fail) |
| `verify_qwen4_parity.py --audit-receipt <f>` | — | Yes (fails closed on empty JSON) | `0` on PASS, `1` on FAIL |
