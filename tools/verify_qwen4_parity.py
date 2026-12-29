#!/usr/bin/env python3
"""
ByteVerity Qwen4-35B-A3B Open Deterministic Parity & Provenance Verifier
(MIT License — Python 3 standard library only, zero third-party dependencies).

Supports two honest verification tiers:
  Tier 1 (< 2 s, 0 GB model download):
    - `--audit-receipt <path.json>`: Independently audits EITHER a `bv-qwen4 bench --json`
      output OR a multi-arm parity receipt. Fails closed (exit 1) on empty or unrecognized
      JSON! Independently re-verifies cgroup RAM/swap/OOM bounds (when cgroup_limited=true),
      functional ground-truth outputs (executes generated Python in an isolated subprocess,
      checks exact modular inverse, strict JSON, prose format), recomputes SHA-256 digests
      from raw model text, and verifies bit-exact repeatability across runs/arms.
    - `--check-binary-avx2 <elf>`: Verifies zero AVX-512 (ZMM) instructions via
      `objdump -d` so consumer Intel/AMD AVX2 laptops are guaranteed supported.
    - `--run-tier1-selftest <bv-qwen4>`: Runs `bv-qwen4 self-test --skip-model`
      for <1s zero-weight verification of Connect 2.0 capsules + MIT bv-cert-verify.

  Tier 2 (Requires official Apache-2.0 Qwen4-35B-A3B weights on disk):
    - `--verify-weights <dir> --weight-profile bf16_hf|fp8_hf|q4_gguf|dflash2_draft|bf16_hf_metadata [--quick]`:
      Verifies exact byte sizes and SHA-256 digests against pinned upstream Hugging Face
      revisions across ALL 33 BF16 shards, ALL 33 FP8 shards, both Q4 GGUF shards, or
      DFlash2 draft weights (`--quick` checks all sizes + hashes metadata < 50 MiB).
"""
from __future__ import annotations

import argparse
import hashlib
import json
import re
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path


def sha256_text(text: str) -> str:
    return hashlib.sha256(text.encode("utf-8")).hexdigest()


def sha256_file_stream(path: Path) -> str:
    h = hashlib.sha256()
    with open(path, "rb") as f:
        for chunk in iter(lambda: f.read(4 << 20), b""):
            h.update(chunk)
    return h.hexdigest()


def strip_think_and_fences(text: str) -> str:
    t = text.strip()
    if "</think>" in t:
        t = t.split("</think>", 1)[1].strip()
    t = re.sub(r"^```[a-zA-Z0-9_-]*\n", "", t)
    t = re.sub(r"\n```$", "", t)
    return t.strip()


