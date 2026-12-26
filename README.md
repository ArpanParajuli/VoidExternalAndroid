# VoidExternalAndroid — Architecture & Safeguard Documentation

`voidexternal` builds `void_daemon` (`sys_perf_d`), a standalone `arm64-v8a` Android PIE native daemon for out-of-process memory inspection, standalone SurfaceFlinger EGL rendering, passive `evdev` input observation, and cryptographically bound session authorization.

This document describes the system architecture, runtime isolation model, cryptographic controls, and build-time hardening safeguards.

---

## System Architecture

```mermaid
flowchart TB
    Start["start.sh / Launcher (UID 0)"] -->|"SELinux permissive / exec dir probe"| Daemon["void_daemon (sys_perf_d, PIE arm64)"]

    subgraph Startup["Startup & Process Hygiene (main.cpp)"]
        Daemon --> Scrub["unlink(argv[0]) + scrub argv[0..N] + PR_SET_NAME"]
        Scrub --> Dump["PR_SET_DUMPABLE=0 + RLIMIT_CORE=0"]
        Dump --> Signals["SIGTERM/SIGINT + Fault sigaction (SIGSEGV/SIGABRT/SIGBUS/SIGILL/SIGHUP)"]
    end

    subgraph Memory["Out-of-Process Memory Subsystem (reader.h)"]
        Pagemap["/proc/<pid>/pagemap (fail-closed range check)"] -->|"bit 63 == 1 across all OS pages"| SyscallRW["SYS_process_vm_readv / SYS_process_vm_writev"]
        SyscallRW -->|"ENOSYS / EPERM / EACCES fallback"| ProcMem["/proc/<pid>/mem (pread64 / one-shot O_RDWR pwrite64)"]
        ElfRes["Two-Pass ELF Resolver (Split-APK + DT_SONAME + sysconf page size)"] --> SyscallRW
    end

    subgraph Auth["Cryptographic Auth & Anti-Tamper (auth.h / auth_core.cpp)"]
        Shield["shield_tick(): TracerPid + /proc/self/maps scan + pubkey FNV-1a check"] -->|"passes"| Shares["Rolling Split-Share State (esp_a/b, aim_a/b, share_seq)"]
        VoidNet["app_process + VoidNet.java (stdin wire, Proxy.NO_PROXY, SPKI SHA-256)"] -->|"Ed25519 + void-otp-v1 SHA-512"| Shares
        SeedGen["gen_seal_cfg.mjs (SERVER_ED25519_SEED)"] -->|"compile-time consteval splitmix64 masks"| Shares
    end

    subgraph UI["Display & Passive Input (render.h / ANativeWindowCreator.h / input.h)"]
        Layer["SurfaceFlinger Layer (ANativeWindow)"] --> EGL["EGL + OpenGL ES 3.0 (GLES 2.0 fallback)"]
        Evdev["/dev/input/event* passive reader (no EVIOCGRAB)"] -->|"Protocol B/A + ROTATION_0..270"| EGL
    end

    Startup --> Memory
    Startup --> Auth
    Startup --> UI
```

---

## Repository Layout

