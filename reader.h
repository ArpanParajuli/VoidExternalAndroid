#pragma once
// reader.h — read-only remote memory for the external daemon.
//
//   process_vm_readv  first
//   pread64(/proc/pid/mem)  fallback
//   /proc/pid/pagemap  present-bit guard  (defeats the GGP trap page)
//
// Every read is a one-shot open/read/close on /proc/pid/mem; the pagemap fd is
// opened once (it is metadata, not the game's memory, and re-opening it per read
// would cost ~10k opens/sec). No process_vm_writev anywhere. Nothing sets TracerPid.

#include <cstdint>
#include <cinttypes>
#include <cerrno>
#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <vector>
#include <algorithm>
#include <unistd.h>
#include <fcntl.h>
#include <sys/uio.h>
#include <sys/syscall.h>
#include <sys/stat.h>
#include <android/log.h>

#ifdef VOID_RELEASE
#define RD_LOG(...) ((void)0)
#else
#define RD_LOG(...) __android_log_print(ANDROID_LOG_INFO, "PerfMem", __VA_ARGS__)
#endif
#define RD_ERR(...) __android_log_print(ANDROID_LOG_ERROR, "PerfMem", __VA_ARGS__)

namespace ext {

inline size_t page_size() {
    static const size_t ps = []() -> size_t {
        const long v = sysconf(_SC_PAGESIZE);
        return (v > 0 && (v & (v - 1)) == 0) ? (size_t)v : 0x1000u;
    }();
    return ps;
}

// --------------------------------------------------------------- target handle
struct Target {
    pid_t pid = 0;
    int   mem_fd = -1;      // /proc/pid/mem, opened on demand
    int   pagemap_fd = -1;  // /proc/pid/pagemap, opened once

    bool open(pid_t p) {
        pid = p;
        if (p <= 0) return false;
        char path[64];
        snprintf(path, sizeof(path), "/proc/%d/pagemap", p);
        pagemap_fd = ::open(path, O_RDONLY | O_CLOEXEC);
        if (pagemap_fd < 0) {
            RD_ERR("pagemap unavailable for pid=%d (%s); failing closed", (int)p, strerror(errno));
            return false;
        }
        return true;
    }

    void close_all() {
        if (mem_fd >= 0) { ::close(mem_fd); mem_fd = -1; }
        if (pagemap_fd >= 0) { ::close(pagemap_fd); pagemap_fd = -1; }
    }

    // Open /proc/pid/mem on demand and keep it for this read burst only.
    bool ensure_mem() {
        if (mem_fd >= 0) return true;
        char path[64];
        snprintf(path, sizeof(path), "/proc/%d/mem", pid);
        mem_fd = ::open(path, O_RDONLY | O_CLOEXEC);
        return mem_fd >= 0;
    }
    void drop_mem() { if (mem_fd >= 0) { ::close(mem_fd); mem_fd = -1; } }

    // Present bit (63) of every page backing [addr, addr + len). A planted trap
    // page is mapped but never faulted, so it reads present==0 and the caller
    // skips it instead of faulting it in and tripping GGP. Fails closed when
    // pagemap is unavailable or a pagemap pread64 fails.
    bool page_present_range(uintptr_t addr, size_t len) {
        if (pagemap_fd < 0 || len == 0) return false;
        const uintptr_t ps = page_size();
        const uintptr_t pm = ps - 1;
        const uintptr_t start_page = addr & ~pm;
        const uintptr_t end_addr = addr + (len - 1);
        if (end_addr < addr) return false;
        const uintptr_t end_page = end_addr & ~pm;
        for (uintptr_t p = start_page; ; p += ps) {
            uint64_t entry = 0;
            const off_t off = (off_t)((p / ps) * sizeof(entry));
            if (pread64(pagemap_fd, &entry, sizeof(entry), off) != (ssize_t)sizeof(entry))
                return false;
            if (((entry >> 63) & 1ULL) == 0)
                return false;
            if (p == end_page) break;
        }
        return true;
    }

