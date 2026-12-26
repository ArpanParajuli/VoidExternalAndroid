/*
 * MIT License
 *
 * Copyright (c) 2023 Bzi-Han
 * Project: https://github.com/Bzi-Han/AndroidSurfaceImgui
 * Adapted for voidexternal (non-throwing, C1/C2 + getDefault fallback,
 * case 12/13 break fix, dynamic SetFlags for streamer mode, Android 5-16+).
 */

#ifndef A_NATIVE_WINDOW_CREATOR_H
#define A_NATIVE_WINDOW_CREATOR_H

#include <dlfcn.h>
#include <sys/system_properties.h>

#include <android/log.h>
#include <android/native_window.h>

#include <array>
#include <chrono>
#include <climits>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <string>
#include <string_view>
#include <type_traits>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#ifndef LOGTAG
#define LOGTAG "PerfGui"
#define LOGTAG_DEFINED 1
#endif

#ifndef LogInfo
#ifdef VOID_RELEASE
#define LogInfo(formatter, ...) ((void)0)
#define LogDebug(formatter, ...) ((void)0)
#define LogError(formatter, ...) ((void)0)
#else
#define LogInfo(formatter, ...) __android_log_print(ANDROID_LOG_INFO, LOGTAG, formatter __VA_OPT__(, ) __VA_ARGS__)
#define LogDebug(formatter, ...) __android_log_print(ANDROID_LOG_DEBUG, LOGTAG, formatter __VA_OPT__(, ) __VA_ARGS__)
#define LogError(formatter, ...) __android_log_print(ANDROID_LOG_ERROR, LOGTAG, formatter __VA_OPT__(, ) __VA_ARGS__)
#endif
#define LogInfo_DEFINED 1
#endif

namespace android::anative_window_creator::detail::types {

enum class PixelFormat {
    UNKNOWN = 0,
    CUSTOM = -4,
    TRANSLUCENT = -3,
    TRANSPARENT = -2,
    OPAQUE = -1,
    RGBA_8888 = 1,
    RGBX_8888 = 2,
    RGB_888 = 3,
    RGB_565 = 4,
    BGRA_8888 = 5,
    RGBA_5551 = 6,
    RGBA_4444 = 7,
    RGBA_FP16 = 22,
    RGBA_1010102 = 43,
    R_8 = 0x38,
};

enum class WindowFlags : uint32_t {
    eHidden = 0x00000004,
    eDestroyBackbuffer = 0x00000020,
    eSkipScreenshot = 0x00000040,
    eSecure = 0x00000080,
    eNonPremultiplied = 0x00000100,
    eOpaque = 0x00000400,
    eProtectedByApp = 0x00000800,
    eProtectedByDRM = 0x00001000,
    eCursorWindow = 0x00002000,
    eNoColorFill = 0x00004000,
};

enum class MetadataType : uint32_t {
    OWNER_UID = 1,
    WINDOW_TYPE = 2,
    TASK_ID = 3,
    MOUSE_CURSOR = 4,
    ACCESSIBILITY_ID = 5,
    OWNER_PID = 6,
    DEQUEUE_TIME = 7,
    GAME_MODE = 8
};

enum {
    WINDOW_TYPE_DONT_SCREENSHOT = 441731
};

template <typename any_t>
struct StrongPointer {
    union {
        any_t *pointer;
        char padding[sizeof(std::max_align_t)];
    };

    inline any_t *operator->() const { return pointer; }
    inline any_t *get() const { return pointer; }
    inline explicit operator bool() const { return nullptr != pointer; }
};

template <typename enum_t>
    requires std::is_enum_v<enum_t>
constexpr enum_t operator|(enum_t lhs, enum_t rhs) {
    using underlying_t = std::underlying_type_t<enum_t>;
    return static_cast<enum_t>(static_cast<underlying_t>(lhs) | static_cast<underlying_t>(rhs));
}

template <typename enum_t>
    requires std::is_enum_v<enum_t>
constexpr enum_t operator|=(enum_t &lhs, enum_t rhs) {
    return (lhs = lhs | rhs);
}

} // namespace android::anative_window_creator::detail::types

namespace android::anative_window_creator::detail::types::ui {

typedef int64_t nsecs_t;

enum class Rotation {
    Rotation0 = 0,
    Rotation90 = 1,
    Rotation180 = 2,
    Rotation270 = 3
};

enum class DisplayType {
    DisplayIdMain = 0,
    DisplayIdHdmi = 1
};

struct LayerStack {
    uint32_t id = UINT32_MAX;
};

struct Size {
    int32_t width = -1;
    int32_t height = -1;
};

struct DisplayState {
    LayerStack layerStack;
    Rotation orientation = Rotation::Rotation0;
    Size layerStackSpaceRect;
};

struct DisplayInfo {
    uint32_t w{0};
    uint32_t h{0};
    float xdpi{0};
    float ydpi{0};
    float fps{0};
    float density{0};
    uint8_t orientation{0};
    bool secure{false};
    nsecs_t appVsyncOffset{0};
    nsecs_t presentationDeadline{0};
    uint32_t viewportW{0};
    uint32_t viewportH{0};
};

struct PhysicalDisplayId {
    uint64_t value;
};

} // namespace android::anative_window_creator::detail::types::ui

namespace android::anative_window_creator::detail::types::apis::libutils::generic {
using RefBase__IncStrong = void (*)(void *thiz, void *id);
using RefBase__DecStrong = void (*)(void *thiz, void *id);
using String8__Constructor = void *(*)(void *thiz, const char *const string);
using String8__Destructor = void (*)(void *thiz);
} // namespace android::anative_window_creator::detail::types::apis::libutils::generic

namespace android::anative_window_creator::detail::types::apis::libgui {

namespace v5_v7 {
using SurfaceComposerClient__CreateSurface = StrongPointer<void> (*)(void *thiz, void *name, uint32_t w, uint32_t h, PixelFormat format, WindowFlags flags);
using SurfaceComposerClient__OpenGlobalTransaction__Static = void (*)();
using SurfaceComposerClient__CloseGlobalTransaction__Static = void (*)(bool synchronous);
using SurfaceControl__SetLayer = void *(*)(void *thiz, int32_t z);
using Surface__DisConnect = void *(*)(void *thiz, int api);
} // namespace v5_v7

namespace v8_v9 {
using SurfaceComposerClient__CreateSurface = StrongPointer<void> (*)(void *thiz, void *name, uint32_t w, uint32_t h, PixelFormat format, WindowFlags flags, void *parent, uint32_t windowType, uint32_t ownerUid);
} // namespace v8_v9

namespace v8_v12 {
using SurfaceComposerClient__Transaction__Apply = int32_t (*)(void *thiz, bool synchronous);
} // namespace v8_v12

namespace v10 {
using SurfaceComposerClient__CreateSurface = StrongPointer<void> (*)(void *thiz, void *name, uint32_t w, uint32_t h, PixelFormat format, WindowFlags flags, void *parent, void *metadata);
} // namespace v10

namespace v11 {
using SurfaceComposerClient__CreateSurface = StrongPointer<void> (*)(void *thiz, void *name, uint32_t w, uint32_t h, PixelFormat format, WindowFlags flags, void *parent, void *metadata, uint32_t *outTransformHint);
} // namespace v11

namespace v12_v13 {
using SurfaceComposerClient__CreateSurface = StrongPointer<void> (*)(void *thiz, void *name, uint32_t w, uint32_t h, PixelFormat format, WindowFlags flags, void **parentHandle, void *metadata, uint32_t *outTransformHint);
} // namespace v12_v13

namespace v13_infinite {
using SurfaceComposerClient__Transaction__Apply = int32_t (*)(void *thiz, bool synchronous, bool oneWay);
} // namespace v13_infinite

namespace v14_infinite {
using SurfaceComposerClient__CreateSurface = StrongPointer<void> (*)(void *thiz, void *name, uint32_t w, uint32_t h, PixelFormat format, WindowFlags flags, void **parentHandle, void *metadata, uint32_t *outTransformHint);
} // namespace v14_infinite

namespace generic {
using LayerMetadata__Constructor = void (*)(void *thiz);
using LayerMetadata__SetInt32 = void (*)(void *thiz, MetadataType key, int32_t value);

using SurfaceComposerClient__Constructor = void *(*)(void *thiz);
using SurfaceComposerClient__GetDefault = StrongPointer<void> (*)();
using SurfaceComposerClient__MirrorSurface = StrongPointer<void> (*)(void *thiz, void *mirrorFromSurface);

using SurfaceComposerClient__GetInternalDisplayToken__Static = StrongPointer<void> (*)();
using SurfaceComposerClient__GetBuiltInDisplay__Static = StrongPointer<void> (*)(ui::DisplayType type);
using SurfaceComposerClient__GetDisplayState__Static = int32_t (*)(StrongPointer<void> &display, ui::DisplayState *displayState);
using SurfaceComposerClient__GetDisplayInfo__Static = int32_t (*)(StrongPointer<void> &display, ui::DisplayInfo *displayInfo);
using SurfaceComposerClient__GetPhysicalDisplayIds__Static = std::vector<ui::PhysicalDisplayId> (*)();
using SurfaceComposerClient__GetPhysicalDisplayToken__Static = StrongPointer<void> (*)(ui::PhysicalDisplayId displayId);

using SurfaceComposerClient__Transaction__CopyConstructor = void *(*)(void *thiz, void *other);
using SurfaceComposerClient__Transaction__Constructor = void *(*)(void *thiz);
using SurfaceComposerClient__Transaction__SetLayer = void *(*)(void *thiz, StrongPointer<void> &surfaceControl, int32_t z);
using SurfaceComposerClient__Transaction__SetTrustedOverlay = void *(*)(void *thiz, StrongPointer<void> &surfaceControl, bool isTrustedOverlay);
using SurfaceComposerClient__Transaction__SetFlags = void *(*)(void *thiz, StrongPointer<void> &surfaceControl, uint32_t flags, uint32_t mask);
using SurfaceComposerClient__Transaction__SetLayerStack = void *(*)(void *thiz, StrongPointer<void> &surfaceControl, uint32_t layerStack);
using SurfaceComposerClient__Transaction__Show = void *(*)(void *thiz, StrongPointer<void> &surfaceControl);
using SurfaceComposerClient__Transaction__Hide = void *(*)(void *thiz, StrongPointer<void> &surfaceControl);
using SurfaceComposerClient__Transaction__Reparent = void *(*)(void *thiz, StrongPointer<void> &surfaceControl, StrongPointer<void> &newParentHandle);
using SurfaceComposerClient__Transaction__SetMatrix = void *(*)(void *thiz, StrongPointer<void> &surfaceControl, float dsdx, float dtdx, float dtdy, float dsdy);
using SurfaceComposerClient__Transaction__SetPosition = void *(*)(void *thiz, StrongPointer<void> &surfaceControl, float x, float y);

using SurfaceControl__GetSurface = StrongPointer<void> (*)(void *thiz);
using SurfaceControl__DisConnect = void (*)(void *thiz);
using SurfaceControl__GetParentingLayer = StrongPointer<void> (*)(void *thiz);
} // namespace generic

} // namespace android::anative_window_creator::detail::types::apis::libgui

