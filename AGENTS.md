# `AGENTS.md` — Non-Interactive Guide for Coding Agents Evaluating ByteVerity `bv-qwen4` (v2.0.3)

If a human handed you this repository and asked *"Can you get this running on my machine and show me whether it does what they claim?"*, follow this exact workflow. Every command below is **non-interactive**, supports **`--json`** where applicable, and avoids interactive prompts or hidden traps.

---

## Step 0: Preflight Host Check (2 seconds)

```bash
uname -s -m
nproc
free -h
df -h . /var/tmp
```

**Important storage guardrail:** Never write packed model files (`21–47 GiB`) into `/tmp` if `/tmp` is RAM-backed `tmpfs` (check `df -Th /tmp`). Always pack onto a local NVMe disk directory with sufficient free space:
- **Lossless BF16:** `106 GiB` upstream repo + `47 GiB` packed experts (requires 16 GB RAM).
- **Official FP8:** `56 GiB` upstream repo + `31 GiB` packed experts (requires 16 GB RAM).
- **UD-Q4_K_XL GGUF:** `34 GiB` upstream GGUF + `21 GiB` packed experts (works on **8–16 GB RAM**).
- **Optional DFlash2 draft:** `0.74 GiB` (`RadixArk/Qwen4-35B-A3B-Dflash2`).

---

## Step 1: Verify & Unpack Release Archive (5 seconds)

Pick the archive matching `uname -s -m` in `releases/`:
- `linux-x86_64`, `linux-arm64`, `darwin-x86_64`, `darwin-arm64` (`.tar.gz`)
- `windows-x86_64`, `windows-arm64` (`.zip`)

```bash
# 1. Verify SHA-256 and Ed25519 signature offline
#    (macOS note: use `shasum -a 256 -c SHA256SUMS.txt` and Homebrew OpenSSL 3 for `-rawin`,
#     because macOS `/usr/bin/openssl` is LibreSSL: `"$(brew --prefix openssl@3)/bin/openssl"`)
(cd releases && sha256sum -c SHA256SUMS.txt)
openssl pkeyutl -verify -pubin -inkey releases/BYTEVERITY_RELEASE_PUBKEY.pem -rawin \
  -in releases/bv-qwen4-2.0.3-linux-x86_64.tar.gz \
  -sigfile releases/bv-qwen4-2.0.3-linux-x86_64.tar.gz.sig

# 2. Extract into a clean working directory
mkdir -p work_eval && tar -xzf releases/bv-qwen4-2.0.3-linux-x86_64.tar.gz -C work_eval
PKG="$PWD/work_eval/bv-qwen4-2.0.3-linux-x86_64"

# Optional: isolate config/state so you never pollute the user's ~/.bv-qwen4
export BV_QWEN4_HOME="$PWD/work_eval/bv_home"
```

---

## Step 2: Tier-1 Verification (0 GB Model Download, < 2 seconds)

Run all zero-weight checks first and record exact outputs:

```bash
# 1. Full offline self-test (all 7 AEAD capsules, perpetual 2099 license, MIT bv-cert-verify, train boundary)
"$PKG/verify_offline.sh"

# 2. Binary portability & ISA audit (Linux x86-64: confirm ZMM=0 and 100% static linkage)
python3 "$PKG/bin/verify_qwen4_parity.py" --check-binary-avx2 "$PKG/bin/bv-qwen4-engine"
readelf -V "$PKG/bin/bv-qwen4-engine" "$PKG/bin/bv-cert-verify" "$PKG/bin/bv-pack-bf16" "$PKG/bin/bv-pack-q4"
# Expected: zero GLIBC_* / GLIBCXX_* version requirements (100% static musl)

# 3. Optional: recompile MIT bv_cert_verify.cpp from source with host C++20 compiler & verify self-test
g++ -O3 -std=c++20 "$PKG/bin/bv_cert_verify.cpp" -o /tmp/rebuilt_bv_cert_verify && /tmp/rebuilt_bv_cert_verify --self-test

# 4. Machine-readable JSON checks (Capsules, FAQ, License, Hardware)
"$PKG/bv-qwen4" doctor
"$PKG/bv-qwen4" setup-model --check-hardware
"$PKG/bv-qwen4" guide --json "Can ByteVerity revoke my personal license?"
"$PKG/bv-qwen4" guide --json "Why use Connect capsules instead of fine-tuning or RAG?"
"$PKG/bv-qwen4" capsules list
"$PKG/bv-qwen4" capsules query --capsule minbpe --level full "get_stats merge"
"$PKG/bv-qwen4" capsules eval --capsule personal-finance-toolkit --rule simple_interest_maturity \
  --inputs '{"principal":10000,"annual_rate_pct":6.5,"years":3}'
```

---

## Step 3: Verify & Pack Local Qwen4-35B-A3B Weights (Pick Available Tier)

Check if official weights already exist locally before downloading. Use `--verify-weights` to prove unmodified upstream Apache-2.0 provenance (`--quick` checks all exact file sizes + hashes metadata < 50 MiB; omit `--quick` for full multi-GB SHA-256 verification of every shard).

### Tier A: Lossless Unquantized BF16 (`Qwen/Qwen4-35B-A3B`)
```bash
python3 "$PKG/bin/verify_qwen4_parity.py" --verify-weights "$BF16_DIR" --weight-profile bf16_hf --quick
python3 "$PKG/bin/bv-pack-bf16-all.py" --model-dir "$BF16_DIR" --out-dir "$PACK_DIR/bf16"
"$PKG/bv-qwen4" setup-model --import "$BF16_DIR" --pack-dir "$PACK_DIR/bf16" --pack-mode bf16 --probe-storage
```