    bool page_present(uintptr_t addr) {
        return page_present_range(addr, 1);
    }
};

// --------------------------------------------------------------- primitive read
// Single contiguous read: SYS_process_vm_readv first (zero open /proc/pid/mem
// fd), with one-shot pread64 fallback when the kernel rejects vm_readv.
inline ssize_t vm_read(Target& t, uintptr_t addr, void* buf, size_t len) {
    if (!addr || !buf || !len) return -1;
    if (!t.page_present_range(addr, len)) return 0; // canary / unbacked / fail-closed -> skip
    struct iovec local { buf, len };
    struct iovec remote { reinterpret_cast<void*>(addr), len };
    const ssize_t vn = syscall(SYS_process_vm_readv, t.pid, &local, 1, &remote, 1, 0);
    if (vn >= 0) return vn;
    if (errno != ENOSYS && errno != EPERM && errno != EACCES) return -1;
    if (!t.ensure_mem()) return -1;
    const ssize_t n = pread64(t.mem_fd, buf, len, (off_t)addr);
    t.drop_mem();
    return n;
}

// Remote write via process_vm_writev, with one-shot /proc/pid/mem pwrite64
// fallback when SELinux/kernel blocks vm_writev (after page_present_range guard).
inline ssize_t vm_write(Target& t, uintptr_t addr, const void* buf, size_t len) {
    if (!addr || !buf || !len) return -1;
    if (!t.page_present_range(addr, len)) return 0;
    struct iovec local { const_cast<void*>(buf), len };
    struct iovec remote { reinterpret_cast<void*>(addr), len };
    const ssize_t wn = syscall(SYS_process_vm_writev, t.pid, &local, 1, &remote, 1, 0);
    if (wn >= 0) return wn;
    if (errno != ENOSYS && errno != EPERM && errno != EACCES) return -1;
    char path[64];
    snprintf(path, sizeof(path), "/proc/%d/mem", t.pid);
    const int fd = ::open(path, O_RDWR | O_CLOEXEC);
    if (fd < 0) return -1;
    const ssize_t n = pwrite64(fd, buf, len, (off_t)addr);
    ::close(fd);
    return n;
}

// Read a pointer-sized value through the guard. Returns true when read and the
// value is non-null and within a sane user range (top byte must be 0 on arm64).
inline bool rd_u64(Target& t, uintptr_t addr, uint64_t& out) {
    uint64_t v = 0;
    if (vm_read(t, addr, &v, 8) != 8) return false;
    if ((v >> 56) != 0) return false;                  // kernel / tag bits -> invalid
    out = v;
    return true;
}

inline bool rd_u32(Target& t, uintptr_t addr, uint32_t& out) {
    uint32_t v = 0;
    if (vm_read(t, addr, &v, 4) != 4) return false;
    out = v;
    return true;
}

inline bool rd_u8(Target& t, uintptr_t addr, uint8_t& out) {
    uint8_t v = 0;
    if (vm_read(t, addr, &v, 1) != 1) return false;
    out = v;
    return true;
}

// Pointer helper: returns 0 on any invalid/unbacked read.
inline uintptr_t ptr(Target& t, uintptr_t addr) {
    uint64_t v = 0;
    if (!rd_u64(t, addr, v)) return 0;
    return (uintptr_t)v;
}

inline bool valid_ptr(uintptr_t p) { return p != 0 && p >= 0x1000; }

// Read a System.String into an ASCII buffer (il2cpp layout: len @ +0x10, UTF-16
// chars @ +0x14). One converged-ish read for the char block instead of 2 bytes at
// a time; non-ASCII code units become '?'.
inline bool read_string(Target& t, uintptr_t so, char* out, size_t cap) {
    out[0] = 0;
    if (!valid_ptr(so)) return false;
    uint32_t len = 0;
    if (!rd_u32(t, so + 0x10, len)) return false;
    if (len == 0 || len > 4096) return false;
    uint32_t n = len;
    if (n > cap - 1) n = (uint32_t)(cap - 1);
    if (n > 160) n = 160;
    uint16_t wbuf[160];
    if (vm_read(t, so + 0x14, wbuf, n * 2) != (ssize_t)(n * 2)) return false;
    for (uint32_t i = 0; i < n; ++i) {
        const uint16_t u = wbuf[i];
        out[i] = (u >= 0x20 && u < 0x7f) ? (char)u : '?';
    }
    out[n] = 0;
    return n > 0;
}

// --------------------------------------------------------------- module base
// Hybrid Split-APK + 16KB-page ELF resolver (KittyMemoryEx ElfScanner style,
// gated entirely through vm_read + page_present_range):
//   Pass 1: named /proc/<pid>/maps match (no 32-entry cap, no off == 0 filter)
//   Pass 2: .apk / ZIP-mapped ELF fallback matching PT_LOAD PF_X + DT_SONAME
struct MapEnt {
    uintptr_t start = 0, end = 0;
    uint64_t  off = 0;
    char      perms[8] = {0};
};

inline std::vector<MapEnt> load_module_maps(pid_t pid, const char* substr) {
    std::vector<MapEnt> out;
    char path[64];
    snprintf(path, sizeof(path), "/proc/%d/maps", pid);
    FILE* f = fopen(path, "re");
    if (!f) return out;
    char line[512];
    while (fgets(line, sizeof(line), f)) {
        uintptr_t s = 0, e = 0;
        char perms[8] = {0}, off[32] = {0}, dev[16] = {0};
        unsigned long inode = 0;
        char mapname[256] = {0};
        const int fields = sscanf(line, "%" SCNxPTR "-%" SCNxPTR " %7s %31s %15s %lu %255s",
                                  &s, &e, perms, off, dev, &inode, mapname);
        if (fields < 7) continue;
        if (!strstr(mapname, substr)) continue;
        MapEnt ent;
        ent.start = s;
        ent.end = e;
        ent.off = strtoull(off, nullptr, 16);
        memcpy(ent.perms, perms, sizeof(ent.perms));
        out.push_back(ent);
    }
    fclose(f);
    return out;
}

// Does an executable mapping of the candidate set cover `addr`?
inline bool has_exec_map(const std::vector<MapEnt>& maps, uintptr_t addr) {
    for (const auto& m : maps) {
        if (m.perms[2] == 'x' && addr >= m.start && addr < m.end) return true;
    }
    return false;
}

inline bool dynstr_has_symbol(Target& t, uintptr_t strtab, uint64_t strsz, const char* sym) {
    if (!strtab || !strsz || !sym) return false;
    const size_t sym_len = strlen(sym);
    if (sym_len == 0 || sym_len >= 128) return false;
    const size_t limit = (size_t)std::min<uint64_t>(strsz, 65536ULL);
    uint8_t buf[1024 + 128];
    size_t carry = 0;
    for (size_t pos = 0; pos < limit; ) {
        const size_t chunk = std::min<size_t>(1024, limit - pos);
        if (vm_read(t, strtab + pos, buf + carry, chunk) != (ssize_t)chunk) break;
        const size_t total = carry + chunk;
        for (size_t i = 0; i + sym_len + 1 <= total; ++i) {
            if ((i == 0 || buf[i - 1] == 0) &&
                memcmp(buf + i, sym, sym_len) == 0 &&
                buf[i + sym_len] == 0) {
                return true;
            }
        }
        carry = (total > sym_len + 1) ? (sym_len + 1) : total;
        memmove(buf, buf + (total - carry), carry);
        pos += chunk;
    }
    return false;
}

inline uintptr_t verify_elf_candidate(Target& t, const std::vector<MapEnt>& maps,
                                    uintptr_t cand, const char* name, bool require_soname) {
    uint8_t eh[64];
    if (vm_read(t, cand, eh, sizeof(eh)) != (ssize_t)sizeof(eh)) return 0;

    const bool magic_ok = (eh[0] == 0x7F && eh[1] == 'E' && eh[2] == 'L' && eh[3] == 'F' && eh[4] == 2);
    uint16_t e_type = 0, e_machine = 0, ehsize = 0, phentsize = 0, phnum = 0;
    uint32_t e_version = 0;
    uint64_t phoff = 0;
    memcpy(&e_type, eh + 0x10, 2);
    memcpy(&e_machine, eh + 0x12, 2);
    memcpy(&e_version, eh + 0x14, 4);
    memcpy(&phoff, eh + 0x20, 8);
    memcpy(&ehsize, eh + 0x34, 2);
    memcpy(&phentsize, eh + 0x36, 2);
    memcpy(&phnum, eh + 0x38, 2);

    const bool wiped_aarch64_dyn = (!magic_ok && eh[0] == 0 && eh[1] == 0 && eh[2] == 0 && eh[3] == 0 &&
                                    e_type == 3 && e_machine == 183 && e_version == 1 &&
                                    ehsize == 64 && phoff == 64);
    if (!magic_ok && !wiped_aarch64_dyn) return 0;
    if (phentsize != 56 || phnum == 0 || phnum > 64 || phoff < 64) return 0;

    uint8_t phbuf[64 * 56];
    const size_t ph_bytes = (size_t)phnum * 56u;
    if (vm_read(t, cand + phoff, phbuf, ph_bytes) != (ssize_t)ph_bytes) return 0;

    const uintptr_t pm = page_size() - 1;
    bool has_first_load = false;
    uint64_t first_load_vaddr = 0;
    bool has_exec = false;
    bool has_dyn = false;
    uint64_t dyn_vaddr = 0;
    uint64_t dyn_memsz = 0;

    for (uint16_t k = 0; k < phnum; ++k) {
        const uint8_t* ph = phbuf + (size_t)k * 56u;
        uint32_t type = 0, flags = 0;
        uint64_t vaddr = 0, memsz = 0;
        memcpy(&type, ph, 4);
        memcpy(&flags, ph + 4, 4);
        memcpy(&vaddr, ph + 0x10, 8);
        memcpy(&memsz, ph + 0x28, 8);
        if (type == 1 /* PT_LOAD */) {
            if (!has_first_load) {
                first_load_vaddr = vaddr;
                has_first_load = true;
            }
        } else if (type == 2 /* PT_DYNAMIC */) {
            dyn_vaddr = vaddr;
            dyn_memsz = memsz;
            has_dyn = true;
        }
    }
    if (!has_first_load) return 0;

    const uintptr_t bias = cand - ((uintptr_t)first_load_vaddr & ~pm);
    for (uint16_t k = 0; k < phnum; ++k) {
        const uint8_t* ph = phbuf + (size_t)k * 56u;
        uint32_t type = 0, flags = 0;
        uint64_t vaddr = 0;
        memcpy(&type, ph, 4);
        memcpy(&flags, ph + 4, 4);
        memcpy(&vaddr, ph + 0x10, 8);
        if (type != 1 /* PT_LOAD */ || !(flags & 1 /* PF_X */)) continue;
        const uintptr_t seg_page = (bias + (uintptr_t)vaddr) & ~pm;
        if (has_exec_map(maps, seg_page)) {
            has_exec = true;
            break;
        }
    }
    if (!has_exec) return 0;

    if (!require_soname && !wiped_aarch64_dyn) return bias;
    if (!has_dyn || dyn_memsz < 16) return 0;

    const size_t max_dyn = std::min<size_t>((size_t)dyn_memsz, 256u * 16u);
    std::vector<uint8_t> dynbuf(max_dyn);
    if (vm_read(t, bias + (uintptr_t)dyn_vaddr, dynbuf.data(), max_dyn) != (ssize_t)max_dyn) return 0;

    uint64_t strtab_ptr = 0, strsz = 0, soname_off = 0;
    bool has_soname = false;
    for (size_t off = 0; off + 16 <= max_dyn; off += 16) {
        int64_t tag = 0;
        uint64_t val = 0;
        memcpy(&tag, dynbuf.data() + off, 8);
        memcpy(&val, dynbuf.data() + off + 8, 8);
        if (tag == 0 /* DT_NULL */) break;
        if (tag == 5 /* DT_STRTAB */) strtab_ptr = val;
        else if (tag == 10 /* DT_STRSZ */) strsz = val;
        else if (tag == 14 /* DT_SONAME */) { soname_off = val; has_soname = true; }
    }
    if (!strtab_ptr) return 0;
    const uintptr_t strtab_va = (strtab_ptr >= cand) ? (uintptr_t)strtab_ptr : (bias + (uintptr_t)strtab_ptr);

    if (has_soname) {
        char soname[128];
        memset(soname, 0, sizeof(soname));
        const ssize_t rn = vm_read(t, strtab_va + (uintptr_t)soname_off, soname, sizeof(soname) - 1);
        if (rn > 0 && strstr(soname, name)) return bias;
    }
    if (strcmp(name, "libil2cpp.so") == 0 && dynstr_has_symbol(t, strtab_va, strsz, "il2cpp_init")) {
        return bias;
    }
    return 0;
}

inline uintptr_t module_base(Target& t, const char* name) {
    // Pass 1: named module mappings (supports off == 0 and off != 0 Split APKs).
    const std::vector<MapEnt> maps = load_module_maps(t.pid, name);
    for (const auto& m : maps) {
        if (m.perms[0] != 'r') continue;
        const uintptr_t b = verify_elf_candidate(t, maps, m.start, name, false);
        if (b) return b;
    }

    // Pass 2: Split-APK / AAB ZIP maps where /proc/<pid>/maps only lists *.apk.
    const std::vector<MapEnt> apk_maps = load_module_maps(t.pid, ".apk");
    for (const auto& m : apk_maps) {
        if (m.perms[0] != 'r') continue;
        const uintptr_t b = verify_elf_candidate(t, apk_maps, m.start, name, true);
        if (b) return b;
    }

    // Fallback: first offset-0 mapping of the named module, if any.
    for (const auto& m : maps) {
        if (m.off == 0) return m.start;
    }
    return 0;
}

}  // namespace ext