namespace android::anative_window_creator::detail::types::apis {

struct ApiDescriptor {
    size_t minVersion;
    size_t maxVersion;
    void **storeToTarget;
    const char *apiSignature;
    const char *altSignature;
    bool required;

    constexpr bool IsSupported(size_t currentVersion) const {
        return currentVersion >= minVersion && currentVersion <= maxVersion;
    }
};

} // namespace android::anative_window_creator::detail::types::apis

namespace android::anative_window_creator::detail::apis {

namespace libutils {
struct RefBase {
    struct ApiTable {
        void *IncStrong;
        void *DecStrong;
    };
    inline static ApiTable Api{};
};

struct String8 {
    struct ApiTable {
        void *Constructor;
        void *Destructor;
    };
    inline static ApiTable Api{};
};
} // namespace libutils

namespace libgui {
struct LayerMetadata {
    struct ApiTable {
        void *Constructor;
        void *SetInt32;
    };
    inline static ApiTable Api{};
};

struct SurfaceComposerClient {
    struct Transaction {
        struct ApiTable {
            void *CopyConstructor;
            void *Constructor;
            void *SetLayer;
            void *SetTrustedOverlay;
            void *SetFlags;
            void *SetLayerStack;
            void *Show;
            void *Hide;
            void *Reparent;
            void *SetMatrix;
            void *SetPosition;
            void *Apply;
        };
        inline static ApiTable Api{};
    };

    struct ApiTable {
        void *Constructor;
        void *GetDefault;
        void *CreateSurface;
        void *MirrorSurface;
        void *GetInternalDisplayToken;
        void *GetBuiltInDisplay;
        void *GetDisplayState;
        void *GetDisplayInfo;
        void *GetPhysicalDisplayIds;
        void *GetPhysicalDisplayToken;
        void *OpenGlobalTransaction;
        void *CloseGlobalTransaction;
    };
    inline static ApiTable Api{};
};

struct SurfaceControl {
    struct ApiTable {
        void *GetSurface;
        void *DisConnect;
        void *GetParentingLayer;
        void *SetLayer;
    };
    inline static ApiTable Api{};
};

struct Surface {
    struct ApiTable {
        void *DisConnect;
    };
    inline static ApiTable Api{};
};
} // namespace libgui

} // namespace android::anative_window_creator::detail::apis

namespace android::anative_window_creator::detail::compat {

constexpr size_t SupportedMinVersion = 5;
inline size_t SystemVersion = 13;

template <size_t length>
struct ApiInvokeDescriptor {
    size_t api = 0;
    size_t version = SupportedMinVersion;

    consteval size_t DataHash(const std::string_view &data) const {
        constexpr size_t fnvOffsetBasis = 0x811C9DC5ull;
        constexpr size_t fnvPrime = 0x1000193ull;
        size_t hash = fnvOffsetBasis;
        for (size_t i = 0; i < data.size(); ++i) {
            hash ^= static_cast<size_t>(data[i]);
            hash *= fnvPrime;
        }
        return hash;
    }

    consteval bool operator==(const char *rhs) const {
        return api == DataHash(rhs);
    }