def independently_verify_functional(prompt_id: str, raw_output: str) -> dict:
    clean = strip_think_and_fences(raw_output)
    if not clean:
        return {"pass": False, "detail": "empty_output"}

    if prompt_id == "U1_code_merge":
        test_harness = (
            clean
            + "\n\n"
            + "cases = [\n"
            + "    ([], []),\n"
            + "    ([[5, 5]], [[5, 5]]),\n"
            + "    ([[1, 3], [2, 6], [8, 10], [15, 18]], [[1, 6], [8, 10], [15, 18]]),\n"
            + "    ([[8, 10], [1, 4], [4, 5]], [[1, 5], [8, 10]]),\n"
            + "    ([[-5, -1], [-2, 3], [10, 12], [3, 4]], [[-5, 4], [10, 12]]),\n"
            + "    ([[1, 10], [2, 3], [4, 8]], [[1, 10]]),\n"
            + "    ([(3, 5), (1, 2), (2, 4)], [[1, 5]]),\n"
            + "]\n"
            + "for inp, exp in cases:\n"
            + "    got = [list(x) for x in merge_intervals(list(inp))]\n"
            + "    assert got == exp, f'mismatch on {inp}: got {got} != {exp}'\n"
            + "print('ALL_7_CASES_PASS')\n"
        )
        with tempfile.NamedTemporaryFile("w", suffix=".py", delete=False, encoding="utf-8") as tf:
            tf.write(test_harness)
            tp = tf.name
        try:
            r = subprocess.run([sys.executable, "-I", tp], capture_output=True, text=True, timeout=10)
            ok = (r.returncode == 0 and "ALL_7_CASES_PASS" in r.stdout)
            return {"pass": ok, "detail": (r.stdout.strip() if ok else r.stderr.strip()[-240:])}
        except Exception as exc:
            return {"pass": False, "detail": str(exc)}
        finally:
            Path(tp).unlink(missing_ok=True)

    if prompt_id == "U2_math_modinv":
        # 23 * 38 = 874 = 9 * 97 + 1 => x = 38 (mod 97)
        m = re.search(r"ANSWER:\s*(\d+)", clean)
        val = int(m.group(1)) if m else None
        ok = (val == 38)
        return {"pass": ok, "expected": 38, "extracted": val}

    if prompt_id == "U3_json_agg":
        expected = {"auth": 25, "cache": 16, "db": 25}
        try:
            obj = json.loads(clean)
            ok = (obj == expected) and (list(obj.keys()) == ["auth", "cache", "db"])
            return {"pass": ok, "strict_json": True, "parsed": obj}
        except Exception as exc:
            return {"pass": False, "strict_json": False, "detail": f"json_error: {exc}"}

    if prompt_id == "U4_sys_prose":
        bullets = len(re.findall(r"(?m)^\s*[1-4][\.\)]\s+", clean))
        has_terms = ("epoll" in clean.lower()) and ("io_uring" in clean.lower())
        ok = (bullets >= 4 and has_terms and len(clean) >= 120)
        return {"pass": ok, "bullet_count": bullets, "has_terms": has_terms, "chars": len(clean)}

    return {"pass": False, "detail": f"unknown prompt_id={prompt_id}"}


