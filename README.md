# VoidExternalAndroid

**Author:** Arpan Parajuli ([@ArpanParajuli](https://github.com/ArpanParajuli))  
**Target Architecture:** Android `arm64-v8a` (Android 8.0+ / 4 KB & 16 KB page-size kernels)

I built **VoidExternalAndroid** (`void_daemon` / `sys_perf_d`) as an out-of-process Android native tool focused on **safe memory reading, clean process isolation, crash-safe teardown, and strong anti-tamper protection**. Instead of modifying app APKs or leaving traces inside a target process using heavy injection/debugging, everything runs from a separate privileged background daemon with strict safeguards at every layer.

---

## Why I Built This (In Simple Words)

Most Android external tools fail on newer phones or get flagged quickly for a few common reasons:
1. They use `ptrace`, which immediately marks `TracerPid != 0` inside the target app.
2. They blindly read memory without checking if a page is actually backed in RAM, which triggers guard/trap-page detectors.
3. They break on Play Store Split-APKs (`extractNativeLibs=false`) or Android 15+ 16 KB page devices because they assume fixed `4 KB` pages and `offset == 0` mappings.
4. They leak their file path, target PID, API URLs, or TLS details in `/proc/<pid>/cmdline`, or route traffic through system HTTP proxies.
5. They grab `/dev/input` exclusively (freezing user touches) or leave broken hooks behind if the daemon crashes.

I designed this architecture to solve all of those cleanly.

---

## System Architecture

```mermaid
flowchart LR
    Launcher["Launcher / start.sh (Root)"] -->|"Starts & cleans env"| Daemon["void_daemon (sys_perf_d)"]

    subgraph Core["Process & Signal Safety"]
        Daemon --> Hygiene["Unlink binary + wipe argv + PR_SET_DUMPABLE=0"]
        Hygiene --> Watchdog["Top-app & PID watchdog + Fault sigaction cleanup"]
    end

    subgraph Mem["Safe Memory Layer (reader.h)"]
        Pagemap["/proc/<pid>/pagemap (Fail-Closed Check)"] -->|"Only if page is in RAM"| RW["process_vm_readv / writev"]
        RW -->|"Fallback on EPERM/EACCES"| ProcMem["/proc/<pid>/mem (pread64 / pwrite64)"]
        Split["Split-APK + 16KB ELF Finder"] --> RW
    end

    subgraph Security["Auth, Network & Build Lock"]
        Dex["VoidNet.java via app_process (stdin only)"] -->|"Proxy.NO_PROXY + SPKI Pinning"| Verify["Ed25519 + SHA-512 OTP Unmask"]
        Verify --> Shares["Rolling Split-Share State + OLLVM"]
    end

    subgraph Display["Overlay & Touch (render.h / input.h)"]
        SF["SurfaceFlinger ANativeWindow (GLES 3.0/2.0)"]
        Touch["Passive /dev/input reader (no EVIOCGRAB)"] --> SF
    end

    Core --> Mem
    Core --> Security
    Core --> Display
```

---

## What Safeguards It Uses & What It Avoids

### 1. Memory Reading & Guard-Page Protection (`reader.h`)
- **Avoids `ptrace` attachment (`TracerPid` stays `0`):** The daemon never calls `PTRACE_ATTACH` or `PTRACE_SEIZE`, so the target process never sees an attached debugger.
- **Avoids trap/canary page faults (Fail-Closed `pagemap` guard):** Before reading or writing any address range, `page_present_range()` checks `/proc/<pid>/pagemap` bit `63` across **every** page in the range. Unbacked decoy/trap pages are skipped automatically (`0` read), and if `pagemap` itself cannot be opened, the daemon logs an error and **refuses to run blind** instead of risking a trap fault.
- **Handles SELinux / kernel `vm_readv` restrictions:** Uses `SYS_process_vm_readv` / `SYS_process_vm_writev` first (keeping zero idle `/proc/<pid>/mem` file descriptors open) and automatically falls back to `/proc/<pid>/mem` (`pread64` / one-shot `pwrite64`) on `ENOSYS`, `EPERM`, or `EACCES`.
- **Supports Split APKs & Android 15+ 16 KB pages:** Queries `sysconf(_SC_PAGESIZE)` at runtime (supporting both `4 KB` and `16 KB` kernels) and includes a two-pass ELF resolver (`libil2cpp.so` named maps + `.apk` ZIP-mapped `PT_LOAD` / `DT_SONAME` / `.dynstr` checks) without fixed `off == 0` or 32-line map limits.

### 2. Process Hygiene & Crash Protection (`main.cpp`, `dist/start.sh`)
- **Hides binary path & target PID:** On startup, the daemon unlinks its staged binary from disk (`unlink(argv[0])`), wipes `argv[1..argc-1]`, overwrites `argv[0]` with `sys_perf_d`, and renames the process via `prctl(PR_SET_NAME)`. `/proc/<pid>/cmdline` never leaks where it ran from or which PID it opened.
- **Blocks core dumps & memory dumps of the daemon itself:** Sets `PR_SET_DUMPABLE = 0` and `RLIMIT_CORE = {0, 0}`.
- **Crash-safe remote cleanup:** Installs `sigaction` handlers for `SIGSEGV`, `SIGABRT`, `SIGBUS`, `SIGILL`, and `SIGHUP` (guarded by `std::atomic_flag`) alongside `SIGTERM`/`SIGINT` so remote state/slots are restored cleanly before exiting if anything faults.
- **Auto background pause & stop:** Watches `/proc/<pid>/cgroup` (`top-app`) and `oom_score_adj` at 4 Hz—clearing the overlay when the target goes to background and exiting cleanly if the target closes.

### 3. Network Isolation, Crypto Binding & Anti-Tamper (`auth.h`, `auth_core.cpp`, `VoidNet.java`, `gen_seal_cfg.mjs`)
- **Blocks proxy/MITM interception & cmdline leaks:** Network calls run through an ephemeral DEX helper (`VoidNet.java`) via `/system/bin/app_process` (`0600` file, unlinked immediately after use). The URL and pins travel strictly through `stdin` (not `argv`), HTTP redirects and system proxies are blocked (`Proxy.NO_PROXY`), and certificates are checked against pinned **SHA-256 SPKI hashes**.
- **Ed25519 + one-time-pad session unmasking (`void-otp-v1`):** Even if someone patches a branch, server keys (`m1`/`m2`) are masked with SHA-512 (`nonce | sig | lease`) plus Ed25519 verification residue and compile-vs-runtime public key FNV-1a checksums (`fold_pub_ct` vs `fold_pub_rt`). Tampering silently corrupts the recovered state instead of allowing a bypass.
- **Rolling split-shares & tamper watchdog (`shield_tick()`):** Runtime keys never stay static in one variable—they stay split across two atomic shares (`a ^ b`) re-randomized continuously via `/dev/urandom`, while checking `/proc/self/status` (`TracerPid`) and `/proc/self/maps` (`frida`, `gum-js`, `xposed`, `lsposed`, `substrate`). Detection wipes shares and triggers `__builtin_trap()`.
- **Compile-time sealing (`gen_seal_cfg.mjs`) & OLLVM hardening (`build_ollvm.bat`):** Build constants are derived from `SERVER_ED25519_SEED.txt` via SHA-512 and `consteval` `splitmix64` mixing, strings use `oxorany` stack decryption + rotating XOR keys, and release binaries compile with `-fvisibility=hidden`, `-Wl,--strip-all`, 16 KB ELF alignment, and OLLVM (`-bcf -sub -sobf -split`).

### 4. Safe Display Overlay & Non-Blocking Touch (`render.h`, `input.h`)
- **Standalone SurfaceFlinger rendering:** Uses `ANativeWindowCreator` (`ANativeWindow`) with automatic OpenGL ES 3.0 -> 2.0 fallback for older GPUs and optional secure-surface privacy flags.
- **Passive touch observation (`no EVIOCGRAB`):** Reads `/dev/input/event*` passively using Linux Protocol B (`ABS_MT_SLOT`) and Protocol A fallback across all 4 display rotations (`ROTATION_0..270`), so real app/game touch input is never blocked or delayed.

---

## Key Benefits

| Area | Benefit |
|---|---|
| **Stealth** | Zero `ptrace` (`TracerPid=0`), fail-closed `pagemap` trap guard, wiped `cmdline`, unlinked binary, anti-dump flags |
| **Stability** | Crash `sigaction` cleanup restores remote state automatically; top-app watchdog prevents background artifacts |
| **Device Support** | Works across `4 KB` & `16 KB` kernels, Split-APKs, `noexec` mounts (`start.sh` dir probing), and ES 2.0/3.0 GPUs |
| **Anti-Crack Security** | No single-boolean auth bypass; SPKI-pinned `Proxy.NO_PROXY` transport, Ed25519 + OTP masking, split-shares, OLLVM |

---

## Project Files

- `main.cpp` — Daemon entry, process/cmdline hygiene, watchdogs, fault cleanup handlers
- `reader.h` — Fail-closed `pagemap`, `process_vm_readv`/`writev`, `/proc/<pid>/mem` fallback, Split-APK & 16 KB ELF resolver
- `auth.h`, `auth_core.cpp`, `java/VoidNet.java`, `java/VoidClip.java` — Cryptographic auth, SPKI pinning, split-share shield, UID-dropped clipboard helper
- `tools/gen_seal_cfg.mjs`, `auth_dex.bat`, `hook.bat` — Compile-time seed sealing and DEX/trampoline packaging
- `render.h`, `ANativeWindowCreator.h`, `input.h`, `gui.h`, `theme.h` — SurfaceFlinger EGL renderer and passive `evdev` input
- `jni/Android.mk`, `jni/Application.mk`, `build.bat`, `build_ollvm.bat` — NDK & OLLVM build scripts
- `dist/start.sh`, `dist/stop.sh` — Root staging, SELinux/directory fallback launcher, clean shutdown

---

## Build & Run

```bat
cd voidexternal
build_ollvm.bat
```

On a rooted device (`Magisk`, `KernelSU`, or `APatch`):

```sh
su -c "sh /sdcard/Download/voidextenral/start.sh"
su -c "sh /sdcard/Download/voidextenral/stop.sh"
```