    consteval ApiInvokeDescriptor(const char (&apiInvokeName)[length]) {
        const std::string_view apiInvokeNameView{apiInvokeName};
        const auto invokeNameDelimiter = apiInvokeNameView.find("@");
        if (std::string_view::npos == invokeNameDelimiter) {
            api = DataHash(apiInvokeName);
            version = SupportedMinVersion;
        } else {
            const auto invokeName = apiInvokeNameView.substr(0, invokeNameDelimiter);
            const auto invokeVersion = apiInvokeNameView.substr(invokeNameDelimiter + 2);
            api = DataHash(invokeName);
            version = 0;
            for (char c : invokeVersion) {
                version = version * 10 + (c - '0');
            }
        }
    }
};

template <ApiInvokeDescriptor descriptor>
constexpr auto ApiInvoker() {
    if constexpr ("RefBase::IncStrong" == descriptor)
        return reinterpret_cast<types::apis::libutils::generic::RefBase__IncStrong>(apis::libutils::RefBase::Api.IncStrong);
    if constexpr ("RefBase::DecStrong" == descriptor)
        return reinterpret_cast<types::apis::libutils::generic::RefBase__DecStrong>(apis::libutils::RefBase::Api.DecStrong);
    if constexpr ("String8::Constructor" == descriptor)
        return reinterpret_cast<types::apis::libutils::generic::String8__Constructor>(apis::libutils::String8::Api.Constructor);
    if constexpr ("String8::Destructor" == descriptor)
        return reinterpret_cast<types::apis::libutils::generic::String8__Destructor>(apis::libutils::String8::Api.Destructor);

    if constexpr ("LayerMetadata::Constructor" == descriptor)
        return reinterpret_cast<types::apis::libgui::generic::LayerMetadata__Constructor>(apis::libgui::LayerMetadata::Api.Constructor);
    if constexpr ("LayerMetadata::SetInt32" == descriptor)
        return reinterpret_cast<types::apis::libgui::generic::LayerMetadata__SetInt32>(apis::libgui::LayerMetadata::Api.SetInt32);

    if constexpr ("SurfaceControl::GetSurface" == descriptor)
        return reinterpret_cast<types::apis::libgui::generic::SurfaceControl__GetSurface>(apis::libgui::SurfaceControl::Api.GetSurface);
    if constexpr ("SurfaceControl::DisConnect" == descriptor)
        return reinterpret_cast<types::apis::libgui::generic::SurfaceControl__DisConnect>(apis::libgui::SurfaceControl::Api.DisConnect);
    if constexpr ("SurfaceControl::GetParentingLayer" == descriptor)
        return reinterpret_cast<types::apis::libgui::generic::SurfaceControl__GetParentingLayer>(apis::libgui::SurfaceControl::Api.GetParentingLayer);
    if constexpr ("SurfaceControl::SetLayer" == descriptor)
        return reinterpret_cast<types::apis::libgui::v5_v7::SurfaceControl__SetLayer>(apis::libgui::SurfaceControl::Api.SetLayer);
    if constexpr ("Surface::DisConnect" == descriptor)
        return reinterpret_cast<types::apis::libgui::v5_v7::Surface__DisConnect>(apis::libgui::Surface::Api.DisConnect);

    if constexpr ("SurfaceComposerClient::Transaction::Constructor" == descriptor) {
        if constexpr (12 > descriptor.version)
            return reinterpret_cast<types::apis::libgui::generic::SurfaceComposerClient__Transaction__CopyConstructor>(apis::libgui::SurfaceComposerClient::Transaction::Api.CopyConstructor);
        else
            return reinterpret_cast<types::apis::libgui::generic::SurfaceComposerClient__Transaction__Constructor>(apis::libgui::SurfaceComposerClient::Transaction::Api.Constructor);
    }
    if constexpr ("SurfaceComposerClient::Transaction::SetLayer" == descriptor)
        return reinterpret_cast<types::apis::libgui::generic::SurfaceComposerClient__Transaction__SetLayer>(apis::libgui::SurfaceComposerClient::Transaction::Api.SetLayer);
    if constexpr ("SurfaceComposerClient::Transaction::SetTrustedOverlay" == descriptor)
        return reinterpret_cast<types::apis::libgui::generic::SurfaceComposerClient__Transaction__SetTrustedOverlay>(apis::libgui::SurfaceComposerClient::Transaction::Api.SetTrustedOverlay);
    if constexpr ("SurfaceComposerClient::Transaction::SetFlags" == descriptor)
        return reinterpret_cast<types::apis::libgui::generic::SurfaceComposerClient__Transaction__SetFlags>(apis::libgui::SurfaceComposerClient::Transaction::Api.SetFlags);
    if constexpr ("SurfaceComposerClient::Transaction::SetLayerStack" == descriptor)
        return reinterpret_cast<types::apis::libgui::generic::SurfaceComposerClient__Transaction__SetLayerStack>(apis::libgui::SurfaceComposerClient::Transaction::Api.SetLayerStack);
    if constexpr ("SurfaceComposerClient::Transaction::Show" == descriptor)
        return reinterpret_cast<types::apis::libgui::generic::SurfaceComposerClient__Transaction__Show>(apis::libgui::SurfaceComposerClient::Transaction::Api.Show);
    if constexpr ("SurfaceComposerClient::Transaction::Hide" == descriptor)
        return reinterpret_cast<types::apis::libgui::generic::SurfaceComposerClient__Transaction__Hide>(apis::libgui::SurfaceComposerClient::Transaction::Api.Hide);
    if constexpr ("SurfaceComposerClient::Transaction::Reparent" == descriptor)
        return reinterpret_cast<types::apis::libgui::generic::SurfaceComposerClient__Transaction__Reparent>(apis::libgui::SurfaceComposerClient::Transaction::Api.Reparent);
    if constexpr ("SurfaceComposerClient::Transaction::SetMatrix" == descriptor)
        return reinterpret_cast<types::apis::libgui::generic::SurfaceComposerClient__Transaction__SetMatrix>(apis::libgui::SurfaceComposerClient::Transaction::Api.SetMatrix);
    if constexpr ("SurfaceComposerClient::Transaction::SetPosition" == descriptor)
        return reinterpret_cast<types::apis::libgui::generic::SurfaceComposerClient__Transaction__SetPosition>(apis::libgui::SurfaceComposerClient::Transaction::Api.SetPosition);
    if constexpr ("SurfaceComposerClient::Transaction::Apply" == descriptor) {
        if constexpr (8 <= descriptor.version && 12 >= descriptor.version)
            return reinterpret_cast<types::apis::libgui::v8_v12::SurfaceComposerClient__Transaction__Apply>(apis::libgui::SurfaceComposerClient::Transaction::Api.Apply);
        else if constexpr (13 <= descriptor.version)
            return reinterpret_cast<types::apis::libgui::v13_infinite::SurfaceComposerClient__Transaction__Apply>(apis::libgui::SurfaceComposerClient::Transaction::Api.Apply);
    }

    if constexpr ("SurfaceComposerClient::Constructor" == descriptor)
        return reinterpret_cast<types::apis::libgui::generic::SurfaceComposerClient__Constructor>(apis::libgui::SurfaceComposerClient::Api.Constructor);
    if constexpr ("SurfaceComposerClient::GetDefault" == descriptor)
        return reinterpret_cast<types::apis::libgui::generic::SurfaceComposerClient__GetDefault>(apis::libgui::SurfaceComposerClient::Api.GetDefault);
    if constexpr ("SurfaceComposerClient::CreateSurface" == descriptor) {
        if constexpr (5 <= descriptor.version && 7 >= descriptor.version)
            return reinterpret_cast<types::apis::libgui::v5_v7::SurfaceComposerClient__CreateSurface>(apis::libgui::SurfaceComposerClient::Api.CreateSurface);
        else if constexpr (8 <= descriptor.version && 9 >= descriptor.version)
            return reinterpret_cast<types::apis::libgui::v8_v9::SurfaceComposerClient__CreateSurface>(apis::libgui::SurfaceComposerClient::Api.CreateSurface);
        else if constexpr (10 == descriptor.version)
            return reinterpret_cast<types::apis::libgui::v10::SurfaceComposerClient__CreateSurface>(apis::libgui::SurfaceComposerClient::Api.CreateSurface);
        else if constexpr (11 == descriptor.version)
            return reinterpret_cast<types::apis::libgui::v11::SurfaceComposerClient__CreateSurface>(apis::libgui::SurfaceComposerClient::Api.CreateSurface);
        else if constexpr (12 <= descriptor.version && 13 >= descriptor.version)
            return reinterpret_cast<types::apis::libgui::v12_v13::SurfaceComposerClient__CreateSurface>(apis::libgui::SurfaceComposerClient::Api.CreateSurface);
        else if constexpr (14 <= descriptor.version)
            return reinterpret_cast<types::apis::libgui::v14_infinite::SurfaceComposerClient__CreateSurface>(apis::libgui::SurfaceComposerClient::Api.CreateSurface);
    }
    if constexpr ("SurfaceComposerClient::MirrorSurface" == descriptor)
        return reinterpret_cast<types::apis::libgui::generic::SurfaceComposerClient__MirrorSurface>(apis::libgui::SurfaceComposerClient::Api.MirrorSurface);
    if constexpr ("SurfaceComposerClient::GetBuiltInDisplay" == descriptor)
        return reinterpret_cast<types::apis::libgui::generic::SurfaceComposerClient__GetBuiltInDisplay__Static>(apis::libgui::SurfaceComposerClient::Api.GetBuiltInDisplay);
    if constexpr ("SurfaceComposerClient::GetInternalDisplayToken" == descriptor)
        return reinterpret_cast<types::apis::libgui::generic::SurfaceComposerClient__GetInternalDisplayToken__Static>(apis::libgui::SurfaceComposerClient::Api.GetInternalDisplayToken);
    if constexpr ("SurfaceComposerClient::GetPhysicalDisplayIds" == descriptor)
        return reinterpret_cast<types::apis::libgui::generic::SurfaceComposerClient__GetPhysicalDisplayIds__Static>(apis::libgui::SurfaceComposerClient::Api.GetPhysicalDisplayIds);
    if constexpr ("SurfaceComposerClient::GetPhysicalDisplayToken" == descriptor)
        return reinterpret_cast<types::apis::libgui::generic::SurfaceComposerClient__GetPhysicalDisplayToken__Static>(apis::libgui::SurfaceComposerClient::Api.GetPhysicalDisplayToken);
    if constexpr ("SurfaceComposerClient::GetDisplayState" == descriptor)
        return reinterpret_cast<types::apis::libgui::generic::SurfaceComposerClient__GetDisplayState__Static>(apis::libgui::SurfaceComposerClient::Api.GetDisplayState);
    if constexpr ("SurfaceComposerClient::GetDisplayInfo" == descriptor)
        return reinterpret_cast<types::apis::libgui::generic::SurfaceComposerClient__GetDisplayInfo__Static>(apis::libgui::SurfaceComposerClient::Api.GetDisplayInfo);
    if constexpr ("SurfaceComposerClient::OpenGlobalTransaction" == descriptor)
        return reinterpret_cast<types::apis::libgui::v5_v7::SurfaceComposerClient__OpenGlobalTransaction__Static>(apis::libgui::SurfaceComposerClient::Api.OpenGlobalTransaction);
    if constexpr ("SurfaceComposerClient::CloseGlobalTransaction" == descriptor)
        return reinterpret_cast<types::apis::libgui::v5_v7::SurfaceComposerClient__CloseGlobalTransaction__Static>(apis::libgui::SurfaceComposerClient::Api.CloseGlobalTransaction);
}

struct String8 {
    alignas(16) char data[1024]{};
    explicit String8(const char *const string) {
        if (auto fn = ApiInvoker<"String8::Constructor">()) fn(data, string);
    }
    ~String8() {
        if (auto fn = ApiInvoker<"String8::Destructor">()) fn(data);
    }
    operator void *() { return reinterpret_cast<void *>(data); }
};

struct LayerMetadata {
    alignas(16) char data[1024]{};
    LayerMetadata() {
        if (9 < SystemVersion) {
            if (auto fn = ApiInvoker<"LayerMetadata::Constructor@v10">()) fn(data);
        }
    }
    void SetInt32(types::MetadataType key, int32_t value) {
        if (9 < SystemVersion) {
            if (auto fn = ApiInvoker<"LayerMetadata::SetInt32@v10">()) fn(data, key, value);
        }
    }
    operator void *() {
        return (9 < SystemVersion) ? reinterpret_cast<void *>(data) : nullptr;
    }
};

struct Surface {};

struct SurfaceControl {
    void *data = nullptr;
    int32_t width = 0, height = 0;
    bool skipScreenshot = false;