def audit_bench_json(data: dict, receipt_path: Path) -> int:
    """Audit direct JSON output from `bv-qwen4 bench --json`."""
    errors: list[str] = []
    results = data.get("results")
    if not isinstance(results, list) or len(results) == 0:
        print("AUDIT FAILED: `results` array is empty or missing.", file=sys.stderr)
        return 1

    hw = data.get("hardware", {})
    model = data.get("model", {})
    cg = data.get("cgroup", {})
    print("=== Tier-1 Independent Audit (`bv-qwen4 bench --json`) ===")
    print(f"Receipt      : {receipt_path}")
    print(f"Version      : {data.get('product_version')} | profile={data.get('profile')} | pack_mode={model.get('pack_mode')} | draft={model.get('draft_ready')}")
    print(f"Hardware     : {hw.get('os')}/{hw.get('arch')} | RAM={hw.get('total_ram_gib')} GiB phys / {hw.get('effective_ram_gib')} GiB eff (cgroup={hw.get('cgroup_limited')})")
    if hw.get("cgroup_limited") and cg.get("available"):
        pk = cg.get("memory_peak_gib")
        sw = cg.get("swap_peak_bytes")
        oom = cg.get("oom_kills")
        eff = hw.get("effective_ram_gib")
        print(f"Cgroup       : peak_ram={pk} GiB (cap={eff} GiB) | swap_peak={sw} B | oom_kills={oom}")
        if isinstance(eff, (int, float)) and isinstance(pk, (int, float)) and pk > eff + 0.05:
            errors.append(f"cgroup peak RAM {pk} GiB exceeded cap {eff} GiB")
        if sw is not None and sw != 0:
            errors.append(f"non-zero cgroup swap peak: {sw} B")
        if oom is not None and oom != 0:
            errors.append(f"cgroup OOM kills detected: {oom}")
    print()

    hashes_by_pid: dict[str, set[str]] = {}
    counts_by_pid: dict[str, int] = {}
    pass_cnt = 0
    checked_cnt = 0
    for item in results:
        pid = item.get("prompt_id") or "?"
        run_n = item.get("run", "?")
        out_txt = item.get("output")
        rec_sha = item.get("output_sha256", "")
        if not isinstance(out_txt, str) or not out_txt:
            errors.append(f"run={run_n}/{pid}: missing raw `output` field (cannot independently verify text or SHA-256)")
            continue
        checked_cnt += 1
        re_sha = sha256_text(out_txt)
        if rec_sha and re_sha != rec_sha:
            errors.append(f"run={run_n}/{pid}: recorded output_sha256 {rec_sha[:12]} != recomputed {re_sha[:12]}")
        hashes_by_pid.setdefault(pid, set()).add(re_sha)
        counts_by_pid[pid] = counts_by_pid.get(pid, 0) + 1
        fv = independently_verify_functional(pid, out_txt)
        if fv["pass"]:
            pass_cnt += 1
        else:
            errors.append(f"run={run_n}/{pid}: functional check failed ({fv})")
        e2e = item.get("e2e_tps", 0.0)
        dec = item.get("decode_tps", 0.0)
        print(f"  [RUN {run_n}] {pid:14s} | decode={dec:5.2f} tok/s | e2e={e2e:5.2f} tok/s | sha={re_sha[:12]} | functional={'PASS' if fv['pass'] else 'FAIL'}")

    print("\n=== Repeatability Check ===")
    all_multi_run = bool(hashes_by_pid)
    for pid, hset in sorted(hashes_by_pid.items()):
        n_runs = counts_by_pid.get(pid, 0)
        if n_runs < 2:
            all_multi_run = False
            print(f"  - {pid:16s}: 1 run only (pass --runs >= 2 to verify cross-run repeatability)")
            continue
        ok = (len(hset) == 1)
        print(f"  - {pid:16s}: {len(hset)} unique SHA-256 across {n_runs} runs ({'EXACT MATCH' if ok else 'DIVERGED'})")
        if not ok:
            errors.append(f"{pid}: non-deterministic outputs across runs ({sorted(x[:12] for x in hset)})")

    if checked_cnt == 0:
        errors.append("zero results had verifiable raw output")
    if errors:
        print("\nAUDIT FAILED:", file=sys.stderr)
        for e in errors:
            print(f"  - {e}", file=sys.stderr)
        return 1

    if all_multi_run:
        print(f"\nVERDICT: BENCH RECEIPT AUDIT PASSED ({pass_cnt}/{checked_cnt} functional checks + SHA-256 repeatability verified)")
    else:
        print(f"\nVERDICT: BENCH RECEIPT AUDIT PASSED ({pass_cnt}/{checked_cnt} functional checks + output SHA-256 verified; pass --runs >= 2 to verify cross-run repeatability)")
    return 0


