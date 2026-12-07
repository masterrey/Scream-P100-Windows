# Scream-P100 on Windows (unofficial port)

Port of `strata-split-2` (the Scream-P100 engine) to **Windows 10/11 + MSVC + CUDA**, run on 2x Tesla P100 (TCC mode)
with **Qwen4-35B-A3B**. Not endorsed by the upstream authors; MIT like upstream (see `LICENSE`, `NOTICE.md`).
Everything below was measured on **one machine, single runs**, so treat the numbers as indicative, not as a benchmark suite.

## Test machine
2x Tesla P100 16 GB (TCC, each on its own PCIe x16 link), GTX 1050 2 GB (display, WDDM), 31.8 GB RAM, Windows 10 22H2,
CUDA 12.9, MSVC 14.44. GPU order forced with `CUDA_DEVICE_ORDER=PCI_BUS_ID`.

## Results

How the numbers were taken (same script for every engine, temperature 0, reasoning off):
* **write**: three fresh 400-token answers (code, story, explanation); the mean of tok/s.
* **edit**: ~800 tokens, the model rewrites a 14-function Python file with one identifier renamed.
* **read**: a 10,321-token prompt, tok/s of prompt processing.

| Engine / model | context | write | edit | read |
|---|---|---|---|---|
| llama.cpp (master, `-sm layer`, MTP + ngram-mod), UD-Q4_K_M | 128k | 48.5 | 65.1 | ~592 |
| Strata UD-Q4_K_XL, 2 cards | 128k-256k | 64.6 | 86.1 | 904 |
| **This port**, UD-Q4_K_XL, host exchange | 128k | 112.7 | 171 | 1800 |
| **This port**, UD-Q4_K_XL, `FNX_P2P=1` | 128k | 114.7 | 177 | 1797 |
| **This port**, UD-IQ4_XS, `FNX_P2P=1`, pictures | **256k** | 112 | 178 | 1910 |

Long prompt (UD-IQ4_XS, 256k): a 234,900-token prompt was read in 132 s (1,779 tok/s) and the answer was right
(the number of the last of 7,800 numbered records). With UD-Q4_K_XL at 128k a 113,887-token prompt: 1,765 tok/s, also right.
Pictures: a test image with shapes and the text "GATO 42" was described and the text read back correctly.
Not measured: quality difference IQ4_XS vs Q4_K_XL, deep-conversation writing speed at 256k, several pictures in a row,
the upstream self-tests on Windows.

### What does not fit (VRAM)
* 256k with UD-Q4_K_XL: needs 2,995 MiB on card 0 with 1,939 MiB free (`cudaMalloc ... out of memory`).
* 160k with UD-Q4_K_XL: `instantiate: out of memory` while preparing the graphs. 128k leaves ~300 MiB per card.
* Cost of context is about 11.7 MiB per 1k tokens per card (int8 K/V). The smaller **UD-IQ4_XS** leaves ~700 MiB at 256k.

## What changed from upstream
* `winposix/` - POSIX shim headers, force-included by `windows/configure.bat`: `mmap` (anonymous -> `VirtualAlloc`, file ->
  `CreateFileMapping`/`MapViewOfFile`), `madvise` no-op, `sched_setaffinity` -> `SetThreadAffinityMask`, `getrusage`, `setenv`,
  `syscall` (returns ENOSYS), `mincore`, `posix_memalign`/`aligned_alloc` -> `_aligned_malloc`, `__int128` emulation (`win_u128.h`),
  `__builtin_*_overflow`. `win_compat2.h` holds shims only some files need, so editing it does not recompile every kernel.
* `engine/src/win_fix64.h`, included by `gguf.cpp` and `model.cpp`: 64-bit `stat`/`fstat`/`lseek`/`off_t`.
* `gguf.cpp`, `engine_common.cu`: buffers from `posix_memalign`/`aligned_alloc` are released with `_aligned_free`.
* `cpu_experts.cpp`: `u128` via `win_u128.h` on MSVC.
* `engine/CMakeLists.txt`: the CUDA split engine is allowed on Windows.
* `engine_parts.hpp`, `engine.cu`: the optional `FNX_P2P` path (below).