    SurfaceControl() = default;
    SurfaceControl(void *d) : data(d) {}
    SurfaceControl(void *d, int32_t w, int32_t h, bool skip)
        : data(d), width(w), height(h), skipScreenshot(skip) {}

    operator bool() const { return nullptr != data; }

    operator types::StrongPointer<void> &() {
        static types::StrongPointer<void> result;
        result.pointer = data;
        return result;
    }

    Surface *GetSurface() {
        if (nullptr == data) return nullptr;
        auto fn = ApiInvoker<"SurfaceControl::GetSurface">();
        if (!fn) return nullptr;
        auto result = fn(data);
        if (!result.pointer) return nullptr;
        return reinterpret_cast<Surface *>(reinterpret_cast<size_t>(result.pointer) + sizeof(std::max_align_t) / 2);
    }

    void DisConnect() {
        if (nullptr == data) return;
        if (auto fn = ApiInvoker<"SurfaceControl::DisConnect">()) fn(data);
    }

    void SetLayer(int32_t z) {
        if (nullptr == data || 8 < SystemVersion) return;
        if (auto fn = ApiInvoker<"SurfaceControl::SetLayer@v8">()) fn(data, z);
    }

    void DestroySurface(Surface *surface) {
        if (nullptr == data || nullptr == surface) return;
        auto dec = ApiInvoker<"RefBase::DecStrong">();
        if (dec) dec(reinterpret_cast<Surface *>(reinterpret_cast<size_t>(surface) - sizeof(std::max_align_t) / 2), this);
        if (7 > SystemVersion) {
            if (auto sdc = ApiInvoker<"Surface::DisConnect@v6">())
                sdc(reinterpret_cast<Surface *>(reinterpret_cast<size_t>(surface) - sizeof(std::max_align_t) / 2), -1);
        } else {
            DisConnect();
        }
        if (dec) dec(data, this);
        data = nullptr;
    }
};

struct SurfaceComposerClientTransaction {
    alignas(16) char data[2048]{};

    SurfaceComposerClientTransaction() {
        if (12 > SystemVersion) {
            if (auto fn = ApiInvoker<"SurfaceComposerClient::Transaction::Constructor@v11">())
                fn(data, data);
        } else {
            if (auto fn = ApiInvoker<"SurfaceComposerClient::Transaction::Constructor@v12">())
                fn(data);
        }
    }

    void *SetLayer(types::StrongPointer<void> &sc, int32_t z) {
        if (auto fn = ApiInvoker<"SurfaceComposerClient::Transaction::SetLayer">())
            return fn(data, sc, z);
        return nullptr;
    }

    void *SetTrustedOverlay(types::StrongPointer<void> &sc, bool isTrusted) {
        if (auto fn = ApiInvoker<"SurfaceComposerClient::Transaction::SetTrustedOverlay">())
            return fn(data, sc, isTrusted);
        return nullptr;
    }

    void *SetFlags(types::StrongPointer<void> &sc, uint32_t flags, uint32_t mask) {
        if (auto fn = ApiInvoker<"SurfaceComposerClient::Transaction::SetFlags">())
            return fn(data, sc, flags, mask);
        return nullptr;
    }

    void *SetLayerStack(types::StrongPointer<void> &sc, uint32_t layerStack) {
        if (auto fn = ApiInvoker<"SurfaceComposerClient::Transaction::SetLayerStack">())
            return fn(data, sc, layerStack);
        return nullptr;
    }

    void Show(types::StrongPointer<void> &sc) {
        if (auto fn = ApiInvoker<"SurfaceComposerClient::Transaction::Show">()) fn(data, sc);
    }

    void Hide(types::StrongPointer<void> &sc) {
        if (auto fn = ApiInvoker<"SurfaceComposerClient::Transaction::Hide">()) fn(data, sc);
    }

    void Reparent(types::StrongPointer<void> &sc, types::StrongPointer<void> &newParent) {
        if (auto fn = ApiInvoker<"SurfaceComposerClient::Transaction::Reparent">()) fn(data, sc, newParent);
    }

    void SetMatrix(types::StrongPointer<void> &sc, float dsdx, float dtdx, float dsdy, float dtdy) {
        if (auto fn = ApiInvoker<"SurfaceComposerClient::Transaction::SetMatrix">()) fn(data, sc, dsdx, dtdx, dsdy, dtdy);
    }

    void SetPosition(types::StrongPointer<void> &sc, float x, float y) {
        if (auto fn = ApiInvoker<"SurfaceComposerClient::Transaction::SetPosition">()) fn(data, sc, x, y);
    }

    int32_t Apply(bool synchronous, bool oneWay) {
        if (13 > SystemVersion) {
            if (auto fn = ApiInvoker<"SurfaceComposerClient::Transaction::Apply@v12">())
                return fn(data, synchronous);
        } else {
            if (auto fn = ApiInvoker<"SurfaceComposerClient::Transaction::Apply@v13">())
                return fn(data, synchronous, oneWay);
            if (auto fn = ApiInvoker<"SurfaceComposerClient::Transaction::Apply@v12">())
                return fn(data, synchronous);
        }
        return -1;
    }
};

struct SurfaceComposerClient {
    alignas(16) char data[2048]{};
    void *activeClient = nullptr;

    SurfaceComposerClient() {
        auto ctor = ApiInvoker<"SurfaceComposerClient::Constructor">();
        auto inc = ApiInvoker<"RefBase::IncStrong">();
        if (ctor) {
            ctor(data);
            if (inc) inc(data, this);
            activeClient = data;
        } else if (auto gd = ApiInvoker<"SurfaceComposerClient::GetDefault">()) {
            auto sp = gd();
            activeClient = sp.get();
        }
    }

    bool Valid() const { return activeClient != nullptr; }