| Component | Responsibility |
|---|---|
| `main.cpp` | Entry point, process hygiene, foreground/liveness watchdogs, fault-signal cleanup, worker orchestration |
| `reader.h` | Fail-closed `pagemap` guard, `process_vm_readv`/`writev` + `/proc/<pid>/mem` fallback, Split-APK & 16 KB page ELF base resolver |
| `hook.h` / `hook.S` / `hook_blob.h` | Out-of-process slot dispatch lifecycle, `rwxp` scratch allocation, atomic clean restore on shutdown or fault signal |
| `auth.h` / `auth_core.cpp` | Ed25519 lease verification, OTP mask unsealing, rolling XOR split-shares, `TracerPid` & `/proc/self/maps` anti-tamper |
| `tools/gen_seal_cfg.mjs` | Build-time generator deriving `VOID_COMPILE_ESP` / `VOID_COMPILE_AIM` from `SERVER_ED25519_SEED.txt` via SHA-512 |
| `java/VoidNet.java` / `java/VoidClip.java` | Platform-TLS HTTPS client (`Proxy.NO_PROXY` + SPKI pinning) and UID-dropped clipboard reader compiled to XOR-packed DEX |
| `auth_dex.bat` / `voidnet_dex.h` | Compiles Java helpers with `javac`/`d8` and embeds XOR-encoded bytecode (`kNetDex`) |
| `render.h` / `ANativeWindowCreator.h` | Standalone SurfaceFlinger `ANativeWindow` creation, EGL context negotiation (ES 3.0 -> ES 2.0), secure-layer toggle |
| `input.h` | Passive `evdev` multi-touch observer (`Protocol B` + `Protocol A` fallback) with display-rotation transforms |
| `gui.h` / `theme.h` / `esp.h` | ImGui presentation layer, theme styling, and coordinate math workers |
| `jni/Android.mk` / `jni/Application.mk` | NDK build definitions (`arm64-v8a`, `android-26`, static STL, PIE, OLLVM flags, 16 KB ELF alignment) |
| `build.bat` / `build_ollvm.bat` | Standard NDK release script and OLLVM obfuscated build script |
| `dist/start.sh` / `dist/stop.sh` | Target staging script (`noexec` directory probing, clean termination, log inspection) |

---

## Memory Access & Compatibility Safeguards (`reader.h`)

1. **Zero `ptrace` Attachment:** All remote reads and writes avoid `PTRACE_ATTACH` and `PTRACE_SEIZE`, keeping target `TracerPid` untouched at `0`.
2. **Fail-Closed `/proc/<pid>/pagemap` Guard:**
   - `Target::open()` opens `/proc/<pid>/pagemap` once (`O_RDONLY | O_CLOEXEC`). If `open` fails, it emits `RD_ERR` (`PerfMem`, active even under `VOID_RELEASE=1`) and fails closed (`return false`) so no unguarded reads occur.
   - `page_present_range(addr, len)` verifies bit `63` (`PAGE_PRESENT`) across every OS page spanning `[addr, addr + len)` before `vm_read()` or `vm_write()` touches target memory. Unbacked pages, overflow ranges, and `pread64` failures return `0`/`false`, avoiding accidental page faults on unbacked trap/canary mappings.
3. **Runtime Page-Size Awareness:** `page_size()` queries `sysconf(_SC_PAGESIZE)` once (falling back to `0x1000` only if invalid) so both `pagemap` slot indexing and ELF segment alignment stay accurate on `4 KB` and Android 15+ `16 KB` page-size kernels.
4. **Resilient Remote I/O with Strict Fallback Scope:**
   - Reads try `SYS_process_vm_readv` first (holding zero open `/proc/<pid>/mem` file descriptors between frames) and fall back to short-lived `ensure_mem()` -> `pread64()` -> `drop_mem()` on `ENOSYS`, `EPERM`, or `EACCES`.
   - Writes check `page_present_range()`, try `SYS_process_vm_writev` first, and fall back to a one-shot `open("/proc/<pid>/mem", O_RDWR | O_CLOEXEC)` -> `pwrite64()` -> `close()` only when rejected by `ENOSYS`, `EPERM`, or `EACCES`.
5. **Two-Pass Split-APK ELF Base Resolution (`module_base`):**
   - **Pass 1 (Named Mappings):** Loads all `/proc/<pid>/maps` entries matching the module name dynamically (`std::vector<MapEnt>`, removing any 32-entry limit and allowing `off != 0`) and verifies `PT_LOAD` `PF_X` layout against executable `r-x` segments.
   - **Pass 2 (Split-APK / ZIP Fallback):** Scans readable `.apk` mappings when `extractNativeLibs=false` omits standalone `.so` names, validating `PT_LOAD` + `PF_X` plus `DT_DYNAMIC` (`DT_SONAME` match and `.dynstr` symbol verification). Supports `ET_DYN` `EM_AARCH64` headers even when ELF magic bytes `0..3` are zeroed.

