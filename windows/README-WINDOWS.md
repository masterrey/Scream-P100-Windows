# Scream-P100 on Windows (unofficial port)

Port of `strata-split-2` to **Windows 10/11 + MSVC + CUDA**, run on 2x Tesla P100 (TCC mode) with **Qwen4-35B-A3B**.
Not endorsed by the upstream authors. MIT, same as upstream (see LICENSE / NOTICE.md).

## Measured (one machine, single runs)
2x P100 16 GB, PCIe x16, 31.8 GB RAM, Windows 10, UD-IQ4_XS, **256k context, pictures on, `FNX_P2P=1`**:

| | write | edit | read (prefill) |
|---|---|---|---|
| this port | 112 tok/s | 178 | 1910 |

* a 234,900-token prompt read in 132 s (1,779 tok/s), answered correctly
* UD-Q4_K_XL at 128k: 114.7 / 177 / 1797. The 256k needs IQ4_XS (VRAM), quality difference not measured.
* For scale, on the same box: Strata UD-Q4_K_XL 64.6 / 86 / 904, llama.cpp (MTP) 48 / 65 / 592.

## What changed
* `winposix/` - POSIX shim headers (mmap -> MapViewOfFile/VirtualAlloc, affinity, sched, resource, `__int128`, setenv, ...), force-included.
* 64-bit file sizes/offsets (`engine/src/win_fix64.h`: MSVC `stat`/`off_t`/`lseek` are 32-bit, a 24 GB GGUF looked truncated).
* `_aligned_free` for buffers from `_aligned_malloc` (plain `free` corrupts the heap).
* `engine/CMakeLists.txt`: CUDA build allowed on WIN32.
* **`FNX_P2P=1` (new, experimental):** the decode exchange buffers live in the reading card's VRAM and the other card stores into
  them through CUDA peer access (P100 in TCC mode supports it; verified with `cudaDeviceCanAccessPeer`). About +2-3 % writing here.
  Off by default; prompt-path rings still use host memory.

## Build
Requirements: VS Build Tools 2022 (MSVC 14.4x), CUDA 12.x (tested 12.9), CMake, Ninja, llama.cpp headers at the pinned commit
in `third_party/llama.cpp` (as upstream). Then:
```
set VCVARS=...\vcvars64.bat
set CUDA_PATH=...\CUDA\v12.9
windows\configure.bat
windows\build.bat
```
Copy `cudart64_12.dll`, `cublas64_12.dll`, `cublasLt64_12.dll` next to `strata-split-2.exe`.

## Run
Use Strata's `serve/server.py` (control >= 0.1.74.4; older ones reject the `qwen4` tokenizer) with `windows/profile-example.json`
(fill the `<...>` paths). Picture encoder: Strata's `strata-vision.exe`; `vision.cuda_device` 0 puts it on a small non-P100 card
so the P100s keep their VRAM.

## RAM notes (32 GB machine)
`FNX_ARENA=0`, `FNX_EXPERT_RAM_GIB=off`, `--conversation-cache-mib 256`, `FNX_CKPTS=1`, reduced `FNX_PF_*` staging. Free RAM stays under ~3 GB:
keep other heavy programs closed. The `FNX_ARENA=1` default wants ~40 GiB.

## Caveats
Single-machine results; quality of IQ4_XS vs Q4_K_XL not measured; Windows build not validated against upstream selftests.