    SurfaceControl CreateSurface(const char *name, int32_t width, int32_t height,
                                 types::WindowFlags windowFlags = {}, bool skipScreenshot = false) {
        if (!activeClient) return {};
        static void *parentHandle = nullptr;
        parentHandle = nullptr;
        String8 windowName(name);
        types::PixelFormat pixelFormat = types::PixelFormat::RGBA_8888;
        LayerMetadata layerMetadata{};

        types::StrongPointer<void> result{};
        switch (SystemVersion) {
        case 5:
        case 6:
        case 7:
            result = ApiInvoker<"SurfaceComposerClient::CreateSurface@v7">()(
                activeClient, windowName, width, height, pixelFormat, windowFlags);
            break;
        case 8:
        case 9: {
            uint32_t windowType = skipScreenshot ? types::WINDOW_TYPE_DONT_SCREENSHOT : 0;
            result = ApiInvoker<"SurfaceComposerClient::CreateSurface@v9">()(
                activeClient, windowName, width, height, pixelFormat, windowFlags, parentHandle, windowType, 0);
            break;
        }
        case 10:
            if (skipScreenshot)
                layerMetadata.SetInt32(types::MetadataType::WINDOW_TYPE, types::WINDOW_TYPE_DONT_SCREENSHOT);
            result = ApiInvoker<"SurfaceComposerClient::CreateSurface@v10">()(
                activeClient, windowName, width, height, pixelFormat, windowFlags, parentHandle, layerMetadata);
            break;
        case 11:
            if (skipScreenshot)
                layerMetadata.SetInt32(types::MetadataType::WINDOW_TYPE, types::WINDOW_TYPE_DONT_SCREENSHOT);
            result = ApiInvoker<"SurfaceComposerClient::CreateSurface@v11">()(
                activeClient, windowName, width, height, pixelFormat, windowFlags, parentHandle, layerMetadata, nullptr);
            break;
        case 12:
        case 13: {
            using types::operator|=;
            if (skipScreenshot)
                windowFlags |= types::WindowFlags::eSkipScreenshot | types::WindowFlags::eSecure;
            result = ApiInvoker<"SurfaceComposerClient::CreateSurface@v13">()(
                activeClient, windowName, width, height, pixelFormat, windowFlags, &parentHandle, layerMetadata, nullptr);
            break;
        }
        default: {
            using types::operator|=;
            if (skipScreenshot)
                windowFlags |= types::WindowFlags::eSkipScreenshot | types::WindowFlags::eSecure;
            result = ApiInvoker<"SurfaceComposerClient::CreateSurface@v14">()(
                activeClient, windowName, width, height, pixelFormat, windowFlags, &parentHandle, layerMetadata, nullptr);
            break;
        }
        }

        if (!result.get()) {
            LogError("[-] CreateSurface failed (Android %zu)", SystemVersion);
            return {};
        }

        if (9 <= SystemVersion) {
            static SurfaceComposerClientTransaction transaction;
            if (12 <= SystemVersion) transaction.SetTrustedOverlay(result, true);
            transaction.SetLayer(result, INT_MAX - 1);
            transaction.Show(result);
            transaction.Apply(false, true);
        } else {
            if (auto openTx = ApiInvoker<"SurfaceComposerClient::OpenGlobalTransaction@v7">()) openTx();
            SurfaceControl{result.get()}.SetLayer(INT_MAX - 1);
            if (auto closeTx = ApiInvoker<"SurfaceComposerClient::CloseGlobalTransaction@v7">()) closeTx(false);
        }

        return {result.get(), width, height, skipScreenshot};
    }

    SurfaceControl MirrorSurface(SurfaceControl &surface, uint32_t layerStack) {
        using mirror_surfaces_t = std::pair<void *, void *>;
        constexpr auto MirrorSurfacesDeleter = [](mirror_surfaces_t *pair) {
            SurfaceControl fakeSurface;
            if (auto dc = ApiInvoker<"SurfaceControl::DisConnect@v14">()) dc(pair->first);
            if (auto dec = ApiInvoker<"RefBase::DecStrong">()) dec(pair->first, fakeSurface.data);
            if (auto dc = ApiInvoker<"SurfaceControl::DisConnect@v14">()) dc(pair->second);
            if (auto dec = ApiInvoker<"RefBase::DecStrong">()) dec(pair->second, fakeSurface.data);
            delete pair;
        };
        using mirror_surfaces_proxy_t = std::unique_ptr<mirror_surfaces_t, decltype(MirrorSurfacesDeleter)>;

        if (14 > compat::SystemVersion) return {};
        if (surface.skipScreenshot || 0 == surface.width || 0 == surface.height) return {};
        auto mirrorFn = ApiInvoker<"SurfaceComposerClient::MirrorSurface@v14">();
        if (!mirrorFn) return {};

        auto mirrorSurface = mirrorFn(activeClient, surface.data);
        if (nullptr == mirrorSurface.get()) return {};

        auto mirrorRootName = "MirrorRoot@" + std::to_string(layerStack);
        auto mirrorRootSurface = CreateSurface(mirrorRootName.data(), surface.width, surface.height, types::WindowFlags::eNoColorFill);
        if (!mirrorRootSurface) return {};

        static SurfaceComposerClientTransaction transaction;
        static std::vector<mirror_surfaces_proxy_t> mirrorSurfaces;

        transaction.SetLayer(mirrorRootSurface, INT_MAX - 1);
        transaction.SetLayerStack(mirrorRootSurface, layerStack);
        transaction.Apply(false, true);

        transaction.SetLayerStack(mirrorSurface, layerStack);
        transaction.Show(mirrorSurface);
        transaction.Reparent(mirrorSurface, mirrorRootSurface);
        transaction.Apply(false, true);

        mirrorSurfaces.emplace_back(new mirror_surfaces_t{mirrorSurface.get(), mirrorRootSurface.data}, MirrorSurfacesDeleter);
        return mirrorRootSurface;
    }

    void ZoomSurface(SurfaceControl &surface, float scaleX, float scaleY) {
        static SurfaceComposerClientTransaction transaction;
        transaction.SetMatrix(surface, scaleX, 0.f, 0.f, scaleY);
        transaction.Apply(false, true);
    }

    void MoveSurface(SurfaceControl &surface, float x, float y) {
        static SurfaceComposerClientTransaction transaction;
        transaction.SetPosition(surface, x, y);
        transaction.Apply(false, true);
    }

    bool GetDisplayInfo(types::ui::DisplayState *displayInfo) {
        if (!displayInfo) return false;
        types::StrongPointer<void> defaultDisplay{};

        if (9 >= SystemVersion) {
            if (auto fn = ApiInvoker<"SurfaceComposerClient::GetBuiltInDisplay@v9">())
                defaultDisplay = fn(types::ui::DisplayType::DisplayIdMain);
        } else {
            if (14 > SystemVersion) {
                if (auto fn = ApiInvoker<"SurfaceComposerClient::GetInternalDisplayToken@v13">())
                    defaultDisplay = fn();
            }
            if (!defaultDisplay.get()) {
                auto getIds = ApiInvoker<"SurfaceComposerClient::GetPhysicalDisplayIds@v14">();
                auto getTok = ApiInvoker<"SurfaceComposerClient::GetPhysicalDisplayToken@v14">();
                if (getIds && getTok) {
                    auto displayIds = getIds();
                    if (!displayIds.empty()) defaultDisplay = getTok(displayIds[0]);
                }
            }
        }

        if (nullptr == defaultDisplay.get()) return false;

        if (11 <= SystemVersion) {
            auto fn = ApiInvoker<"SurfaceComposerClient::GetDisplayState@v11">();
            if (fn && 0 == fn(defaultDisplay, displayInfo)) return true;
        }
        auto fnInfo = ApiInvoker<"SurfaceComposerClient::GetDisplayInfo@v10">();
        if (fnInfo) {
            types::ui::DisplayInfo realDisplayInfo{};
            if (0 == fnInfo(defaultDisplay, &realDisplayInfo)) {
                displayInfo->layerStackSpaceRect.width = static_cast<int32_t>(realDisplayInfo.w);
                displayInfo->layerStackSpaceRect.height = static_cast<int32_t>(realDisplayInfo.h);
                displayInfo->orientation = static_cast<types::ui::Rotation>(realDisplayInfo.orientation);
                return true;
            }
        }
        return false;
    }

    SurfaceComposerClientTransaction &GetDefaultTransaction() {
        static SurfaceComposerClientTransaction transaction;
        return transaction;
    }
};

} // namespace android::anative_window_creator::detail::compat

