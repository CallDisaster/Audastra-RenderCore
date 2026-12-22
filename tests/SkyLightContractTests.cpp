// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 CallDisaster
#include "War3RenderCore/Legacy/RenderPluginSkyLight.h"
#include <cstring>
#include <iostream>
#include <stdexcept>

namespace {
// 冻结旧前缀：天空光的入口只能接在点光之后，旧入口偏移不变。
static_assert(offsetof(War3RenderPluginApiV2, setTerrainLight) == 8 + 50 * sizeof(void (*)()));
static_assert(offsetof(War3RenderPluginApiV2, setPointLights) == 8 + 51 * sizeof(void (*)()));
static_assert(offsetof(War3RenderPluginApiV2, getPointLightStatus) == 8 + 52 * sizeof(void (*)()));
static_assert(offsetof(War3RenderPluginApiV2, setSkyLight) == 8 + 53 * sizeof(void (*)()));
static_assert(sizeof(War3RenderPluginApiV2) >= 8 + 54 * sizeof(void (*)())); // 之后的尾部由各自的合同测试冻结
// 能力位与已有六位不重叠。
static_assert(WAR3_RENDER_VIEWPORT_CAP_SKY_LIGHT == 64u);
static_assert((WAR3_RENDER_VIEWPORT_CAP_SKY_LIGHT & (WAR3_RENDER_VIEWPORT_CAP_PROJECTION
    | WAR3_RENDER_VIEWPORT_CAP_TERRAIN_GRID_UNLIT | WAR3_RENDER_VIEWPORT_CAP_INSTANCE_ATTRIBUTES
    | WAR3_RENDER_VIEWPORT_CAP_SUN_SHADOWS | WAR3_RENDER_VIEWPORT_CAP_TERRAIN_LIGHT
    | WAR3_RENDER_VIEWPORT_CAP_POINT_LIGHTS)) == 0u);

void Check(bool value, const char* message) {
    if (!value) throw std::runtime_error(message);
}

// 宿主探测尾部的写法：先核表容量，再核指针非空；只到 getPointLightStatus 的表必须判为不支持。
bool HasSkyLight(const War3RenderPluginApiV2& api) {
    return api.structSize >= offsetof(War3RenderPluginApiV2, setSkyLight) + sizeof(api.setSkyLight) && api.setSkyLight;
}

std::int32_t WAR3_RENDER_CALL SetStub(War3RendererHandle, const War3RenderSkyLightV2*) { return 0; }
}

int main() {
    try {
        War3RenderPluginApiV2 legacy{};
        legacy.structSize = static_cast<std::uint32_t>(offsetof(War3RenderPluginApiV2, setSkyLight));
        legacy.apiVersion = WAR3_RENDER_PLUGIN_API_V2;
        legacy.setSkyLight = SetStub;
        Check(!HasSkyLight(legacy), "a table that ends at the point light tail must not offer a sky light");
        War3RenderPluginApiV2 full = legacy;
        full.structSize = sizeof(full);
        Check(HasSkyLight(full), "a full table with the entry offers a sky light");
        full.setSkyLight = nullptr;
        Check(!HasSkyLight(full), "a null entry must not offer a sky light");

        War3RenderSkyLightV2 light{sizeof(light), {0, 0, 1}, {1.3f, 1.3f, 1.3f}, {0.8f, 0.8f, 0.8f}, {0, 0}};
        unsigned char bytes[sizeof(light)];
        std::memcpy(bytes, &light, sizeof(light));
        float toward = 0.0f, direct = 0.0f, ambient = 0.0f;
        std::memcpy(&toward, bytes + 12, sizeof(toward));
        std::memcpy(&direct, bytes + 16, sizeof(direct));
        std::memcpy(&ambient, bytes + 28, sizeof(ambient));
        Check(light.structSize == 48 && toward == 1.0f && direct == 1.3f && ambient == 0.8f, "sky light layout");
        std::cout << "sky light contract passed\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
