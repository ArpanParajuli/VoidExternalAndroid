#pragma once
#include "imgui.h"
#include "imgui_internal.h"
#include <cstdio>
#include <cmath>

// Carbon + customizable accent palette for voidexternal (pure vector ImGui, no icon font deps).
inline ImVec4 g_Accent      = ImVec4(0.88f, 0.20f, 0.29f, 1.00f); // Crimson
inline ImVec4 g_Accent2     = ImVec4(0.65f, 0.12f, 0.22f, 1.00f);
inline float  g_MenuOpacity = 0.96f;

inline ImU32 ColU32(const ImVec4& v, float alphaMul = 1.0f) {
    return ImGui::ColorConvertFloat4ToU32(ImVec4(v.x, v.y, v.z, v.w * alphaMul));
}

inline void ApplyMenuStyle() {
    ImGuiStyle& s = ImGui::GetStyle();
    s.WindowRounding    = 4.0f;
    s.ChildRounding     = 3.0f;
    s.FrameRounding     = 3.0f;
    s.GrabRounding      = 3.0f;
    s.PopupRounding     = 3.0f;
    s.ScrollbarRounding = 3.0f;
    s.TabRounding       = 3.0f;
    s.WindowBorderSize  = 1.0f;
    s.ChildBorderSize   = 1.0f;
    s.FrameBorderSize   = 1.0f;
    s.WindowPadding     = ImVec2(14.0f, 12.0f);
    s.FramePadding      = ImVec2(10.0f, 8.0f);
    s.ItemSpacing       = ImVec2(10.0f, 10.0f);
    s.ScrollbarSize     = 12.0f;
    s.GrabMinSize       = 18.0f;

    ImVec4* c = s.Colors;
    c[ImGuiCol_WindowBg]         = ImVec4(0.055f, 0.055f, 0.068f, g_MenuOpacity);
    c[ImGuiCol_ChildBg]          = ImVec4(0.078f, 0.078f, 0.094f, 0.98f);
    c[ImGuiCol_PopupBg]          = ImVec4(0.070f, 0.070f, 0.085f, 0.99f);
    c[ImGuiCol_Border]           = ImVec4(0.170f, 0.170f, 0.205f, 1.00f);
    c[ImGuiCol_BorderShadow]     = ImVec4(0.00f, 0.00f, 0.00f, 0.50f);
    c[ImGuiCol_FrameBg]          = ImVec4(0.105f, 0.105f, 0.128f, 1.00f);
    c[ImGuiCol_FrameBgHovered]   = ImVec4(0.145f, 0.145f, 0.176f, 1.00f);
    c[ImGuiCol_FrameBgActive]    = ImVec4(0.185f, 0.185f, 0.218f, 1.00f);
    c[ImGuiCol_TitleBg]          = ImVec4(0.045f, 0.045f, 0.055f, 1.00f);
    c[ImGuiCol_TitleBgActive]    = ImVec4(0.055f, 0.055f, 0.068f, 1.00f);
    c[ImGuiCol_Button]           = ImVec4(0.125f, 0.125f, 0.152f, 1.00f);
    c[ImGuiCol_ButtonHovered]    = ImVec4(0.180f, 0.180f, 0.214f, 1.00f);
    c[ImGuiCol_ButtonActive]     = g_Accent;
    c[ImGuiCol_Header]           = ImVec4(g_Accent.x, g_Accent.y, g_Accent.z, 0.30f);
    c[ImGuiCol_HeaderHovered]    = ImVec4(g_Accent.x, g_Accent.y, g_Accent.z, 0.48f);
    c[ImGuiCol_HeaderActive]     = ImVec4(g_Accent.x, g_Accent.y, g_Accent.z, 0.68f);
    c[ImGuiCol_SliderGrab]       = g_Accent;
    c[ImGuiCol_SliderGrabActive] = g_Accent2;
    c[ImGuiCol_CheckMark]        = g_Accent;
    c[ImGuiCol_Separator]        = ImVec4(0.170f, 0.170f, 0.205f, 1.00f);
    c[ImGuiCol_Text]             = ImVec4(0.92f, 0.92f, 0.94f, 1.00f);
    c[ImGuiCol_TextDisabled]     = ImVec4(0.50f, 0.50f, 0.56f, 1.00f);
    c[ImGuiCol_ScrollbarBg]      = ImVec4(0.045f, 0.045f, 0.055f, 0.70f);
    c[ImGuiCol_ScrollbarGrab]    = ImVec4(0.24f, 0.24f, 0.29f, 0.90f);
}