namespace android::anative_window_creator::detail {

struct ApiTableDescriptor {
    static auto GetDefaultDescriptors() {
        using namespace android::anative_window_creator::detail::types::apis;

        return std::make_pair(
            std::to_array({
                ApiDescriptor{5, UINT_MAX, &apis::libutils::RefBase::Api.IncStrong, "_ZNK7android7RefBase9incStrongEPKv", nullptr, true},
                ApiDescriptor{5, UINT_MAX, &apis::libutils::RefBase::Api.DecStrong, "_ZNK7android7RefBase9decStrongEPKv", nullptr, true},
                ApiDescriptor{5, UINT_MAX, &apis::libutils::String8::Api.Constructor, "_ZN7android7String8C2EPKc", "_ZN7android7String8C1EPKc", true},
                ApiDescriptor{5, UINT_MAX, &apis::libutils::String8::Api.Destructor, "_ZN7android7String8D2Ev", "_ZN7android7String8D1Ev", true},
            }),
            std::to_array({
                ApiDescriptor{10, 13, &apis::libgui::LayerMetadata::Api.Constructor, "_ZN7android13LayerMetadataC2Ev", "_ZN7android13LayerMetadataC1Ev", true},
                ApiDescriptor{14, UINT_MAX, &apis::libgui::LayerMetadata::Api.Constructor, "_ZN7android3gui13LayerMetadataC2Ev", "_ZN7android3gui13LayerMetadataC1Ev", true},
                ApiDescriptor{10, 13, &apis::libgui::LayerMetadata::Api.SetInt32, "_ZN7android13LayerMetadata8setInt32Eji", nullptr, false},
                ApiDescriptor{14, UINT_MAX, &apis::libgui::LayerMetadata::Api.SetInt32, "_ZN7android3gui13LayerMetadata8setInt32Eji", nullptr, false},

                ApiDescriptor{5, UINT_MAX, &apis::libgui::SurfaceComposerClient::Api.Constructor, "_ZN7android21SurfaceComposerClientC2Ev", "_ZN7android21SurfaceComposerClientC1Ev", false},
                ApiDescriptor{10, UINT_MAX, &apis::libgui::SurfaceComposerClient::Api.GetDefault, "_ZN7android21SurfaceComposerClient10getDefaultEv", nullptr, false},

                ApiDescriptor{5, 7, &apis::libgui::SurfaceComposerClient::Api.CreateSurface, "_ZN7android21SurfaceComposerClient13createSurfaceERKNS_7String8Ejjij", nullptr, true},
                ApiDescriptor{8, 8, &apis::libgui::SurfaceComposerClient::Api.CreateSurface, "_ZN7android21SurfaceComposerClient13createSurfaceERKNS_7String8EjjijPNS_14SurfaceControlEjj", nullptr, true},
                ApiDescriptor{9, 9, &apis::libgui::SurfaceComposerClient::Api.CreateSurface, "_ZN7android21SurfaceComposerClient13createSurfaceERKNS_7String8EjjijPNS_14SurfaceControlEii", nullptr, true},
                ApiDescriptor{10, 10, &apis::libgui::SurfaceComposerClient::Api.CreateSurface, "_ZN7android21SurfaceComposerClient13createSurfaceERKNS_7String8EjjijPNS_14SurfaceControlENS_13LayerMetadataE", nullptr, true},
                ApiDescriptor{11, 11, &apis::libgui::SurfaceComposerClient::Api.CreateSurface, "_ZN7android21SurfaceComposerClient13createSurfaceERKNS_7String8EjjijPNS_14SurfaceControlENS_13LayerMetadataEPj", nullptr, true},
                ApiDescriptor{12, 13, &apis::libgui::SurfaceComposerClient::Api.CreateSurface, "_ZN7android21SurfaceComposerClient13createSurfaceERKNS_7String8EjjijRKNS_2spINS_7IBinderEEENS_13LayerMetadataEPj", nullptr, true},
                ApiDescriptor{14, UINT_MAX, &apis::libgui::SurfaceComposerClient::Api.CreateSurface, "_ZN7android21SurfaceComposerClient13createSurfaceERKNS_7String8EjjiiRKNS_2spINS_7IBinderEEENS_3gui13LayerMetadataEPj", nullptr, true},

                ApiDescriptor{14, UINT_MAX, &apis::libgui::SurfaceComposerClient::Api.MirrorSurface, "_ZN7android21SurfaceComposerClient13mirrorSurfaceEPNS_14SurfaceControlE", nullptr, false},

                ApiDescriptor{5, 9, &apis::libgui::SurfaceComposerClient::Api.GetBuiltInDisplay, "_ZN7android21SurfaceComposerClient17getBuiltInDisplayEi", nullptr, false},
                ApiDescriptor{10, 13, &apis::libgui::SurfaceComposerClient::Api.GetInternalDisplayToken, "_ZN7android21SurfaceComposerClient23getInternalDisplayTokenEv", nullptr, false},
                ApiDescriptor{10, UINT_MAX, &apis::libgui::SurfaceComposerClient::Api.GetPhysicalDisplayIds, "_ZN7android21SurfaceComposerClient21getPhysicalDisplayIdsEv", nullptr, false},
                ApiDescriptor{12, UINT_MAX, &apis::libgui::SurfaceComposerClient::Api.GetPhysicalDisplayToken, "_ZN7android21SurfaceComposerClient23getPhysicalDisplayTokenENS_17PhysicalDisplayIdE", nullptr, false},

                ApiDescriptor{5, 11, &apis::libgui::SurfaceComposerClient::Api.GetDisplayInfo, "_ZN7android21SurfaceComposerClient14getDisplayInfoERKNS_2spINS_7IBinderEEEPNS_11DisplayInfoE", nullptr, false},
                ApiDescriptor{11, UINT_MAX, &apis::libgui::SurfaceComposerClient::Api.GetDisplayState, "_ZN7android21SurfaceComposerClient15getDisplayStateERKNS_2spINS_7IBinderEEEPNS_2ui12DisplayStateE", nullptr, false},

                ApiDescriptor{9, 11, &apis::libgui::SurfaceComposerClient::Transaction::Api.CopyConstructor, "_ZN7android21SurfaceComposerClient11TransactionC2ERKS1_", "_ZN7android21SurfaceComposerClient11TransactionC1ERKS1_", true},
                ApiDescriptor{12, UINT_MAX, &apis::libgui::SurfaceComposerClient::Transaction::Api.Constructor, "_ZN7android21SurfaceComposerClient11TransactionC2Ev", "_ZN7android21SurfaceComposerClient11TransactionC1Ev", true},
                ApiDescriptor{9, UINT_MAX, &apis::libgui::SurfaceComposerClient::Transaction::Api.SetLayer, "_ZN7android21SurfaceComposerClient11Transaction8setLayerERKNS_2spINS_14SurfaceControlEEEi", nullptr, true},
                ApiDescriptor{12, UINT_MAX, &apis::libgui::SurfaceComposerClient::Transaction::Api.SetTrustedOverlay, "_ZN7android21SurfaceComposerClient11Transaction17setTrustedOverlayERKNS_2spINS_14SurfaceControlEEEb", nullptr, false},
                ApiDescriptor{9, UINT_MAX, &apis::libgui::SurfaceComposerClient::Transaction::Api.SetFlags, "_ZN7android21SurfaceComposerClient11Transaction8setFlagsERKNS_2spINS_14SurfaceControlEEEjj", nullptr, false},

                ApiDescriptor{9, 12, &apis::libgui::SurfaceComposerClient::Transaction::Api.Apply, "_ZN7android21SurfaceComposerClient11Transaction5applyEb", nullptr, true},
                ApiDescriptor{13, UINT_MAX, &apis::libgui::SurfaceComposerClient::Transaction::Api.Apply, "_ZN7android21SurfaceComposerClient11Transaction5applyEbb", "_ZN7android21SurfaceComposerClient11Transaction5applyEb", true},

                ApiDescriptor{13, UINT_MAX, &apis::libgui::SurfaceComposerClient::Transaction::Api.SetLayerStack, "_ZN7android21SurfaceComposerClient11Transaction13setLayerStackERKNS_2spINS_14SurfaceControlEEENS_2ui10LayerStackE", nullptr, false},
                ApiDescriptor{9, UINT_MAX, &apis::libgui::SurfaceComposerClient::Transaction::Api.Show, "_ZN7android21SurfaceComposerClient11Transaction4showERKNS_2spINS_14SurfaceControlEEE", nullptr, false},
                ApiDescriptor{9, UINT_MAX, &apis::libgui::SurfaceComposerClient::Transaction::Api.Hide, "_ZN7android21SurfaceComposerClient11Transaction4hideERKNS_2spINS_14SurfaceControlEEE", nullptr, false},
                ApiDescriptor{12, UINT_MAX, &apis::libgui::SurfaceComposerClient::Transaction::Api.Reparent, "_ZN7android21SurfaceComposerClient11Transaction8reparentERKNS_2spINS_14SurfaceControlEEES6_", nullptr, false},

                ApiDescriptor{9, UINT_MAX, &apis::libgui::SurfaceComposerClient::Transaction::Api.SetMatrix, "_ZN7android21SurfaceComposerClient11Transaction9setMatrixERKNS_2spINS_14SurfaceControlEEEffff", nullptr, false},
                ApiDescriptor{9, UINT_MAX, &apis::libgui::SurfaceComposerClient::Transaction::Api.SetPosition, "_ZN7android21SurfaceComposerClient11Transaction11setPositionERKNS_2spINS_14SurfaceControlEEEff", nullptr, false},

                ApiDescriptor{5, 8, &apis::libgui::SurfaceComposerClient::Api.OpenGlobalTransaction, "_ZN7android21SurfaceComposerClient21openGlobalTransactionEv", nullptr, false},
                ApiDescriptor{5, 8, &apis::libgui::SurfaceComposerClient::Api.CloseGlobalTransaction, "_ZN7android21SurfaceComposerClient22closeGlobalTransactionEb", nullptr, false},

                ApiDescriptor{5, 11, &apis::libgui::SurfaceControl::Api.GetSurface, "_ZNK7android14SurfaceControl10getSurfaceEv", "_ZN7android14SurfaceControl10getSurfaceEv", true},
                ApiDescriptor{12, UINT_MAX, &apis::libgui::SurfaceControl::Api.GetSurface, "_ZN7android14SurfaceControl10getSurfaceEv", "_ZNK7android14SurfaceControl10getSurfaceEv", true},

                ApiDescriptor{5, 7, &apis::libgui::Surface::Api.DisConnect, "_ZN7android7Surface10disconnectEi", nullptr, false},
                ApiDescriptor{7, UINT_MAX, &apis::libgui::SurfaceControl::Api.DisConnect, "_ZN7android14SurfaceControl10disconnectEv", nullptr, false},

                ApiDescriptor{5, 5, &apis::libgui::SurfaceControl::Api.SetLayer, "_ZN7android14SurfaceControl8setLayerEi", nullptr, false},
                ApiDescriptor{6, 7, &apis::libgui::SurfaceControl::Api.SetLayer, "_ZN7android14SurfaceControl8setLayerEj", nullptr, false},
                ApiDescriptor{8, 8, &apis::libgui::SurfaceControl::Api.SetLayer, "_ZN7android14SurfaceControl8setLayerEi", nullptr, false},
            }));
    }
};

struct ApiResolver {
    struct ResolverImpl {
        void *(*Open)(const char *filename, int flag);
        void *(*Resolve)(void *handle, const char *symbol);
        int (*Close)(void *handle);

