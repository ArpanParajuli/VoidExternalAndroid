#pragma once
// input.h — READ-ONLY touch observer for the menu.
//
// IMPORTANT: this never grabs the touchscreen (no EVIOCGRAB). Grabbing stole
// events from Android's InputReader and left the system with a swallowed
// gesture (touches stopped working for game and menu). We only read the evdev
// stream passively; the game keeps receiving every touch exactly as before.
// A gesture that starts inside the menu rect is mirrored into ImGui's mouse;
// everything else is ignored here. (The game also sees the tap that activates
// a checkbox - that is the cost of a layer without an input channel.)
//
// Raw touch axes are the panel's natural portrait orientation
// (x: 0..maxx across 1080, y: 0..maxy along 2400). The game runs landscape
// 2400x1080 with display ROTATION_90:
//   X = raw_y * screenW / (maxy+1)
//   Y = (maxx - raw_x) * screenH / (maxx+1)
//
// Multi-touch: protocol B (ABS_MT_SLOT + ABS_MT_TRACKING_ID) is tracked per
// slot. Only the slot whose initial contact lands inside the published menu
// rect is mirrored to ImGui; every other slot (movement stick, fire button,
// camera drag) is ignored and can never move or release the menu pointer.
//
// The observer polls every touchscreen device it can find and rescans every
// 500 ms, so a touchscreen that re-enumerates (or a virtual test device) is
// picked up without restarting the daemon.

#include <fcntl.h>
#include <linux/input.h>
#include <poll.h>
#include <sys/ioctl.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>
#include <android/log.h>

#include <atomic>
#include <cstdio>
#include <cstdint>
#include <cstring>
#include <thread>

#ifdef VOID_RELEASE
#define INP_LOG(...) ((void)0)
#else
#define INP_LOG(...) __android_log_print(ANDROID_LOG_INFO, "PerfIn", __VA_ARGS__)
#endif

