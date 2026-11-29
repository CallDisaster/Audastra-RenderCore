// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 CallDisaster
#include "War3RenderCore/Legacy/RenderPluginSunShadows.h"
#include <cstring>
#include <iostream>
#include <stdexcept>

namespace {
// 冻结旧前缀：太阳阴影的两个入口只能接在视口光照的 48 个函数之后，旧入口偏移不变。
static_assert(offsetof(War3RenderPluginApiV2, getViewportLightingCapabilities) == 8 + 46 * sizeof(void (*)()));
static_assert(offsetof(War3RenderPluginApiV2, setCameraProjection) == 8 + 47 * sizeof(void (*)()));
static_assert(offsetof(War3RenderPluginApiV2, setSunShadows) == 8 + 48 * sizeof(void (*)()));
static_assert(offsetof(War3RenderPluginApiV2, getSunShadowStatus) == 8 + 49 * sizeof(void (*)()));
static_assert(sizeof(War3RenderPluginApiV2) >= 8 + 50 * sizeof(void (*)())); // 之后的尾部由各自的合同测试冻结
// 能力位与已有三位不重叠。
static_assert(WAR3_RENDER_VIEWPORT_CAP_SUN_SHADOWS == 8u);
static_assert((WAR3_RENDER_VIEWPORT_CAP_SUN_SHADOWS & (WAR3_RENDER_VIEWPORT_CAP_PROJECTION
    | WAR3_RENDER_VIEWPORT_CAP_TERRAIN_GRID_UNLIT | WAR3_RENDER_VIEWPORT_CAP_INSTANCE_ATTRIBUTES)) == 0u);
static_assert((WAR3_RENDER_SUN_SHADOWS_DRAWN | WAR3_RENDER_SUN_SHADOWS_GPU_TIME | WAR3_RENDER_SUN_SHADOWS_LINEAR_COMPARE
    | WAR3_RENDER_SUN_SHADOWS_OBLIQUE | WAR3_RENDER_SUN_SHADOWS_GROUND_HINT | WAR3_RENDER_SUN_SHADOWS_UNSUPPORTED) == 63u);
// 设置与状态的字段偏移（宿主按偏移填写，插件按偏移读）。
static_assert(offsetof(War3RenderSunShadowsV2, castDirection) == 8 && offsetof(War3RenderSunShadowsV2, fallbackDirection) == 20);
static_assert(offsetof(War3RenderSunShadowsV2, shadowStrength) == 32 && offsetof(War3RenderSunShadowsV2, shadowTint) == 36);
static_assert(offsetof(War3RenderSunShadowsV2, cascadeCount) == 48 && offsetof(War3RenderSunShadowsV2, maxDistance) == 52);
static_assert(offsetof(War3RenderSunShadowsV2, debugMode) == 64 && offsetof(War3RenderSunShadowsV2, shadowResolution) == 68);
static_assert(offsetof(War3RenderSunShadowsV2, groundHintZ) == 72 && offsetof(War3RenderSunShadowsV2, groundHintValid) == 76);
static_assert(offsetof(War3RenderSunShadowsV2, reserved) == 80);
static_assert(offsetof(War3RenderSunShadowStatusV2, frameCount) == 8 && offsetof(War3RenderSunShadowStatusV2, settingsRevision) == 16);
static_assert(offsetof(War3RenderSunShadowStatusV2, splitFar) == 40 && offsetof(War3RenderSunShadowStatusV2, obliqueZ0) == 60);
static_assert(offsetof(War3RenderSunShadowStatusV2, lightDirection) == 64 && offsetof(War3RenderSunShadowStatusV2, receiverGpuNs) == 88);

void Check(bool value, const char* message) {
    if (!value) throw std::runtime_error(message);
}

// 宿主探测尾部的写法：先核表容量，再核两个指针非空；只到 setCameraProjection 的表必须判为不支持。
bool HasSunShadows(const War3RenderPluginApiV2& api) {
    return api.structSize >= offsetof(War3RenderPluginApiV2, getSunShadowStatus) + sizeof(api.getSunShadowStatus)
        && api.setSunShadows && api.getSunShadowStatus;
}
}

int main() {
    try {
        War3RenderPluginApiV2 legacy{};
        legacy.structSize = static_cast<std::uint32_t>(offsetof(War3RenderPluginApiV2, setSunShadows));
        legacy.apiVersion = WAR3_RENDER_PLUGIN_API_V2;
        Check(!HasSunShadows(legacy), "a table that ends at the viewport lighting tail must not offer sun shadows");

        // 宿主按 WarVK 默认值填的一份设置：字段落在约定偏移上。
        War3RenderSunShadowsV2 settings{};
        settings.structSize = sizeof(settings);
        settings.enabled = 1;
        settings.castDirection[2] = -1.0f; settings.fallbackDirection[2] = -1.0f;
        settings.shadowStrength = 0.6f;
        settings.shadowTint[0] = settings.shadowTint[1] = settings.shadowTint[2] = 1.0f;
        settings.cascadeCount = 4; settings.maxDistance = 4000.0f;
        settings.receiverBias = 0.0004f; settings.cascadeBlendRange = 120.0f;
        settings.groundHintZ = 128.0f; settings.groundHintValid = 1;
        unsigned char bytes[sizeof(settings)];
        std::memcpy(bytes, &settings, sizeof(settings));
        float hint = 0.0f;
        std::memcpy(&hint, bytes + 72, sizeof(hint));
        Check(settings.structSize == 88 && hint == 128.0f, "settings layout");
        std::cout << "sun shadows contract passed\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