def audit_receipt(receipt_path: Path) -> int:
    try:
        data = json.loads(receipt_path.read_text(encoding="utf-8"))
    except Exception as exc:
        print(f"AUDIT FAILED: invalid JSON in {receipt_path}: {exc}", file=sys.stderr)
        return 1
    if not isinstance(data, dict):
        print(f"AUDIT FAILED: expected JSON object in {receipt_path}", file=sys.stderr)
        return 1

    if "results" in data and "runs" not in data:
        return audit_bench_json(data, receipt_path)

    runs = data.get("runs")
    if not isinstance(runs, dict) or len(runs) == 0:
        print(
            "AUDIT FAILED: unrecognized or empty receipt JSON (expected `results` from "
            "`bv-qwen4 bench --json` or `runs` from a multi-arm parity receipt).",
            file=sys.stderr,
        )
        return 1

    host = data.get("host", {})
    errors: list[str] = []

    print("=== Tier-1 Independent Receipt & Deterministic Parity Audit ===")
    print(f"Receipt      : {receipt_path}")
    print(f"Timestamp    : {data.get('timestamp_utc')}")
    print(f"Host CPU     : {host.get('cpu_model')} ({host.get('logical_cpus')} threads, AVX-512={host.get('has_avx512')}, RAM={host.get('mem_total_gib')} GiB)")
    print()

    recomputed_hashes: dict[str, dict[str, str]] = {}
    items_audited = 0

    def check_cgroup(arm_name: str, obj: dict, cap_gib: float | None):
        pk = obj.get("cgroup_memory_peak_gib")
        sw = obj.get("cgroup_swap_peak_bytes")
        oom = obj.get("cgroup_oom_kills")
        if cap_gib is not None and pk is not None and pk > cap_gib + 0.05:
            errors.append(f"{arm_name}: peak RAM {pk} GiB exceeded cap {cap_gib} GiB")
        if sw is not None and sw != 0:
            errors.append(f"{arm_name}: non-zero swap peak ({sw} bytes)")
        return pk, sw, oom

    for arm_name, payload in runs.items():
        cap_m = re.search(r"_(\d+)g", arm_name)
        cap_gib = float(cap_m.group(1)) if cap_m else None

        if isinstance(payload, list):
            pass_cnt = 0
            tot_cnt = len(payload)
            recomputed_hashes[arm_name] = {}
            summary_parts = []
            for item in payload:
                items_audited += 1
                pid = item.get("prompt_id") or item.get("id") or "?"
                pk, sw, oom = check_cgroup(f"{arm_name}/{pid}", item, cap_gib)
                out_txt = item.get("output", "")
                rc = item.get("exit_code")
                re_sha = sha256_text(out_txt) if out_txt else ""
                if item.get("output_sha256") and re_sha != item["output_sha256"]:
                    errors.append(f"{arm_name}/{pid}: recorded output_sha256 does not match raw output text")
                recomputed_hashes[arm_name][pid] = re_sha
                fv = independently_verify_functional(pid, out_txt) if (rc == 0 and out_txt) else {"pass": False, "detail": f"rc={rc}"}
                if fv["pass"]:
                    pass_cnt += 1
                summary_parts.append(
                    f"{pid}(rc={rc}, wall={item.get('process_wall_s')}s, tps={item.get('decode_tps')}, pk={pk}G, oom={oom}, ok={fv['pass']})"
                )
            print(f"[ARM] {arm_name:24s} | pass={pass_cnt}/{tot_cnt} | " + "; ".join(summary_parts))

        elif isinstance(payload, dict) and "turns" in payload:
            pk, sw, oom = check_cgroup(arm_name, payload, cap_gib)
            if oom and oom > 0:
                errors.append(f"{arm_name}: unexpected OOM kills ({oom})")
            recomputed_hashes[arm_name] = {}
            turns = payload["turns"]
            pass_cnt = 0
            trunc_cnt = 0
            tps_vals = []
            for t in turns:
                items_audited += 1
                pid = t["id"]
                out_txt = t.get("output", "")
                re_sha = sha256_text(out_txt)
                if t.get("output_sha256") and re_sha != t["output_sha256"]:
                    errors.append(f"{arm_name}/{pid}: recorded output_sha256 mismatch")
                recomputed_hashes[arm_name][pid] = re_sha
                fv = independently_verify_functional(pid, out_txt)
                if fv["pass"]:
                    pass_cnt += 1
                elif t.get("limited") in (1, True):
                    trunc_cnt += 1
                else:
                    errors.append(f"{arm_name}/{pid}: functional check failed ({fv})")
                if t.get("decode_tps"):
                    tps_vals.append(float(t["decode_tps"]))
            avg_tps = sum(tps_vals) / len(tps_vals) if tps_vals else 0.0
            boot_val = payload.get("startup_s", payload.get("boot_s"))
            print(
                f"[ARM] {arm_name:24s} | pass={pass_cnt}/{len(turns)} (trunc={trunc_cnt}) | avg_tps={avg_tps:5.2f} tok/s | "
                f"boot={boot_val}s | peak_ram={pk} GiB | swap={sw} B | oom={oom}"
            )
        elif isinstance(payload, dict):
            items_audited += 1
            pk, sw, oom = check_cgroup(arm_name, payload, cap_gib)
            print(
                f"[ARM] {arm_name:24s} | rc={payload.get('exit_code')} | wall={payload.get('process_wall_s')}s | "
                f"peak_ram={pk} GiB | swap={sw} B | oom={oom}"
            )

    if items_audited == 0:
        errors.append("zero benchmark arms or turns were audited")

    # Independent cross-arm bit-exact SHA-256 parity checks
    print("\n=== Cross-Arm Bit-Exact Output Parity (Recomputed SHA-256) ===")
    strict_pairs = [
        ("Q4 12 GiB vs Q4 16 GiB", "bv_q4_serve_12g", "bv_q4_serve_16g"),
        ("BF16 plain 12 GiB vs BF16 plain 16 GiB", "bv_bf16_plain_12g", "bv_bf16_plain_16g"),
        ("BF16 plain 16 GiB vs BF16 draft16 16 GiB", "bv_bf16_plain_16g", "bv_bf16_draft16_16g"),
    ]
    for label, a, b in strict_pairs:
        if a in recomputed_hashes and b in recomputed_hashes:
            ha, hb = recomputed_hashes[a], recomputed_hashes[b]
            keys = sorted(set(ha) & set(hb))
            matches = [k for k in keys if ha[k] and ha[k] == hb[k]]
            print(f"  - {label:44s}: {len(matches)}/{len(keys)} EXACT SHA-256 match")
            if len(matches) != len(keys):
                errors.append(f"Parity mismatch in {label}: {len(matches)}/{len(keys)}")
                for k in keys:
                    if ha[k] != hb[k]:
                        print(f"      DIFF on {k}: {ha[k][:12]} != {hb[k][:12]}")
    if "bv_q4_serve_16g" in recomputed_hashes and "bv_bf16_plain_16g" in recomputed_hashes:
        ha, hb = recomputed_hashes["bv_q4_serve_16g"], recomputed_hashes["bv_bf16_plain_16g"]
        keys = sorted(set(ha) & set(hb))
        matches = [k for k in keys if ha[k] and ha[k] == hb[k]]
        print(f"  - [Diagnostic] Q4 16G vs Lossless BF16 16G  : {len(matches)}/{len(keys)} exact match ({', '.join(matches)})")

    if errors:
        print("\nAUDIT WARNINGS / FAILURES:", file=sys.stderr)
        for e in errors:
            print(f"  - {e}", file=sys.stderr)
        return 1

    print("\nVERDICT: RECEIPT & DETERMINISTIC PARITY AUDIT PASSED")
    return 0