---

## Process Hygiene & Fault Safety (`main.cpp`, `dist/start.sh`)

1. **Binary & Argument Scrubbing:** Right after capturing the target PID, `main.cpp` calls `unlink(argv[0])`, zeroes `argv[1..argc-1]`, overwrites `argv[0]` with `sys_perf_d`, and sets `prctl(PR_SET_NAME, "sys_perf_d")`. Neither `/proc/<pid>/cmdline` nor the staging path exposes the executable path or target PID while running.
2. **Core-Dump & Attach Suppression:** Calls `prctl(PR_SET_DUMPABLE, 0)` and sets `RLIMIT_CORE` to `{0, 0}` at startup.
3. **Foreground & Liveness Watchdog:** Polls target `/proc/<pid>/cmdline` plus `/proc/<pid>/cgroup` (`top-app`) and `oom_score_adj` at 4 Hz. When the target exits, the daemon shuts down cleanly; when backgrounded, the overlay clears to transparent and pauses worker activity.
4. **Crash-Safe Cleanup Signals:** Besides `SIGTERM` and `SIGINT`, `main.cpp` installs a `sigaction` handler across `SIGSEGV`, `SIGABRT`, `SIGBUS`, `SIGILL`, and `SIGHUP` guarded by `std::atomic_flag g_faulting` so remote hook slots and file descriptors are restored cleanly via `_exit(128 + sig)` instead of leaving dangling pointers or looping on secondary faults.
5. **Resilient Staging (`dist/start.sh`):** Unsets foreign `LD_PRELOAD`/`LD_LIBRARY_PATH`/`LD_DEBUG` variables, attempts `setenforce 0 2>/dev/null || true` after confirming `uid=0`, probes writable executable directories (`/data/local/tmp`, `/data/local`, `/dev`, `/data/adb`, `/data/misc`) to survive `noexec` mounts, launches detached (`setsid` / `HUP` trap), and cleans up temporary files after execution.

---

## Cryptographic Auth, Network Isolation & Anti-Tamper (`auth.h`, `auth_core.cpp`, `VoidNet.java`)

1. **Zero-Cmdline Stdin HTTPS Transport (`VoidNet.java`):**
   - Network helpers are compiled into DEX and stored XOR-encoded (`0x5A ^ (i & 0xFF)`) in `voidnet_dex.h`. At runtime `auth.h` unpacks the DEX into a `0600` file, executes it through `/system/bin/app_process` (fallback `dalvikvm`), and unlinks the file immediately after `waitpid` (with a `SIGKILL` timeout).
   - `auth_core.cpp` passes `<https url>\n<spki pins>\n<json body>` over `stdin` instead of command-line arguments so endpoints and pins never leak via `/proc/<pid>/cmdline`.
   - `VoidNet.java` forces `Proxy.NO_PROXY`, disables HTTP redirects, enforces strict HTTPS, and computes SHA-256 over server chain SPKI public keys—returning exit code `3` and aborting if no pin matches.
2. **Privately Dropped Clipboard Helper (`VoidClip.java`):** Forks and drops privileges (`setgroups`, `setgid`, `setuid` to the target app UID/GID) before reading clipboard contents over `app_process`, keeping root isolated from Binder service calls.
3. **Ed25519 Signature & One-Time-Pad Masking:**
   - Responses are verified locally in C++ against the pinned Ed25519 server public key (`vcrypto`).
   - Session unlock material (`m1`, `m2`) is masked server-side and recovered through `void-otp-v1` (SHA-512 over challenge nonce, base64url signature, lease payload) XORed with curve verification residue (`d0`/`d1`) and compile-vs-runtime public key FNV-1a checksum diffs (`fold_pub_ct` vs `fold_pub_rt`). Tampering with the embedded public key or skipping curve checks silently corrupts the recovered runtime keys rather than relying on a single boolean branch.