namespace touch {

struct State {
    std::atomic<int>  x{0}, y{0};
    std::atomic<bool> down{false};
    std::atomic<bool> active{false};
    std::atomic<int>  mx{0}, my{0}, mw{0}, mh{0};   // menu rect in screen px
    std::atomic<int>  screenW{2400}, screenH{1080};
    std::atomic<int>  rotation{1};                  // Surface.ROTATION_* (0..3)
};

inline State& st() { static State s; return s; }

inline int64_t now_ms() {
    struct timespec ts {};
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (int64_t)ts.tv_sec * 1000 + ts.tv_nsec / 1000000;
}

inline void start() {
    std::thread([]() {
        State& s = st();

        constexpr int kMaxSlots = 16;
        constexpr int kMaxDev = 8;
        constexpr int64_t kMinPressMs = 45;     // >= 2 frames at 60 fps, quick taps still click
        constexpr int64_t kReleaseHoldMs = 90;  // ImGui sees the mouse-up at the last position

        struct Slot {
            bool used = false;
            bool ours = false;
            bool pending = false;
            int  tracking = -1;
            int  rx = -1, ry = -1;
        };
        struct Dev {
            int  fd = -1;
            int  maxx = 0, maxy = 0;
            bool have_mt = false;        // protocol B seen on this device
            int  cur_slot = 0;
            int  fb_x = 0, fb_y = 0;     // protocol A fallback
            Slot slots[kMaxSlots];
        };
        Dev devs[kMaxDev];
        int ndev = 0;

        int  ours_dev = -1, ours_slot = -1;
        bool finger_down = false;
        bool pending_release = false;
        int64_t down_at = 0;
        int64_t active_until = 0;

        const auto toLogical = [&](const Dev& d, int rx, int ry, int& ox, int& oy) {
            const int w = s.screenW.load(), h = s.screenH.load();
            if (d.maxx <= 0 || d.maxy <= 0) { ox = oy = 0; return; }
            // Touch panel raw axes are in natural display orientation (portrait
            // on phones). Rotate by the display's Surface.ROTATION_*:
            //   0   : X =  u,  Y =  v
            //   90  : X =  v,  Y = 1-u   (this panel: 2400x1080 landscape)
            //   180 : X = 1-u, Y = 1-v
            //   270 : X = 1-v, Y =  u
            const int rot = s.rotation.load() & 3;
            switch (rot) {
                case 0: ox = (int)((int64_t)rx * w / (d.maxx + 1));
                        oy = (int)((int64_t)ry * h / (d.maxy + 1)); break;
                case 2: ox = (int)((int64_t)(d.maxx - rx) * w / (d.maxx + 1));
                        oy = (int)((int64_t)(d.maxy - ry) * h / (d.maxy + 1)); break;
                case 3: ox = (int)((int64_t)(d.maxy - ry) * w / (d.maxy + 1));
                        oy = (int)((int64_t)rx * h / (d.maxx + 1)); break;
                default: // ROTATION_90
                        ox = (int)((int64_t)ry * w / (d.maxy + 1));
                        oy = (int)((int64_t)(d.maxx - rx) * h / (d.maxx + 1)); break;
            }
            if (ox < 0) ox = 0;
            if (ox >= w) ox = w - 1;
            if (oy < 0) oy = 0;
            if (oy >= h) oy = h - 1;
        };
        const auto inside = [&](int px, int py) {
            const int mx = s.mx.load(), my = s.my.load(), mw = s.mw.load(), mh = s.mh.load();
            return mw > 0 && mh > 0 && px >= mx && px < mx + mw && py >= my && py < my + mh;
        };
        const auto push_pos = [&](const Dev& d, const Slot& sl) {
            if (sl.rx < 0 || sl.ry < 0) return;
            int lx, ly;
            toLogical(d, sl.rx, sl.ry, lx, ly);
            s.x.store(lx);
            s.y.store(ly);
        };
        const auto lift_ours = [&]() {
            if (ours_dev >= 0 && ours_dev < ndev && ours_slot >= 0 && ours_slot < kMaxSlots)
                devs[ours_dev].slots[ours_slot].ours = false;
            ours_dev = -1;
            ours_slot = -1;
            finger_down = false;
            pending_release = true;
        };

        // Rescan /dev/input for touchscreens without EVIOCGRAB.
        const auto scan_devices = [&]() {
            const int64_t now = now_ms();
            (void)now;
            for (int ev = 0; ev < 32 && ndev < kMaxDev; ++ev) {
                char path[64];
                snprintf(path, sizeof(path), "/dev/input/event%d", ev);
                struct stat stt {};
                if (stat(path, &stt) != 0) continue;
                bool already = false;
                for (int i = 0; i < ndev; ++i) {
                    struct stat fst {};
                    if (fstat(devs[i].fd, &fst) == 0 && fst.st_ino == stt.st_ino &&
                        fst.st_dev == stt.st_dev) { already = true; break; }
                }
                if (already) continue;
                const int fd = open(path, O_RDONLY | O_NONBLOCK);
                if (fd < 0) continue;
                struct input_absinfo ax{}, ay{};
                if (ioctl(fd, EVIOCGABS(ABS_MT_POSITION_X), &ax) != 0 ||
                    ioctl(fd, EVIOCGABS(ABS_MT_POSITION_Y), &ay) != 0 ||
                    ax.maximum <= 0 || ay.maximum <= 0) {
                    close(fd);
                    continue;
                }
                char name[64] = {0};
                ioctl(fd, EVIOCGNAME(sizeof(name) - 1), name);
                // Stylus/pen companion nodes share the axes but carry hover data.
                if (strstr(name, "pen") || strstr(name, "Pen")) { close(fd); continue; }
                Dev& d = devs[ndev++];
                d = Dev{};
                d.fd = fd;
                d.maxx = ax.maximum;
                d.maxy = ay.maximum;
                INP_LOG("touchscreen %s '%s' x[%d..%d] y[%d..%d] (passive)", path, name,
                        ax.minimum, ax.maximum, ay.minimum, ay.maximum);
            }
        };

        scan_devices();
        int64_t next_scan = now_ms() + 500;

        const auto handle_event = [&](Dev& d, const struct input_event& ev) {
            if (ev.type == EV_ABS) {
                if (ev.code == ABS_MT_SLOT) {
                    d.have_mt = true;
                    if (ev.value >= 0 && ev.value < kMaxSlots) d.cur_slot = ev.value;
                } else if (ev.code == ABS_MT_TRACKING_ID) {
                    d.have_mt = true;
                    Slot& sl = d.slots[d.cur_slot];
                    if (ev.value >= 0) {
                        sl.used = true;
                        sl.tracking = ev.value;
                        sl.pending = true;
                        sl.rx = sl.ry = -1;     // wait for this contact's positions
                    } else if (sl.used) {
                        const bool was_ours = sl.ours;
                        sl.used = false;
                        sl.pending = false;
                        sl.ours = false;
                        if (was_ours && finger_down) lift_ours();
                    }
                } else if (ev.code == ABS_MT_POSITION_X || ev.code == ABS_MT_POSITION_Y) {
                    d.have_mt = true;
                    Slot& sl = d.slots[d.cur_slot];
                    if (ev.code == ABS_MT_POSITION_X) sl.rx = ev.value;
                    else sl.ry = ev.value;
                    if (sl.ours && finger_down && ours_dev >= 0 && &d == &devs[ours_dev]) push_pos(d, sl);
                } else if (ev.code == ABS_X || ev.code == ABS_Y) {
                    if (!d.have_mt) {
                        if (ev.code == ABS_X) d.fb_x = ev.value;
                        else d.fb_y = ev.value;
                        Slot& sl = d.slots[0];
                        if (sl.used && sl.ours && finger_down && ours_dev >= 0 && &d == &devs[ours_dev]) {
                            sl.rx = d.fb_x;
                            sl.ry = d.fb_y;
                            push_pos(d, sl);
                        }
                    }
                }
            } else if (ev.type == EV_KEY && ev.code == BTN_TOUCH && !d.have_mt) {
                Slot& sl = d.slots[0];
                if (ev.value && !sl.used) {
                    sl.used = true;
                    sl.tracking = 1;
                    sl.pending = true;
                    sl.rx = d.fb_x;
                    sl.ry = d.fb_y;
                } else if (!ev.value && sl.used) {
                    const bool was_ours = sl.ours;
                    sl.used = false;
                    sl.pending = false;
                    sl.ours = false;
                    if (was_ours && finger_down) lift_ours();
                }
            } else if (ev.type == EV_SYN && ev.code == SYN_REPORT) {
                const int64_t t = now_ms();
                for (int i = 0; i < kMaxSlots; ++i) {
                    Slot& sl = d.slots[i];
                    if (!sl.pending) continue;
                    sl.pending = false;
                    {
                        static int dbg_n = 0;
                        if (dbg_n < 30 || (&d - devs) != 0) {
                            if (dbg_n < 30) ++dbg_n;
                            int dpx = 0, dpy = 0;
                            toLogical(d, sl.rx, sl.ry, dpx, dpy);
                            INP_LOG("syn dev=%d slot=%d used=%d rx=%d ry=%d -> %d,%d inside=%d ours=%d",
                                    (int)(&d - devs), i, (int)sl.used, sl.rx, sl.ry, dpx, dpy,
                                    (int)inside(dpx, dpy), ours_slot);
                        }
                    }
                    if (!sl.used || ours_slot >= 0) continue;   // already own one finger
                    if (sl.rx < 0 || sl.ry < 0) continue;
                    int px, py;
                    toLogical(d, sl.rx, sl.ry, px, py);
                    if (!inside(px, py)) continue;
                    ours_dev = (int)(&d - devs);
                    ours_slot = i;
                    sl.ours = true;
                    finger_down = true;
                    pending_release = false;
                    down_at = t;
                    active_until = 0;
                    s.x.store(px);
                    s.y.store(py);
                    s.down.store(true);
                    s.active.store(true);
                    INP_LOG("menu touch %d,%d slot=%d dev=%d", px, py, i, ours_dev);
                }
            }
        };

        struct input_event ev;
        for (;;) {
            const int64_t now = now_ms();
            if (now >= next_scan) {
                next_scan = now + 500;
                scan_devices();
            }
            if (ndev == 0) { usleep(20 * 1000); continue; }

            struct pollfd pfd[kMaxDev];
            for (int i = 0; i < ndev; ++i) { pfd[i].fd = devs[i].fd; pfd[i].events = POLLIN; pfd[i].revents = 0; }
            const int pr = poll(pfd, (nfds_t)ndev, 16);

            int dead = -1;
            if (pr > 0) {
                for (int i = 0; i < ndev; ++i) {
                    if (pfd[i].revents & (POLLERR | POLLHUP | POLLNVAL)) { dead = i; break; }
                    if (!(pfd[i].revents & POLLIN)) continue;
                    Dev& d = devs[i];
                    for (;;) {
                        const ssize_t n = read(d.fd, &ev, sizeof(ev));
                        if (n != (ssize_t)sizeof(ev)) break;
                        handle_event(d, ev);
                    }
                    if (ndev == 0) break;
                }
            }
            if (dead >= 0) {
                if (ours_dev == dead) {
                    lift_ours();
                } else if (ours_dev > dead) {
                    --ours_dev;
                }
                INP_LOG("touch device %d gone", dead);
                close(devs[dead].fd);
                devs[dead] = devs[ndev - 1];
                devs[ndev - 1] = Dev{};
                --ndev;
                next_scan = now_ms();
            }

            // Release timing: hold the press for at least kMinPressMs so a quick
            // tap spans a render frame, then keep the position valid for
            // kReleaseHoldMs so ImGui sees the button-up over the same item.
            const int64_t t = now_ms();
            if (pending_release && !finger_down) {
                if (s.down.load() && t >= down_at + kMinPressMs) {
                    s.down.store(false);
                    active_until = t + kReleaseHoldMs;
                }
                if (!s.down.load() && t >= active_until) {
                    s.active.store(false);
                    pending_release = false;
                }
            }
        }
    }).detach();
}

}  // namespace touch