inline void ApplyThemePreset(int theme) {
    switch (theme) {
        case 0: g_Accent = ImVec4(0.88f, 0.20f, 0.29f, 1.0f); g_Accent2 = ImVec4(0.65f, 0.12f, 0.22f, 1.0f); break; // Crimson
        case 1: g_Accent = ImVec4(0.42f, 0.88f, 0.32f, 1.0f); g_Accent2 = ImVec4(0.26f, 0.64f, 0.18f, 1.0f); break; // Toxic
        case 2: g_Accent = ImVec4(0.84f, 0.85f, 0.88f, 1.0f); g_Accent2 = ImVec4(0.55f, 0.56f, 0.60f, 1.0f); break; // Platinum
        case 3: g_Accent = ImVec4(0.95f, 0.62f, 0.18f, 1.0f); g_Accent2 = ImVec4(0.75f, 0.42f, 0.10f, 1.0f); break; // Amber
        default: break;
    }
    ApplyMenuStyle();
}

namespace ui {

inline void DrawVectorIcon(ImDrawList* dl, int kind, ImVec2 c, float r, ImU32 col) {
    // 0=Crosshair, 1=Eye, 2=Sliders, 3=Gear/Misc, 4=Box/Filter
    if (kind == 0) {
        dl->AddCircle(c, r * 0.72f, col, 20, 1.8f);
        dl->AddLine(ImVec2(c.x - r, c.y), ImVec2(c.x - r * 0.35f, c.y), col, 1.8f);
        dl->AddLine(ImVec2(c.x + r * 0.35f, c.y), ImVec2(c.x + r, c.y), col, 1.8f);
        dl->AddLine(ImVec2(c.x, c.y - r), ImVec2(c.x, c.y - r * 0.35f), col, 1.8f);
        dl->AddLine(ImVec2(c.x, c.y + r * 0.35f), ImVec2(c.x, c.y + r), col, 1.8f);
    } else if (kind == 1) {
        dl->AddQuad(ImVec2(c.x - r, c.y), ImVec2(c.x, c.y - r * 0.62f),
                    ImVec2(c.x + r, c.y), ImVec2(c.x, c.y + r * 0.62f), col, 1.8f);
        dl->AddCircleFilled(c, r * 0.32f, col, 16);
    } else if (kind == 2) {
        for (int i = -1; i <= 1; ++i) {
            const float y = c.y + (float)i * (r * 0.55f);
            dl->AddLine(ImVec2(c.x - r, y), ImVec2(c.x + r, y), col, 1.8f);
            const float kx = c.x + (i == 0 ? r * 0.35f : -r * 0.35f);
            dl->AddCircleFilled(ImVec2(kx, y), 2.8f, col, 12);
        }
    } else if (kind == 3) {
        dl->AddCircle(c, r * 0.52f, col, 6, 1.8f);
        dl->AddCircleFilled(c, r * 0.22f, col, 12);
    } else {
        dl->AddRect(ImVec2(c.x - r * 0.8f, c.y - r * 0.8f),
                    ImVec2(c.x + r * 0.8f, c.y + r * 0.8f), col, 1.5f, 0, 1.8f);
        dl->AddLine(ImVec2(c.x - r * 0.4f, c.y), ImVec2(c.x + r * 0.4f, c.y), col, 1.8f);
    }
}

inline bool BeginBox(const char* id, int iconKind, const char* title, float w, float h) {
    ImGui::PushStyleColor(ImGuiCol_ChildBg, ImVec4(0.075f, 0.075f, 0.090f, 1.0f));
    ImGui::PushStyleColor(ImGuiCol_Border, ImVec4(0.17f, 0.17f, 0.205f, 1.0f));
    const bool ok = ImGui::BeginChild(id, ImVec2(w, h), true);
    if (ok) {
        ImDrawList* dl = ImGui::GetWindowDrawList();
        const ImVec2 wp = ImGui::GetWindowPos();
        const float ww = ImGui::GetWindowWidth();
        const float hdrH = 48.0f;
        dl->AddRectFilled(wp, ImVec2(wp.x + ww, wp.y + hdrH), IM_COL32(15, 15, 20, 255));
        dl->AddLine(ImVec2(wp.x, wp.y + hdrH), ImVec2(wp.x + ww, wp.y + hdrH),
                    IM_COL32(42, 42, 52, 255), 1.0f);
        dl->AddRectFilled(wp, ImVec2(wp.x + 4.0f, wp.y + hdrH), ColU32(g_Accent));

        const float fsz = ImGui::GetFontSize();
        const float ty = wp.y + (hdrH - fsz) * 0.5f;
        float tx = wp.x + 16.0f;
        if (iconKind >= 0) {
            DrawVectorIcon(dl, iconKind, ImVec2(tx + 10.0f, wp.y + hdrH * 0.5f), 10.0f, ColU32(g_Accent));
            tx += 32.0f;
        }
        dl->AddText(ImVec2(tx, ty), IM_COL32(236, 236, 242, 255), title);
        ImGui::SetCursorPosY(hdrH + 12.0f);
        ImGui::PushItemWidth(ww - 30.0f);
    }
    return ok;
}

inline void EndBox() {
    ImGui::PopItemWidth();
    ImGui::EndChild();
    ImGui::PopStyleColor(2);
}

inline bool Check(const char* label, bool* v) {
    const float h = 56.0f;
    const float avail = ImGui::GetContentRegionAvail().x;
    const ImVec2 p = ImGui::GetCursorScreenPos();

    ImGui::PushID(label);
    const bool clicked = ImGui::InvisibleButton("##chk", ImVec2(avail, h));
    const bool hovered = ImGui::IsItemHovered();
    ImGui::PopID();
    if (clicked) *v = !*v;

    ImDrawList* dl = ImGui::GetWindowDrawList();
    if (hovered) {
        dl->AddRectFilled(p, ImVec2(p.x + avail, p.y + h), IM_COL32(255, 255, 255, 8), 3.0f);
    }

    const float boxSz = 30.0f;
    const float bx = p.x + 4.0f;
    const float by = p.y + (h - boxSz) * 0.5f;
    const ImVec2 b0(bx, by), b1(bx + boxSz, by + boxSz);

    if (*v) {
        dl->AddRectFilled(b0, b1, ColU32(g_Accent), 3.0f);
        dl->AddRect(b0, b1, ColU32(g_Accent), 3.0f, 0, 1.0f);
        dl->AddLine(ImVec2(bx + 6.5f, by + 15.5f), ImVec2(bx + 12.5f, by + 22.0f),
                    IM_COL32(255, 255, 255, 255), 3.0f);
        dl->AddLine(ImVec2(bx + 12.5f, by + 22.0f), ImVec2(bx + 23.5f, by + 8.5f),
                    IM_COL32(255, 255, 255, 255), 3.0f);
    } else {
        dl->AddRectFilled(b0, b1, IM_COL32(24, 24, 30, 255), 3.0f);
        dl->AddRect(b0, b1, hovered ? IM_COL32(100, 100, 118, 255) : IM_COL32(58, 58, 70, 255), 3.0f, 0, 1.2f);
    }

    const float fsz = ImGui::GetFontSize();
    const ImU32 tc = *v ? IM_COL32(245, 245, 250, 255)
                        : (hovered ? IM_COL32(224, 224, 232, 255) : IM_COL32(182, 182, 192, 255));
    dl->AddText(ImVec2(bx + boxSz + 14.0f, p.y + (h - fsz) * 0.5f), tc, label);
    return clicked;
}

inline bool SliderF(const char* label, float* v, float vmin, float vmax, const char* fmt = "%.1f") {
    const float avail = ImGui::GetContentRegionAvail().x;
    char valBuf[48];
    snprintf(valBuf, sizeof(valBuf), fmt, *v);

    const ImVec2 p = ImGui::GetCursorScreenPos();
    ImDrawList* dl = ImGui::GetWindowDrawList();
    const float fsz = ImGui::GetFontSize();
    dl->AddText(ImVec2(p.x + 4.0f, p.y), IM_COL32(204, 204, 214, 255), label);
    const ImVec2 vsz = ImGui::CalcTextSize(valBuf);
    dl->AddText(ImVec2(p.x + avail - vsz.x - 4.0f, p.y), ColU32(g_Accent), valBuf);

    ImGui::SetCursorScreenPos(ImVec2(p.x + 4.0f, p.y + fsz + 8.0f));
    ImGui::PushID(label);
    const float trackW = avail - 8.0f;
    const float hitH = 38.0f;
    const ImVec2 tp = ImGui::GetCursorScreenPos();
    ImGui::InvisibleButton("##sld", ImVec2(trackW, hitH));
    const bool active = ImGui::IsItemActive();
    const bool hovered = ImGui::IsItemHovered();
    bool changed = false;
    if (active && ImGui::IsMouseDown(ImGuiMouseButton_Left)) {
        float frac = (ImGui::GetIO().MousePos.x - tp.x) / trackW;
        if (frac < 0.0f) frac = 0.0f;
        if (frac > 1.0f) frac = 1.0f;
        float nv = vmin + frac * (vmax - vmin);
        if (nv != *v) { *v = nv; changed = true; }
    }
    ImGui::PopID();

    float frac = (*v - vmin) / (vmax - vmin);
    if (frac < 0.0f) frac = 0.0f;
    if (frac > 1.0f) frac = 1.0f;

    const float barH = 11.0f;
    const float barY = tp.y + (hitH - barH) * 0.5f;
    dl->AddRectFilled(ImVec2(tp.x, barY), ImVec2(tp.x + trackW, barY + barH),
                      IM_COL32(30, 30, 38, 255), 3.0f);
    dl->AddRectFilled(ImVec2(tp.x, barY), ImVec2(tp.x + trackW * frac, barY + barH),
                      ColU32(g_Accent), 3.0f);
    const float kx = tp.x + trackW * frac;
    dl->AddRectFilled(ImVec2(kx - 7.0f, barY - 6.0f), ImVec2(kx + 7.0f, barY + barH + 6.0f),
                      (active || hovered) ? IM_COL32(255, 255, 255, 255) : IM_COL32(230, 230, 236, 255), 3.0f);
    return changed;
}

inline bool SliderI(const char* label, int* v, int vmin, int vmax, const char* fmt = "%d") {
    float fv = (float)*v;
    char buf[48];
    snprintf(buf, sizeof(buf), fmt, *v);
    const float avail = ImGui::GetContentRegionAvail().x;
    const ImVec2 p = ImGui::GetCursorScreenPos();
    ImDrawList* dl = ImGui::GetWindowDrawList();
    const float fsz = ImGui::GetFontSize();
    dl->AddText(ImVec2(p.x + 4.0f, p.y), IM_COL32(204, 204, 214, 255), label);
    const ImVec2 vsz = ImGui::CalcTextSize(buf);
    dl->AddText(ImVec2(p.x + avail - vsz.x - 4.0f, p.y), ColU32(g_Accent), buf);

    ImGui::SetCursorScreenPos(ImVec2(p.x + 4.0f, p.y + fsz + 8.0f));
    ImGui::PushID(label);
    const float trackW = avail - 8.0f;
    const float hitH = 38.0f;
    const ImVec2 tp = ImGui::GetCursorScreenPos();
    ImGui::InvisibleButton("##sldi", ImVec2(trackW, hitH));
    const bool active = ImGui::IsItemActive();
    const bool hovered = ImGui::IsItemHovered();
    bool changed = false;
    if (active && ImGui::IsMouseDown(ImGuiMouseButton_Left)) {
        float frac = (ImGui::GetIO().MousePos.x - tp.x) / trackW;
        if (frac < 0.0f) frac = 0.0f;
        if (frac > 1.0f) frac = 1.0f;
        int nv = vmin + (int)(frac * (float)(vmax - vmin) + 0.5f);
        if (nv != *v) { *v = nv; changed = true; }
    }
    ImGui::PopID();

    float frac = (fv - (float)vmin) / (float)(vmax - vmin);
    if (frac < 0.0f) frac = 0.0f;
    if (frac > 1.0f) frac = 1.0f;

    const float barH = 11.0f;
    const float barY = tp.y + (hitH - barH) * 0.5f;
    dl->AddRectFilled(ImVec2(tp.x, barY), ImVec2(tp.x + trackW, barY + barH),
                      IM_COL32(30, 30, 38, 255), 3.0f);
    dl->AddRectFilled(ImVec2(tp.x, barY), ImVec2(tp.x + trackW * frac, barY + barH),
                      ColU32(g_Accent), 3.0f);
    const float kx = tp.x + trackW * frac;
    dl->AddRectFilled(ImVec2(kx - 7.0f, barY - 6.0f), ImVec2(kx + 7.0f, barY + barH + 6.0f),
                      (active || hovered) ? IM_COL32(255, 255, 255, 255) : IM_COL32(230, 230, 236, 255), 3.0f);
    return changed;
}

inline bool TopTab(int iconKind, const char* label, bool selected, float width, float height) {
    const ImVec2 p = ImGui::GetCursorScreenPos();
    ImGui::PushID(label);
    const bool clicked = ImGui::InvisibleButton("##tab", ImVec2(width, height));
    const bool hovered = ImGui::IsItemHovered();
    ImGui::PopID();

    ImDrawList* dl = ImGui::GetWindowDrawList();
    if (selected) {
        dl->AddRectFilled(p, ImVec2(p.x + width, p.y + height), IM_COL32(26, 26, 33, 255));
        dl->AddRectFilled(ImVec2(p.x, p.y + height - 3.0f), ImVec2(p.x + width, p.y + height),
                          ColU32(g_Accent));
    } else if (hovered) {
        dl->AddRectFilled(p, ImVec2(p.x + width, p.y + height), IM_COL32(255, 255, 255, 10));
    }

    const float fsz = ImGui::GetFontSize();
    const ImVec2 tsz = ImGui::CalcTextSize(label);
    const float iconGap = 28.0f;
    const float totalW = iconGap + tsz.x;
    const float sx = p.x + (width - totalW) * 0.5f;
    const float ty = p.y + (height - fsz) * 0.5f;
    DrawVectorIcon(dl, iconKind, ImVec2(sx + 10.0f, p.y + height * 0.5f), 10.0f,
                   selected ? ColU32(g_Accent) : IM_COL32(140, 140, 154, 255));
    dl->AddText(ImVec2(sx + iconGap, ty),
                selected ? IM_COL32(246, 246, 250, 255) : IM_COL32(170, 170, 184, 255), label);
    return clicked;
}

}  // namespace ui