        ResolverImpl() : Open(dlopen), Resolve(dlsym), Close(dlclose) {}
        ResolverImpl(decltype(Open) open, decltype(Resolve) resolve, decltype(Close) close)
            : Open(open), Resolve(resolve), Close(close) {}
    };

    static size_t DetectAndroidVersion() {
        char ver[64] = {0};
        __system_property_get("ro.build.version.release", ver);
        if (ver[0] >= '0' && ver[0] <= '9') {
            int v = atoi(ver);
            if (v >= 5) return static_cast<size_t>(v);
        }
        char sdkBuf[16] = {0};
        __system_property_get("ro.build.version.sdk", sdkBuf);
        const int sdk = atoi(sdkBuf);
        if (sdk >= 36) return 16;
        if (sdk >= 35) return 15;
        if (sdk >= 34) return 14;
        if (sdk >= 33) return 13;
        if (sdk >= 31) return 12;
        if (sdk >= 30) return 11;
        if (sdk >= 29) return 10;
        if (sdk >= 28) return 9;
        if (sdk >= 26) return 8;
        if (sdk >= 24) return 7;
        return 13;
    }

    static bool Resolve(const ResolverImpl &resolver = {}) {
        static int state = -1; // -1=uninit, 0=failed, 1=ok
        if (state >= 0) return state == 1;

        compat::SystemVersion = DetectAndroidVersion();
        if (compat::SupportedMinVersion > compat::SystemVersion) {
            LogError("[!] Unsupported system version: %zu", compat::SystemVersion);
            state = 0;
            return false;
        }
        LogInfo("[*] Resolving libgui symbols for Android %zu", compat::SystemVersion);

#ifdef __LP64__
        void *libgui = resolver.Open("/system/lib64/libgui.so", RTLD_LAZY);
        void *libutils = resolver.Open("/system/lib64/libutils.so", RTLD_LAZY);
#else
        void *libgui = resolver.Open("/system/lib/libgui.so", RTLD_LAZY);
        void *libutils = resolver.Open("/system/lib/libutils.so", RTLD_LAZY);
#endif
        if (!libgui) libgui = resolver.Open("libgui.so", RTLD_LAZY);
        if (!libutils) libutils = resolver.Open("libutils.so", RTLD_LAZY);

        if (nullptr == libgui || nullptr == libutils) {
            LogError("[!] Failed to open libgui.so (%p) or libutils.so (%p)", libgui, libutils);
            if (libgui) resolver.Close(libgui);
            if (libutils) resolver.Close(libutils);
            state = 0;
            return false;
        }

        bool allOk = true;
        const auto &[libutilsApis, libguiApis] = ApiTableDescriptor::GetDefaultDescriptors();

        for (const auto &d : libutilsApis) {
            if (!d.IsSupported(compat::SystemVersion)) continue;
            void *sym = resolver.Resolve(libutils, d.apiSignature);
            if (!sym && d.altSignature) sym = resolver.Resolve(libutils, d.altSignature);
            *d.storeToTarget = sym;
            if (!sym && d.required) {
                LogError("[!] Android %zu [libutils] missing: %s", compat::SystemVersion, d.apiSignature);
                allOk = false;
            }
        }

        for (const auto &d : libguiApis) {
            if (!d.IsSupported(compat::SystemVersion)) continue;
            void *sym = resolver.Resolve(libgui, d.apiSignature);
            if (!sym && d.altSignature) sym = resolver.Resolve(libgui, d.altSignature);
            *d.storeToTarget = sym;
            if (!sym && d.required) {
                LogError("[!] Android %zu [libgui] missing: %s", compat::SystemVersion, d.apiSignature);
                allOk = false;
            }
        }

        if (!apis::libgui::SurfaceComposerClient::Api.Constructor &&
            !apis::libgui::SurfaceComposerClient::Api.GetDefault) {
            LogError("[!] Android %zu missing both SurfaceComposerClient ctor and getDefault", compat::SystemVersion);
            allOk = false;
        }

        resolver.Close(libutils);
        resolver.Close(libgui);
        state = allOk ? 1 : 0;
        if (allOk) LogInfo("[+] Android %zu libgui ready", compat::SystemVersion);
        return allOk;
    }
};

struct DumpDisplayInfo {
    std::string uniqueId;
    uint32_t currentLayerStack = 0;
    struct {
        int32_t left = 0, top = 0, right = 0, bottom = 0;
    } currentLayerStackRect;

    static bool MakeFromRawDumpInfo(const std::string_view &uniqueId,
                                    const std::string_view &currentLayerStack,
                                    const std::string_view &currentLayerStackRect,
                                    DumpDisplayInfo &out) {
        out.uniqueId = std::string{uniqueId};
        out.currentLayerStack = static_cast<uint32_t>(strtoul(std::string{currentLayerStack}.c_str(), nullptr, 10));
        auto leftPos = currentLayerStackRect.find("(");
        if (leftPos == std::string_view::npos) return false;
        leftPos += 1;
        auto topPos = currentLayerStackRect.find(", ", leftPos);
        auto rightPos = currentLayerStackRect.find(" - ", topPos + 2);
        auto bottomPos = currentLayerStackRect.find(", ", rightPos + 3);
        auto endPos = currentLayerStackRect.find(")", bottomPos + 2);
        if (topPos == std::string_view::npos || rightPos == std::string_view::npos ||
            bottomPos == std::string_view::npos || endPos == std::string_view::npos)
            return false;

        out.currentLayerStackRect.left = atoi(std::string{currentLayerStackRect.substr(leftPos, topPos - leftPos)}.c_str());
        out.currentLayerStackRect.top = atoi(std::string{currentLayerStackRect.substr(topPos + 2, rightPos - (topPos + 2))}.c_str());
        out.currentLayerStackRect.right = atoi(std::string{currentLayerStackRect.substr(rightPos + 3, bottomPos - (rightPos + 3))}.c_str());
        out.currentLayerStackRect.bottom = atoi(std::string{currentLayerStackRect.substr(bottomPos + 2, endPos - (bottomPos + 2))}.c_str());
        return true;
    }
};

struct MirrorLayerTransform {
    bool isAspectRatioSimilar = true;
    float widthScale = 1.0f;
    float heightScale = 1.0f;
    float offsetX = 0.0f;
    float offsetY = 0.0f;
};

inline std::vector<DumpDisplayInfo> ParseDumpDisplayInfo(const std::string_view &dumpDisplayInfo) {
    constexpr auto SubStringView = [](const std::string_view &str, std::string_view start, std::string_view end, size_t startOffset) -> std::string_view {
        auto startIt = str.find(start, startOffset);
        if (std::string_view::npos == startIt) return {};
        auto endIt = str.find(end, startIt + start.size());
        if (std::string_view::npos == endIt) return {};
        return str.substr(startIt + start.size(), endIt - startIt - start.size());
    };

    std::vector<DumpDisplayInfo> result;
    size_t it = 0;
    while (std::string_view::npos != (it = dumpDisplayInfo.find("DisplayDeviceInfo", it))) {
        auto uniqueId = SubStringView(dumpDisplayInfo, "mUniqueId=", "\n", it);
        auto currentLayerStack = SubStringView(dumpDisplayInfo, "mCurrentLayerStack=", "\n", it);
        auto currentLayerStackRect = SubStringView(dumpDisplayInfo, "mCurrentLayerStackRect=", "\n", it);
        it += 17;
        if (currentLayerStack.empty() || "-1" == currentLayerStack) continue;
        DumpDisplayInfo info;
        if (DumpDisplayInfo::MakeFromRawDumpInfo(uniqueId, currentLayerStack, currentLayerStackRect, info))
            result.push_back(std::move(info));
    }
    return result;
}

inline MirrorLayerTransform CalcMirrorLayerTransform(float targetWidth, float targetHeight,
                                                     float sourceWidth, float sourceHeight,
                                                     float epsilon = 0.002f) {
    if (0.f == targetHeight || 0.f == sourceHeight) return {};
    MirrorLayerTransform result{
        .isAspectRatioSimilar = std::abs(targetWidth / targetHeight - sourceWidth / sourceHeight) < epsilon,
        .widthScale = sourceWidth / targetWidth,
        .heightScale = sourceHeight / targetHeight,
    };
    if (result.isAspectRatioSimilar) return result;
    if (result.widthScale > result.heightScale) {
        result.offsetX = (sourceWidth - targetWidth * result.heightScale) / 2.f;
        result.widthScale = result.heightScale;
    } else {
        result.offsetY = (sourceHeight - targetHeight * result.widthScale) / 2.f;
        result.heightScale = result.widthScale;
    }
    return result;
}

} // namespace android::anative_window_creator::detail