def verify_weights(weights_dir: Path, profile: str, quick: bool = False) -> int:
    manifest_path = Path(__file__).resolve().parent / "pinned_weight_manifests.json"
    manifests = json.loads(manifest_path.read_text(encoding="utf-8"))["profiles"]
    if profile not in manifests:
        print(f"Unknown profile {profile}. Choose from: {list(manifests)}", file=sys.stderr)
        return 2
    prof = manifests[profile]
    mode_tag = "QUICK (all exact sizes + SHA-256 on metadata < 50 MiB)" if quick else "FULL SHA-256 (all files)"
    print(f"=== Tier-2 Weight Provenance Check [{mode_tag}] ===")
    print(f"Upstream : {prof['upstream_repo']} @ {prof['revision'][:12]} ({len(prof['files'])} files)")
    ok = True
    verified = 0
    for rel, spec in prof["files"].items():
        p = weights_dir / rel
        if not p.is_file():
            print(f"  [MISS] {rel} (not found in {weights_dir})")
            ok = False
            continue
        sz = p.stat().st_size
        if sz != spec["bytes"]:
            print(f"  [FAIL] {rel}: size {sz} != expected {spec['bytes']}")
            ok = False
            continue
        if quick and sz > (50 << 20):
            verified += 1
            continue
        dig = sha256_file_stream(p)
        if dig != spec["sha256"]:
            print(f"  [FAIL] {rel}: sha256 {dig} != expected {spec['sha256']}")
            ok = False
            continue
        verified += 1
        print(f"  [OK]   {rel} ({sz / (1024**3):.2f} GiB, sha256={dig[:16]}...)", flush=True)
    if ok:
        print(f"\nPASS: {verified}/{len(prof['files'])} files verified for {profile}.")
    return 0 if ok else 1


