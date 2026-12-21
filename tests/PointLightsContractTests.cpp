// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 CallDisaster
#include "War3RenderCore/Legacy/RenderPluginPointLights.h"
#include <cstring>
#include <iostream>
#include <stdexcept>

namespace {
// 冻结旧前缀：点光的两个入口只能接在地表光之后，旧入口偏移不变。
static_assert(offsetof(War3RenderPluginApiV2, getSunShadowStatus) == 8 + 49 * sizeof(void (*)()));
static_assert(offsetof(War3RenderPluginApiV2, setTerrainLight) == 8 + 50 * sizeof(void (*)()));
static_assert(offsetof(War3RenderPluginApiV2, setPointLights) == 8 + 51 * sizeof(void (*)()));
static_assert(offsetof(War3RenderPluginApiV2, getPointLightStatus) == 8 + 52 * sizeof(void (*)()));
static_assert(sizeof(War3RenderPluginApiV2) >= 8 + 53 * sizeof(void (*)())); // 之后的尾部由各自的合同测试冻结
// 能力位与已有五位不重叠。
static_assert(WAR3_RENDER_VIEWPORT_CAP_POINT_LIGHTS == 32u);
static_assert((WAR3_RENDER_VIEWPORT_CAP_POINT_LIGHTS & (WAR3_RENDER_VIEWPORT_CAP_PROJECTION
    | WAR3_RENDER_VIEWPORT_CAP_TERRAIN_GRID_UNLIT | WAR3_RENDER_VIEWPORT_CAP_INSTANCE_ATTRIBUTES
    | WAR3_RENDER_VIEWPORT_CAP_SUN_SHADOWS | WAR3_RENDER_VIEWPORT_CAP_TERRAIN_LIGHT)) == 0u);
// 设置与状态的位各不相同。
static_assert((WAR3_RENDER_POINT_LIGHTS_ENABLED | WAR3_RENDER_POINT_LIGHTS_SHADOWS) == 3u);
static_assert((WAR3_RENDER_POINT_LIGHTS_DRAWN | WAR3_RENDER_POINT_LIGHTS_SHADOW_DRAWN | WAR3_RENDER_POINT_LIGHTS_GPU_TIME
    | WAR3_RENDER_POINT_LIGHTS_UNSUPPORTED | WAR3_RENDER_POINT_LIGHTS_RESOLUTION_REDUCED) == 31u);
static_assert(WAR3_RENDER_POINT_LIGHT_MAX == 16u);

void Check(bool value, const char* message) {
    if (!value) throw std::runtime_error(message);
}

// 宿主探测尾部的写法：两个入口分别核表容量与指针非空；只到 setTerrainLight 的表必须判为不支持。
bool HasPointLights(const War3RenderPluginApiV2& api) {
    return api.structSize >= offsetof(War3RenderPluginApiV2, setPointLights) + sizeof(api.setPointLights) && api.setPointLights
        && api.structSize >= offsetof(War3RenderPluginApiV2, getPointLightStatus) + sizeof(api.getPointLightStatus)
        && api.getPointLightStatus;
}

std::int32_t WAR3_RENDER_CALL SetStub(War3RendererHandle, const War3RenderPointLightsV2*) { return 0; }
std::int32_t WAR3_RENDER_CALL StatusStub(War3RendererHandle, War3RenderPointLightStatusV2*) { return 0; }
}

int main() {
    try {
        War3RenderPluginApiV2 legacy{};
        legacy.structSize = static_cast<std::uint32_t>(offsetof(War3RenderPluginApiV2, setPointLights));
        legacy.apiVersion = WAR3_RENDER_PLUGIN_API_V2;
        legacy.setPointLights = SetStub;
        legacy.getPointLightStatus = StatusStub;
        Check(!HasPointLights(legacy), "a table that ends at the terrain light tail must not offer point lights");
        War3RenderPluginApiV2 half = legacy;
        half.structSize = static_cast<std::uint32_t>(offsetof(War3RenderPluginApiV2, getPointLightStatus));
        Check(!HasPointLights(half), "a table without the status entry must not offer point lights");
        War3RenderPluginApiV2 full = legacy;
        full.structSize = sizeof(full);
        Check(HasPointLights(full), "a full table with both entries offers point lights");
        full.getPointLightStatus = nullptr;
        Check(!HasPointLights(full), "a null status entry must not offer point lights");

        // 宿主按 WarVK 灯表填的一份：一盏投影灯在第二项，字段落在约定偏移上。
        War3RenderPointLightsV2 lights{};
        lights.structSize = sizeof(lights);
        lights.count = 2;
        lights.flags = WAR3_RENDER_POINT_LIGHTS_ENABLED | WAR3_RENDER_POINT_LIGHTS_SHADOWS;
        lights.shadowResolution = 1024;
        lights.shadowBias = 0.0625f;
        lights.shadowMaxLights = 1;
        lights.lights[1].position[2] = 256.0f;
        lights.lights[1].range = 600.0f;
        lights.lights[1].color[0] = lights.lights[1].color[1] = lights.lights[1].color[2] = 1.0f;
        lights.lights[1].intensity = 1.5f;
        lights.lights[1].shadowIntensity = 0.5f; // 接口接受 0..1 的小数
        unsigned char bytes[sizeof(lights)];
        std::memcpy(bytes, &lights, sizeof(lights));
        std::uint32_t resolution = 0;
        float bias = 0.0f, z = 0.0f, shadow = 0.0f;
        std::memcpy(&resolution, bytes + 12, sizeof(resolution));
        std::memcpy(&bias, bytes + 16, sizeof(bias));
        std::memcpy(&z, bytes + 32 + 48 + 8, sizeof(z));
        std::memcpy(&shadow, bytes + 32 + 48 + 32, sizeof(shadow));
        Check(lights.structSize == 800 && resolution == 1024 && bias == 0.0625f && z == 256.0f && shadow == 0.5f, "point lights layout");

        War3RenderPointLightStatusV2 status{};
        status.structSize = sizeof(status);
        status.flags = WAR3_RENDER_POINT_LIGHTS_DRAWN | WAR3_RENDER_POINT_LIGHTS_RESOLUTION_REDUCED;
        status.shadowResolution = 512;
        status.casterGpuNs = 0x0123456789abcdefull;
        unsigned char statusBytes[sizeof(status)];
        std::memcpy(statusBytes, &status, sizeof(status));
        std::uint32_t side = 0;
        std::uint64_t ns = 0;
        std::memcpy(&side, statusBytes + 32, sizeof(side));
        std::memcpy(&ns, statusBytes + 40, sizeof(ns));
        Check(status.structSize == 48 && side == 512 && ns == 0x0123456789abcdefull, "point light status layout");
        std::cout << "point lights contract passed\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