4. **Compile-Time Secret & Constant Sealing (`gen_seal_cfg.mjs`):**
   - `gen_seal_cfg.mjs` derives 64-bit build constants (`VOID_COMPILE_ESP`, `VOID_COMPILE_AIM`) from `SERVER_ED25519_SEED.txt`. Headers mask constants at compile time via `consteval` `splitmix64` transforms keyed per symbol ID.
   - URLs/endpoints (`api_base()`) use position-dependent XOR with `0x9d` stride and rotating 16-byte key schedule, paired with `oxorany` stack decryption for sensitive paths and `/proc` strings.
5. **Continuous Integrity Tick & Split-Share Rotation (`shield_tick()`):**
   - Inspects `/proc/self/status` (`TracerPid != 0`) and `/proc/self/maps` (`frida`, `gum-js`, `xposed`, `lsposed`, `substrate`), and verifies `fold_pub_rt == fold_pub_ct`.
   - Rotates active runtime keys across two split-shares (`esp_a ^ esp_b`, `aim_a ^ aim_b`) using `/dev/urandom` (`rand_u64()`) and sequence fencing (`share_seq`). On tamper detection, shares are overwritten with random noise, auth state clears, and `__builtin_trap()` halts execution.

---

## Display Compositing & Passive Input (`render.h`, `input.h`)

1. **Standalone Layer Rendering:** Uses `Bzi-Han/AndroidSurfaceImgui` (`ANativeWindowCreator`) to create a standalone SurfaceFlinger window (`"SurfaceOverlay"`), applies `EGL_NATIVE_VISUAL_ID` geometry, toggles secure display flags (`vgui::setSecure`) when streamer privacy mode is enabled, and negotiates OpenGL ES 3.0 with automatic ES 2.0 fallback.
2. **Non-Blocking Evdev Touch Observer (`input.h`):** Never calls `EVIOCGRAB`, so Android's `InputReader` and underlying apps receive uninterrupted touch events. Tracks Linux multi-touch Protocol B (`ABS_MT_SLOT` + `ABS_MT_TRACKING_ID`) with Protocol A fallback, dynamically rescans `/dev/input/event*` every 500 ms for hot-plugged touch devices, and maps raw portrait panel coordinates across `ROTATION_0`, `ROTATION_90`, `ROTATION_180`, and `ROTATION_270`.

---

## Build & Toolchain Hardening (`jni/Android.mk`, `jni/Application.mk`)

1. **ELF & ABI Targets:** Targets `arm64-v8a` (`APP_PLATFORM := android-26`, `APP_STL := c++_static`), PIE (`-fPIE -pie`), `-fvisibility=hidden`, `-fno-strict-aliasing`, and `-Wl,-z,max-page-size=16384 -Wl,-z,common-page-size=4096` for Android 15+ 16 KB segment congruence alongside legacy `GNU_RELRO` compatibility.
2. **Release & OLLVM Profiles:**
   - Standard build (`build.bat`): NDK build generating `hook_blob.h` (`hook.bat`), `voidnet_dex.h` (`auth_dex.bat`), and `seal_cfg.mk` (`gen_seal_cfg.mjs`). Output: `libs\arm64-v8a\void_daemon`.
   - Hardened OLLVM release (`build_ollvm.bat`): Compiles with `-DVOID_RELEASE=1`, `-Wl,--strip-all`, bogus control flow, instruction substitution, string encryption, and basic-block splitting (`-mllvm -bcf -mllvm -sub -mllvm -sobf -mllvm -split`). Output: `out-ollvm\libs\arm64-v8a\void_daemon` (copied to `libs\arm64-v8a\void_daemon`).

---

## Build & Lifecycle Commands

Prerequisites: Android NDK (or OLLVM NDK via `OLLVM_NDK`), JDK + Android SDK `d8`, and Node.js (`SERVER_ED25519_SEED.txt` present).

```bat
cd voidexternal
build_ollvm.bat
```

On a rooted target device (`Magisk`, `KernelSU`, or `APatch`):

```sh
su -c "sh /sdcard/Download/voidextenral/start.sh"
su -c "sh /sdcard/Download/voidextenral/stop.sh"
```
