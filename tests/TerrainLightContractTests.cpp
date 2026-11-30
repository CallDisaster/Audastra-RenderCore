// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 CallDisaster
#include "War3RenderCore/Legacy/RenderPluginTerrainLight.h"
#include <cstring>
#include <iostream>
#include <stdexcept>

namespace {
// 冻结旧前缀：地表光的入口只能接在太阳阴影的 50 个函数之后，旧入口偏移不变。
static_assert(offsetof(War3RenderPluginApiV2, setSunShadows) == 8 + 48 * sizeof(void (*)()));
static_assert(offsetof(War3RenderPluginApiV2, getSunShadowStatus) == 8 + 49 * sizeof(void (*)()));
static_assert(offsetof(War3RenderPluginApiV2, setTerrainLight) == 8 + 50 * sizeof(void (*)()));
static_assert(sizeof(War3RenderPluginApiV2) >= 8 + 51 * sizeof(void (*)()));
// 能力位与已有四位不重叠。
static_assert(WAR3_RENDER_VIEWPORT_CAP_TERRAIN_LIGHT == 16u);
static_assert((WAR3_RENDER_VIEWPORT_CAP_TERRAIN_LIGHT & (WAR3_RENDER_VIEWPORT_CAP_PROJECTION
    | WAR3_RENDER_VIEWPORT_CAP_TERRAIN_GRID_UNLIT | WAR3_RENDER_VIEWPORT_CAP_INSTANCE_ATTRIBUTES
    | WAR3_RENDER_VIEWPORT_CAP_SUN_SHADOWS)) == 0u);

void Check(bool value, const char* message) {
    if (!value) throw std::runtime_error(message);
}

// 宿主探测尾部的写法：先核表容量，再核指针非空；只到 getSunShadowStatus 的表必须判为不支持。
bool HasTerrainLight(const War3RenderPluginApiV2& api) {
    return api.structSize >= offsetof(War3RenderPluginApiV2, setTerrainLight) + sizeof(api.setTerrainLight)
        && api.setTerrainLight;
}
}

int main() {
    try {
        War3RenderPluginApiV2 legacy{};
        legacy.structSize = static_cast<std::uint32_t>(offsetof(War3RenderPluginApiV2, setTerrainLight));
        legacy.apiVersion = WAR3_RENDER_PLUGIN_API_V2;
        Check(!HasTerrainLight(legacy), "a table that ends at the sun shadow tail must not offer a terrain light");

        // 宿主按地形昼夜光填的一份：字段落在约定偏移上。
        War3RenderTerrainLightV2 light{};
        light.structSize = sizeof(light);
        light.towardLight[2] = 1.0f;
        light.lightColor[0] = light.lightColor[1] = light.lightColor[2] = 1.25f;
        light.ambientColor[0] = light.ambientColor[1] = 0.1875f; light.ambientColor[2] = 0.25f; // 二进制可精确表示
        unsigned char bytes[sizeof(light)];
        std::memcpy(bytes, &light, sizeof(light));
        float ambientBlue = 0.0f;
        std::memcpy(&ambientBlue, bytes + 28 + 8, sizeof(ambientBlue));
        Check(light.structSize == 48 && ambientBlue == 0.25f, "terrain light layout");
        std::cout << "terrain light contract passed\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