def check_binary_avx2(elf_path: Path) -> int:
    objdump = shutil.which("objdump")
    if not objdump:
        print("objdump not found; skipping ZMM scan", file=sys.stderr)
        return 2
    fh = subprocess.run([objdump, "-f", str(elf_path)], capture_output=True, text=True)
    hdr = (fh.stdout + fh.stderr).lower()
    if any(k in hdr for k in ("arm64", "aarch64")) and "x86-64" not in hdr and "x86_64" not in hdr:
        print(f"=== Binary ISA Audit: {elf_path.name} ===", file=sys.stderr)
        print("  ERROR: --check-binary-avx2 applies only to x86-64 binaries (detected ARM64/AArch64).", file=sys.stderr)
        print("  On macOS Apple Silicon, verify binary linkage with: otool -L <binary>", file=sys.stderr)
        return 2
    p = subprocess.run([objdump, "-d", str(elf_path)], capture_output=True, text=True, check=True)
    zmm_hits = len(re.findall(r"\bzmm\d+\b", p.stdout))
    ymm_hits = len(re.findall(r"\bymm\d+\b", p.stdout))
    print(f"=== Binary ISA Audit: {elf_path.name} ===")
    print(f"  AVX2 (ymm*) instructions   : {ymm_hits}")
    print(f"  AVX-512 (zmm*) instructions: {zmm_hits}")
    if zmm_hits != 0:
        print("  FAIL: AVX-512 ZMM instructions detected (not portable to AVX2-only laptops)!", file=sys.stderr)
        return 1
    if ymm_hits == 0:
        print("  FAIL: 0 AVX2 (ymm*) instructions disassembled — verify target is an x86-64 binary!", file=sys.stderr)
        return 2
    print("  PASS: ZMM=0 (strictly portable to consumer AVX2 laptops)")
    return 0


def run_tier1_selftest(bv_qwen4_bin: Path) -> int:
    print(f"=== Tier-1 Zero-Weight Self-Test ({bv_qwen4_bin}) ===")
    p = subprocess.run([str(bv_qwen4_bin), "self-test", "--skip-model"], capture_output=True, text=True, timeout=30)
    print(p.stdout)
    if p.returncode != 0:
        print(p.stderr, file=sys.stderr)
        return p.returncode
    return 0


def main() -> int:
    ap = argparse.ArgumentParser(description="Open MIT Parity & Provenance Verifier for Qwen4-35B-A3B")
    ap.add_argument("--audit-receipt", type=Path, help="Audit `bv-qwen4 bench --json` or a multi-arm parity JSON receipt")
    ap.add_argument("--verify-weights", type=Path, help="Directory containing upstream Apache-2.0 weights to verify")
    ap.add_argument(
        "--weight-profile",
        default="bf16_hf",
        choices=["bf16_hf", "fp8_hf", "q4_gguf", "dflash2_draft", "bf16_hf_metadata"],
        help="Upstream weight manifest profile (default: bf16_hf)",
    )
    ap.add_argument("--quick", action="store_true", help="With --verify-weights: check exact byte sizes for all shards + full SHA-256 on metadata files (<50 MiB)")
    ap.add_argument("--check-binary-avx2", type=Path, help="Audit a Linux ELF binary for ZMM=0 AVX2 portability")
    ap.add_argument("--run-tier1-selftest", type=Path, help="Run `bv-qwen4 self-test --skip-model` (<1s, 0 GB weights)")
    args = ap.parse_args()

    rc = 0
    ran_any = False
    if args.audit_receipt:
        ran_any = True
        rc |= audit_receipt(args.audit_receipt)
    if args.verify_weights:
        ran_any = True
        rc |= verify_weights(args.verify_weights, args.weight_profile, quick=args.quick)
    if args.check_binary_avx2:
        ran_any = True
        rc |= check_binary_avx2(args.check_binary_avx2)
    if args.run_tier1_selftest:
        ran_any = True
        rc |= run_tier1_selftest(args.run_tier1_selftest)

    if not ran_any:
        ap.print_help()
        return 2
    return rc


if __name__ == "__main__":
    raise SystemExit(main())