namespace android {

class ANativeWindowCreator {
public:
    struct DisplayInfo {
        int32_t theta = 0;
        int32_t width = 0;
        int32_t height = 0;
    };

    struct CreateOptions {
        const char *name = "AImGui";
        int32_t width = 0;
        int32_t height = 0;
        bool skipScreenshot = false;
    };

    static bool Init() {
        return anative_window_creator::detail::ApiResolver::Resolve();
    }

    static anative_window_creator::detail::compat::SurfaceComposerClient &GetComposerInstance() {
        anative_window_creator::detail::ApiResolver::Resolve();
        static anative_window_creator::detail::compat::SurfaceComposerClient surfaceComposerClient;
        return surfaceComposerClient;
    }

    static DisplayInfo GetDisplayInfo() {
        if (!Init()) return {};
        auto &scc = GetComposerInstance();
        if (!scc.Valid()) return {};
        anative_window_creator::detail::types::ui::DisplayState displayInfo{};
        if (!scc.GetDisplayInfo(&displayInfo)) return {};
        return DisplayInfo{
            .theta = 90 * static_cast<int32_t>(displayInfo.orientation),
            .width = displayInfo.layerStackSpaceRect.width,
            .height = displayInfo.layerStackSpaceRect.height,
        };
    }

    static ANativeWindow *Create() {
        CreateOptions opts{};
        return Create(opts);
    }

    static ANativeWindow *Create(const CreateOptions &options) {
        if (!Init()) return nullptr;
        auto &scc = GetComposerInstance();
        if (!scc.Valid()) return nullptr;

        int32_t width = options.width;
        int32_t height = options.height;
        if (0 == width || 0 == height) {
            anative_window_creator::detail::types::ui::DisplayState displayInfo{};
            if (scc.GetDisplayInfo(&displayInfo)) {
                width = displayInfo.layerStackSpaceRect.width;
                height = displayInfo.layerStackSpaceRect.height;
            }
        }
        if (width <= 0 || height <= 0) return nullptr;

        auto surfaceControl = scc.CreateSurface(
            options.name ? options.name : "SurfaceOverlay",
            width, height, {}, options.skipScreenshot);
        if (!surfaceControl) return nullptr;

        auto nativeWindow = reinterpret_cast<ANativeWindow *>(surfaceControl.GetSurface());
        if (!nativeWindow) return nullptr;

        m_cachedSurfaceControl.emplace(nativeWindow, std::move(surfaceControl));
        return nativeWindow;
    }

    static bool SetSkipScreenshot(ANativeWindow *nativeWindow, bool skip) {
        auto it = m_cachedSurfaceControl.find(nativeWindow);
        if (it == m_cachedSurfaceControl.end()) return false;
        if (9 > anative_window_creator::detail::compat::SystemVersion) return false;
        auto &sc = it->second;
        sc.skipScreenshot = skip;
        using anative_window_creator::detail::types::WindowFlags;
        const uint32_t mask = static_cast<uint32_t>(WindowFlags::eSecure) |
                              (anative_window_creator::detail::compat::SystemVersion >= 12
                                   ? static_cast<uint32_t>(WindowFlags::eSkipScreenshot)
                                   : 0u);
        auto &txn = GetComposerInstance().GetDefaultTransaction();
        if (!txn.SetFlags(sc, skip ? mask : 0u, mask)) return false;
        return txn.Apply(false, true) == 0;
    }

    static void Destroy(ANativeWindow *nativeWindow) {
        auto it = m_cachedSurfaceControl.find(nativeWindow);
        if (it == m_cachedSurfaceControl.end()) return;
        it->second.DestroySurface(reinterpret_cast<anative_window_creator::detail::compat::Surface *>(nativeWindow));
        m_cachedSurfaceControl.erase(it);
    }

    static void ProcessMirrorDisplay() {
        static std::chrono::steady_clock::time_point lastTime{};
        if (14 > anative_window_creator::detail::compat::SystemVersion) return;
        if (std::chrono::steady_clock::now() - lastTime < std::chrono::seconds(1)) return;

        static std::vector<anative_window_creator::detail::compat::SurfaceControl *> surfacesNeedToMirror;
        surfacesNeedToMirror.clear();
        for (auto &[_, surfaceControl] : m_cachedSurfaceControl) {
            if (!surfaceControl.skipScreenshot) surfacesNeedToMirror.push_back(&surfaceControl);
        }
        if (surfacesNeedToMirror.empty()) return;

        auto pipe = popen("dumpsys display 2>/dev/null", "r");
        if (!pipe) return;
        char buffer[512]{};
        std::string dumpDisplayResult;
        while (fgets(buffer, sizeof(buffer), pipe) != nullptr) dumpDisplayResult += buffer;
        pclose(pipe);

        static std::unordered_map<uint32_t, std::vector<anative_window_creator::detail::compat::SurfaceControl>> cachedMirrorSurfaces;
        static std::unordered_set<uint32_t> cachedScales;

        auto dumpDisplayInfos = anative_window_creator::detail::ParseDumpDisplayInfo(dumpDisplayResult);
        for (auto &displayInfo : dumpDisplayInfos) {
            static int32_t builtinW = -1, builtinH = -1;
            if (0 == displayInfo.currentLayerStack) {
                builtinW = displayInfo.currentLayerStackRect.right;
                builtinH = displayInfo.currentLayerStackRect.bottom;
                continue;
            }
            if (!cachedMirrorSurfaces.contains(displayInfo.currentLayerStack)) {
                for (auto surfaceControl : surfacesNeedToMirror) {
                    auto mirrorLayer = GetComposerInstance().MirrorSurface(*surfaceControl, displayInfo.currentLayerStack);
                    if (mirrorLayer) cachedMirrorSurfaces[displayInfo.currentLayerStack].emplace_back(std::move(mirrorLayer));
                }
            }
            if (-1 != builtinW && -1 != builtinH && cachedMirrorSurfaces.contains(displayInfo.currentLayerStack)) {
                if ((displayInfo.currentLayerStackRect.right != builtinW ||
                     displayInfo.currentLayerStackRect.bottom != builtinH) &&
                    !cachedScales.contains(displayInfo.currentLayerStack)) {
                    auto &scc = GetComposerInstance();
                    auto &layers = cachedMirrorSurfaces.at(displayInfo.currentLayerStack);
                    auto tf = anative_window_creator::detail::CalcMirrorLayerTransform(
                        (float)builtinW, (float)builtinH,
                        (float)displayInfo.currentLayerStackRect.right,
                        (float)displayInfo.currentLayerStackRect.bottom);
                    for (auto &ml : layers) {
                        scc.ZoomSurface(ml, tf.widthScale, tf.heightScale);
                        if (!tf.isAspectRatioSimilar) scc.MoveSurface(ml, tf.offsetX, tf.offsetY);
                        cachedScales.emplace(displayInfo.currentLayerStack);
                    }
                }
            }
        }
        lastTime = std::chrono::steady_clock::now();
    }

private:
    inline static std::unordered_map<ANativeWindow *, anative_window_creator::detail::compat::SurfaceControl> m_cachedSurfaceControl;
};

} // namespace android

#if LOGTAG_DEFINED
#undef LOGTAG
#undef LOGTAG_DEFINED
#endif

#if LogInfo_DEFINED
#undef LogInfo
#undef LogDebug
#undef LogError
#undef LogInfo_DEFINED
#endif

#endif // !A_NATIVE_WINDOW_CREATOR_H
