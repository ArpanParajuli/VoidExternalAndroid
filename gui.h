#pragma once
// gui.h — cross-version SurfaceFlinger overlay wrapper backed by
// Bzi-Han/AndroidSurfaceImgui's ANativeWindowCreator (Android 5 through 16+).

#include "ANativeWindowCreator.h"

namespace vgui {

inline ANativeWindow* g_window = nullptr;

inline bool queryDisplay(int& w, int& h, int& rot) {
    const auto info = android::ANativeWindowCreator::GetDisplayInfo();
    if (info.width <= 0 || info.height <= 0) return false;
    // SurfaceComposerClient::GetDisplayInfo returns logical layerStackSpaceRect
    // (already rotated on Android 11+, raw panel on <=10).
    w = info.width;
    h = info.height;
    rot = (info.theta / 90) & 3;
    if (android::anative_window_creator::detail::compat::SystemVersion <= 10 && (rot & 1)) {
        const int tmp = w;
        w = h;
        h = tmp;
    }
    return w > 0 && h > 0;
}

inline ANativeWindow* createLayer(int w, int h, const char* name, bool skipScreenshot = true) {
    ANativeWindow* win = android::ANativeWindowCreator::Create({
        .name = name ? name : "SurfaceOverlay",
        .width = w,
        .height = h,
        .skipScreenshot = skipScreenshot,
    });
    g_window = win;
    return win;
}

inline bool setSecure(bool secure) {
    if (!g_window) return false;
    return android::ANativeWindowCreator::SetSkipScreenshot(g_window, secure);
}

inline void processMirror() {
    android::ANativeWindowCreator::ProcessMirrorDisplay();
}

inline void destroyLayer() {
    if (g_window) {
        android::ANativeWindowCreator::Destroy(g_window);
        g_window = nullptr;
    }
}

} // namespace vgui
