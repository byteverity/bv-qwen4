# `CLAUDE.md` — Agent Instructions for ByteVerity `bv-qwen4` (v2.1.0)

Follow [`AGENTS.md`](AGENTS.md) for the complete non-interactive setup, verification, JSON contracts, and exit-code guide across **Milestone 1** (0 GB package health, < 5 s), **Milestone 2** (local weight verification & 1-time pack), and **Milestone 3** (live CPU-only inference, parity audit & zero-network proof).

## Key Guardrails Before Running Commands
1. **Isolate state:** Always export `BV_QWEN4_HOME="$WORK_DIR/bv_home"` so evaluation never modifies the user's `~/.bv-qwen4`.
2. **Never write packs to RAM-backed `/tmp`:** Place `$WORK_DIR` and `$PACK_DIR` on local NVMe disk (`55 GiB` Q4 / `87 GiB` FP8 / `153 GiB` BF16).
3. **Check RAM & free disk first:** Use the cross-platform Python snippet in [`AGENTS.md`](AGENTS.md#step-0-define-paths--auto-select-the-safe-weight-tier-5-seconds) + `capsules eval --capsule ask-byteverity --rule preflight_hardware_check` before downloading weights.
4. **macOS specifics:** Apple's `/usr/bin/openssl` is LibreSSL (use `"$(brew --prefix openssl@3)/bin/openssl"` for Ed25519 `-rawin`); audit Apple Silicon binaries with `otool -L` rather than `--check-binary-avx2` (which fails closed on ARM64). On Apple Silicon `v2.1.0` uses auto-hybrid Metal+NEON by default (`--cpu-only` forces pure CPU; `--profile fast-m4` enables opt-in 2-tier Warm INT4 + cache-aware tail gate).
5. **Non-interactive CLI:** Always pass `--prompt "..." --json` to `bv-qwen4 chat` (omitting `--prompt` launches an interactive REPL). Read-only Connect 2.0 capsules are also exposed via `bv-qwen4 capsules mcp --capsule <name>`.
