# Security, Privacy & Independent Audit Guide — ByteVerity `bv-qwen4` (v2.0.5)

Never take a vendor's word for offline privacy, binary hygiene, or cryptographic integrity. Every check below can be run locally before you trust a single binary with your prompts or files.

> **Explicit Legal Permission to Audit:** Section 4.1(c) of [`LICENSE.txt`](LICENSE.txt) explicitly permits running `objdump -d`, `readelf`, `ldd`, `strings`, checksum/signature verification, cgroup memory/swap accounting, and network-isolation auditing on all distributed binaries.

---

## 1. Verify Checksums & Ed25519 Signatures Offline

Every release archive and `SHA256SUMS.txt` carries a detached Ed25519 signature (`.sig`) verifiable against `BYTEVERITY_RELEASE_PUBKEY.pem`:

```bash
cd releases/
sha256sum -c SHA256SUMS.txt          # on macOS: shasum -a 256 -c SHA256SUMS.txt
# Note: macOS /usr/bin/openssl is LibreSSL (lacks -rawin); use Homebrew OpenSSL 3:
#   OPENSSL_BIN="$(brew --prefix openssl@3)/bin/openssl"
OPENSSL_BIN="${OPENSSL_BIN:-openssl}"
for f in bv-qwen4-2.0.5-*.tar.gz bv-qwen4-2.0.5-*.zip SHA256SUMS.txt; do
  "$OPENSSL_BIN" pkeyutl -verify -pubin -inkey BYTEVERITY_RELEASE_PUBKEY.pem -rawin -in "$f" -sigfile "${f}.sig"
done
```

---

## 2. Verify Zero AVX-512 (`ZMM=0`) & 100% Static Linux Binaries

All 6 Linux x86-64 binaries (`bv-qwen4`, `bin/bv-qwen4-engine`, `bin/bv-pack-bf16`, `bin/bv-pack-q4`, `bin/bv-connect-run`, `bin/bv-cert-verify`) are **100% statically linked** (zero `glibc`, `libstdc++`, or `libgomp` runtime dependencies) and compiled with **`ZMM=0`** (AVX2/FMA/F16C only; Windows `x86_64` engine is also build-audited `ZMM=0`). On macOS `darwin-arm64`, `otool -L ./bin/bv-qwen4-engine` links strictly `/usr/lib/libSystem.B.dylib` only (runtime-dispatched `SME2` on M4–M6; zero SME/SVE instructions executed on M1–M3). The local loopback Web UI (`127.0.0.1`) enforces `POST`, loopback `Origin`, `Content-Type: application/json`, and request body/header limits on all `/api/*` mutation/query endpoints.

```bash
# 1. Confirm zero AVX-512 (zmm*) instructions across all native x86-64 C/C++ binaries
for b in bin/bv-qwen4-engine bin/bv-pack-bf16 bin/bv-pack-q4 bin/bv-cert-verify; do
  python3 ./bin/verify_qwen4_parity.py --check-binary-avx2 "$b"
done

# 2. Confirm zero dynamic GLIBC / GLIBCXX dependencies (100% static executables)
readelf -V ./bv-qwen4 ./bin/bv-qwen4-engine ./bin/bv-pack-bf16 ./bin/bv-pack-q4 ./bin/bv-connect-run ./bin/bv-cert-verify
# Expected: "No version information found in this file." on all 6 binaries
```

---

## 3. Verify Zero Network Activity & Zero Telemetry

1. **Kernel network namespace isolation:** Run `./verify_offline.sh`, `./bv-qwen4 guide`, `./bv-qwen4 chat`, or `./bv-qwen4 bench` inside `docker run --network=none ...` where `/proc/net/dev` contains **only `lo`** (on Linux hosts without AppArmor userns restrictions, `unshare -rn` works too). Every feature continues working identically.
2. **Syscall & Socket Audit:**
   - **Linux (`strace`):**
     ```bash
     strace -f -e trace=connect,sendto,recvfrom,socket ./bv-qwen4 self-test --skip-model 2>&1 | grep -E "AF_INET|AF_INET6"
     # Expected: zero external IPv4/IPv6 network connections
     ```
   - **macOS:** Disconnect Wi-Fi/Ethernet (every offline command works identically), or audit live sockets with `lsof -nP -i -a -p <pid>` (`bv-qwen4 web` listens strictly on `127.0.0.1:<port>`, inference engine opens zero sockets).
3. **Web UI binding (`bv-qwen4 web`):** Hard-coded strictly to `127.0.0.1:<port>` (loopback only, never `0.0.0.0`).
4. **Local log disclosure (`bv-connect-run`):** `bin/bv-connect-run` imports zero `net/http` or outbound network packages. It writes an optional local audit log only if explicitly configured via local path; default execution writes nothing outside your working directory / `~/.bv-qwen4`.

---

## 4. Recompile the MIT `.bvcert` Receipt & Witness Verifier From Source

`bin/bv_cert_verify.cpp` is bundled verbatim in every release archive and in `tools/` under the **MIT License** (single self-contained C++20 file, zero external dependencies). It independently verifies tamper-evident `PAYLOAD_SHA256` integrity, `.bvcert` v1.0 schema structure, and non-empty witness/audit fields *(distinct from Ed25519 digital signatures, which protect release archives in §1 and offline `.bvlic` entitlements in §5)*. You do not have to trust our prebuilt `bin/bv-cert-verify`:

```bash
g++ -O3 -std=c++20 ./bin/bv_cert_verify.cpp -o /tmp/my-bv-cert-verify
/tmp/my-bv-cert-verify --self-test

# Emit a fresh .bvcert receipt from a bundled capsule and verify it with YOUR compiled binary:
./bv-qwen4 capsules eval --capsule personal-finance-toolkit --rule simple_interest_maturity \
  --inputs '{"principal":10000,"annual_rate_pct":6.5,"years":3}' --emit-cert /tmp/test.bvcert
/tmp/my-bv-cert-verify /tmp/test.bvcert
```

---

## 5. Verify Perpetual Offline Personal Licence (`personal_eval_free.bvlic`)

Inspect the bundled personal entitlement directly—it is plain signed JSON (verified offline against `capsules/connect_authority.pub`):

```bash
cat ./capsules/personal_eval_free.bvlic
./bv-qwen4 license status
```

Confirm:
- `"perpetual_read_after_expiry": true`
- `"expires_utc": "2099-12-29T18:18:05Z"`
- Zero remote activation server, zero phone-home check, zero revocation endpoint. Under Schedule A of [`LICENSE.txt`](LICENSE.txt), Personal Non-Commercial Use continues working offline permanently even if ByteVerity ceases to exist.

---

## 6. Verify Training Boundary & Inference-Only Scope

This release contains zero training, fine-tuning, capsule compilation, or signing-key tooling:
```bash
./bv-qwen4 train
# Exact output: Training is available for enterprises.
```

---

## 7. Security Contact

To report a security issue, binary verification discrepancy, or licence question: `mohit@byteverity.com`.