### Tier B: Official Apache-2.0 FP8 (`Qwen/Qwen4-35B-A3B-FP8`)
```bash
python3 "$PKG/bin/verify_qwen4_parity.py" --verify-weights "$FP8_DIR" --weight-profile fp8_hf --quick
python3 "$PKG/bin/bv-pack-fp8.py" --model-dir "$FP8_DIR" --out-dir "$PACK_DIR/fp8"
"$PKG/bv-qwen4" setup-model --import "$FP8_DIR" --pack-dir "$PACK_DIR/fp8" --pack-mode fp8 --probe-storage
```

### Tier C: UD-Q4_K_XL GGUF (`unsloth/Qwen4-35B-A3B-GGUF`)
```bash
python3 "$PKG/bin/verify_qwen4_parity.py" --verify-weights "$GGUF_DIR" --weight-profile q4_gguf --quick
python3 "$PKG/bin/bv-pack-q4-all.py" \
  --gguf "$GGUF_DIR/Qwen4-35B-A3B-UD-Q4_K_XL-00001-of-00002.gguf" \
  --out-dir "$PACK_DIR/q4_ready"
"$PKG/bv-qwen4" setup-model --import "$PACK_DIR/q4_ready" --probe-storage
```

### Optional 0-ULP Exact DFlash2 Draft (`RadixArk/Qwen4-35B-A3B-Dflash2`)
- Append `--draft-dir "$DFLASH2_DIR"` to `setup-model --import ...` to enable (`+37–52%` faster structured code decode, `0-ULP` identical SHA-256).
- Pass `--no-draft` (or omit `--draft-dir` on a fresh `--import`) to measure plain no-draft throughput.

---

## Step 4: Tier-2 Independent Claims Verification (CPU-Only, 16 GB Cap, Offline)

### 4.1 Hard 16 GiB RAM + 0-Swap Benchmark + Independent MIT Functional & SHA-256 Audit
On Linux (with user cgroup v2 delegation):
```bash
systemd-run --user --scope -p MemoryMax=16G -p MemorySwapMax=0 \
  "$PKG/bv-qwen4" bench --runs 2 --profile exact --max-tokens 240 --json > bench_receipt.json

# Independently executes 7 Python unit tests on U1_code_merge, checks U4 prose,
# recomputes SHA-256s from raw text, verifies repeatability & cgroup peak < 16 GiB / swap == 0 / oom == 0!
python3 "$PKG/bin/verify_qwen4_parity.py" --audit-receipt bench_receipt.json
```
*(Without `systemd-run`, run inside Docker `--network=none --memory=16g --memory-swap=16g` for simultaneous zero-network + hard 16 GiB / 0-swap enforcement.)*

### 4.2 Offline `minbpe` Grounded Code-Capsule Demo
```bash
"$PKG/bv-qwen4" chat --capsule minbpe --profile exact --max-tokens 768 --json \
  --prompt "Why does the tokenizer count four occurrences of aa in aaaaa, but perform only two replacements during the first merge? Show the exact implementation in minbpe/base.py responsible and state the resulting integer token ID sequence."
```
Verify: `capsule_facts` references `minbpe/base.py` with verbatim `def merge` (and `get_stats`/pair-counting context); `model_output` explains overlapping pair counting vs non-overlapping replacement and states `[256, 256, 97]`.

### 4.3 Cold-Restart `.fpq38` Cryptographic Snapshot Continuation
```bash
"$PKG/bv-qwen4" chat --profile exact --max-tokens 32 --save-state "$BV_QWEN4_HOME/orion.fpq38" \
  --prompt "Remember this secret codename: ORION-9. Reply with only OK."
"$PKG/bv-qwen4" chat --profile exact --max-tokens 48 --load-state "$BV_QWEN4_HOME/orion.fpq38" --json \
  --prompt "What is the secret codename I asked you to remember?"
```
Verify: Turn 2 runs in a **fresh process**, restores `orion.fpq38` in ~300 ms, and `model_output` contains `ORION-9`.

### 4.4 Zero-Network Proof
Run any inference or capsule command under `strace -f -e trace=connect,sendto,recvfrom,socket` or Docker `--network=none`: confirm `0` external `AF_INET`/`AF_INET6` `connect()` calls (`lo` only). *(Note: `unshare -rn` is blocked by default AppArmor userns policies on Ubuntu 24.04+; prefer `strace` or Docker `--network=none`.)*

---

## CLI Contract & Exit Codes Summary

| Command | JSON Flag | Non-Interactive? | Expected Exit Code |
|---|---|:---:|:---:|
| `bv-qwen4` (no args) / `--help` | — | Yes (prints usage) | `0` |
| `bv-qwen4 version` / `train` | — | Yes | `0` |
| `bv-qwen4 doctor` / `self-test --skip-model` | Default JSON | Yes | `0` on PASS, `1` on FAIL |
| `bv-qwen4 guide "<q>"` | `--json` | Yes | `0` |
| `bv-qwen4 capsules <list\|doctor\|query\|inspect\|eval>` | Default JSON | Yes | `0` (`40` on tampered cert/lic) |
| `bv-qwen4 setup-model --import ...` | Default JSON | Yes | `0` if `ready: true`, `1` if incomplete (never overwrites existing valid `config.json`) |
| `bv-qwen4 bench --runs N [--threads T] --json` | `--json` | Yes | `0` |
| `bv-qwen4 chat --prompt "..." [--threads T] --json` | `--json` | Yes (omit `--prompt` for REPL) | `0` |
| `verify_qwen4_parity.py --audit-receipt <f>` | — | Yes (fails closed on empty JSON) | `0` on PASS, `1` on FAIL |
