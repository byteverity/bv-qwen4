# ByteVerity Broader Public Evaluation Portfolio

Running unquantized 35B AI models on 16 GB CPUs is one public demonstration of ByteVerity's broader computational-reduction research: *how much of the memory, storage, and compute thrown at large workloads can be mathematically retired before execution?*

Across [`github.com/byteverity`](https://github.com/byteverity) and our benchmark portal ([`byteverity.github.io/byteverity-benchmarks`](https://byteverity.github.io/byteverity-benchmarks/)), we publish open-source MIT evaluation harnesses, frozen receipts, and Ed25519-signed Linux x86-64 binaries. Excluding datasets, indexes, and AI model weights, the five standalone evaluation archives total approximately **7.04 MB** (`VectorDB 161 KB`, `Optimal Transport 670 KB`, `Compression 956 KB`, `Stream-Search 956 KB`, `MDM Database 4.29 MB`).

| Domain | Public Release | Reported Achievement | Honest Qualification / Negative Control |
|---|---|---|---|
| **Analytical SQL** (`MDM v6.0`, `4.29 MB`) | [`byteverity/byteverity-mdm`](https://github.com/byteverity/byteverity-mdm) | 866M-row TPC-H-derived workload (`22/22` correct) under **4 GiB RAM**; ClickBench original integration merged (low-memory update open) | DuckDB is simpler and faster when datasets fit comfortably in generous RAM without tight memory limits or offline edge-to-HQ sync |
| **Vector Search** (`VectorDB v0.3`, `161 KB`) | [`byteverity/byteverity-benchmarks`](https://github.com/byteverity/byteverity-benchmarks) | 769K × 1,024-d vectors, **98.85% recall@10** under **512 MiB RAM** | Uses quantized vector indexes (zero-weight-quantization applies specifically to Qwen4 BF16, not VectorDB) |
| **Pattern Search** (`Stream-Search v2.0`, `956 KB`) | [`byteverity/byteverity-benchmarks`](https://github.com/byteverity/byteverity-benchmarks) | **5.8–9.64× faster than `ripgrep`** on repeated indexed repository searches; **189×** dynamic rule update vs. Vectorscan | `ripgrep` is faster on one-shot, unindexed cold directory scans |
| **Compression** (`fpzstd 2.0.0`, `956 KB`) | [`byteverity/byteverity-benchmarks`](https://github.com/byteverity/byteverity-benchmarks) | Up to **3.6×** faster decompression and **1.52×** faster compression vs. `zstd 1.6.0` (12-thread Silesia, RFC 8878 interoperable) | Measured on 12-thread Silesia corpus |
| **Optimal Transport** (`BDT-COT v5.0.1`, `670 KB`) | [`byteverity/byteverity-benchmarks`](https://github.com/byteverity/byteverity-benchmarks) | Trillion-pairing exact OT solved in **2.36 GiB RAM** with independently verifiable duality certificate | Specialized exact optimal-transport problem class |
| **GPU Kernel Math** (`DF-SKM v8.1`) | [`byteverity/byteverity-benchmarks`](https://github.com/byteverity/byteverity-benchmarks) | Kernel summation corresponding to a **4 TB dense matrix** executed inside **5.084 GB GPU memory** (A100-80GB) | Receipts-only benchmark release |
| **Deterministic Rules** (`Validity`) | [`byteverity/rulearena-evidence`](https://github.com/byteverity/rulearena-evidence) | **617 / 816 (75.6%)** zero-label RuleArena problems solved with frozen rescorable answers | Official upstream reference scorer scripts included |

You can also explore this entire portfolio offline inside `bv-qwen4` by querying the bundled `ask-byteverity` capsule (`./bv-qwen4 guide "Where do DuckDB and ripgrep outperform ByteVerity?"` or via `./bv-qwen4 web`).