### `FNX_P2P=1` (new, experimental)
Upstream's HOSTRING build never enables peer access. On this machine the two P100s (TCC) report `cudaDeviceCanAccessPeer` = 1
and enabling it works (~10 GB/s `cudaMemcpyPeer`, one 128 MB test). With `FNX_P2P=1` the **decode** exchange buffers
(`ring.in`, `ring.ag`, `att_ring.in`, latent buffers) live in the *reading* card's VRAM and the other card stores into them.
Gain here: about +2-3 % writing/editing; the prompt path still uses its own host rings, so reading is unchanged.
Off by default. If the pair cannot do peer access the engine stops with a clear message (unset `FNX_P2P` to use host memory).

## Bugs hit while porting (in case you see the same)
| Symptom | Cause | Fix |
|---|---|---|
| `sfnx: failed: gguf: truncated header` on a 24 GB GGUF | MSVC `struct stat`/`off_t` are 32-bit | `win_fix64.h` |
| engine dies after "weights placed", exit code `0xC0000374` | heap corruption: `free()` on `_aligned_malloc` memory | `_aligned_free` |
| `OUT`/`IN` enum clash | `windows.h` macros | `#undef` in `win_compat2.h` |
| MSVC lambda capture of a local `constexpr` | MSVC rule | `static constexpr` |
| server refuses the model: tokenizer rule `qwen4` unknown | older Strata `server.py` | use control >= 0.1.74.4 |
| `--vram-elastic ... needs FNX_ARENA=1` | elastic pictures need the arena | put the picture encoder on another card (below) |

## Build
Requirements: VS Build Tools 2022 (MSVC 14.4x), CUDA 12.x (tested 12.9), CMake, Ninja, and llama.cpp headers at the pinned commit in
`third_party/llama.cpp` (as upstream; headers are enough).
```
set VCVARS=C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat
set CUDA_PATH=C:\Program Files\NVIDIA GPU Computing Toolkit\CUDA\v12.9
windows\configure.bat
windows\build.bat
```
Copy `cudart64_12.dll`, `cublas64_12.dll`, `cublasLt64_12.dll` from `%CUDA_PATH%\bin` next to `strata-split-2.exe`.
First full build is slow (many kernels, about 20+ minutes); later changes recompile only the touched files.
**Do not build while the engine is running**: the linker cannot overwrite the running `.exe`, and a running engine holds the cards.
If you edit `winposix/win_compat.h` everything recompiles; put new shims in `win_compat2.h` and include it only where needed.

## Run
Use Strata's `serve/server.py` (control >= 0.1.74.4) with `windows/profile-example.json` (fill the `<...>` paths):
```
python -I server.py --engine strata --config profile.json --port 8080 --host 0.0.0.0 --no-api-key
```
Models: unsloth `Qwen4-35B-A3B-GGUF`, `UD-IQ4_XS` (19.1 + 10.7 GB) or `UD-Q4_K_XL` (23.0 + 10.7 GB), plus `mmproj-BF16.gguf`.
The second file (the lookup table) is byte-identical between the two quants (same SHA-256), so you can reuse it with a hard link.
Tokenizer folder: from the Strata pack of the model. Loading takes ~110 s.

### Pictures
Strata's `strata-vision.exe` with `vision.gpu = true` and `vision.cuda_device` set to a **non-P100 card** (here the GTX 1050;
it took ~1.4 GB of its 2 GB). On the P100s there is no VRAM left for the encoder at 128k+, and the encoder on the CPU needed
more RAM than this machine has.

## RAM (32 GB machine)
Upstream's default wants ~40 GiB. This profile uses: `FNX_ARENA=0`, `FNX_EXPERT_RAM_GIB=off`, `--conversation-cache-mib 256`,
`FNX_CKPTS=1`, smaller `FNX_PF_STAGE_MIB`/`FNX_PF_TAIL_MIB`/`FNX_PF_STAGE_USED`. The engine's private memory is ~19 GB; free RAM
swung between ~0.7 and ~5 GB depending on the file cache, so keep other heavy programs closed. During loading, abort if free RAM goes
under ~300 MB; I used a watcher for the first runs.

## Caveats
Single machine, single runs; IQ4_XS vs Q4_K_XL quality not measured; the port is not validated against upstream's selftests;
Windows only tested with TCC P100s on PCIe x16; the P2P gain is small and not tested on other boards.
Corrections and results from other machines are welcome.
