// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 CallDisaster
#include "War3RenderCore/Legacy/RenderPluginTerrainWater.h"
#include <cstring>
#include <iostream>
#include <stdexcept>

namespace {
// 冻结旧前缀：动态水面的两个入口只能接在天空光之后，旧入口偏移不变。
static_assert(offsetof(War3RenderPluginApiV2, getPointLightStatus) == 8 + 52 * sizeof(void (*)()));
static_assert(offsetof(War3RenderPluginApiV2, setSkyLight) == 8 + 53 * sizeof(void (*)()));
static_assert(offsetof(War3RenderPluginApiV2, setTerrainWater) == 8 + 54 * sizeof(void (*)()));
static_assert(offsetof(War3RenderPluginApiV2, setTerrainWaterFrame) == 8 + 55 * sizeof(void (*)()));
static_assert(sizeof(War3RenderPluginApiV2) == 8 + 56 * sizeof(void (*)()));
// 能力位与已有七位不重叠。
static_assert(WAR3_RENDER_VIEWPORT_CAP_TERRAIN_WATER == 128u);
static_assert((WAR3_RENDER_VIEWPORT_CAP_TERRAIN_WATER & (WAR3_RENDER_VIEWPORT_CAP_PROJECTION
    | WAR3_RENDER_VIEWPORT_CAP_TERRAIN_GRID_UNLIT | WAR3_RENDER_VIEWPORT_CAP_INSTANCE_ATTRIBUTES
    | WAR3_RENDER_VIEWPORT_CAP_SUN_SHADOWS | WAR3_RENDER_VIEWPORT_CAP_TERRAIN_LIGHT
    | WAR3_RENDER_VIEWPORT_CAP_POINT_LIGHTS | WAR3_RENDER_VIEWPORT_CAP_SKY_LIGHT)) == 0u);

void Check(bool value, const char* message) {
    if (!value) throw std::runtime_error(message);
}

// 宿主探测尾部的写法：两个入口都在表容量内且非空才算支持；只到 setSkyLight 的表必须判为不支持。
bool HasTerrainWater(const War3RenderPluginApiV2& api) {
    return api.structSize >= offsetof(War3RenderPluginApiV2, setTerrainWaterFrame) + sizeof(api.setTerrainWaterFrame)
        && api.setTerrainWater && api.setTerrainWaterFrame;
}

std::int32_t WAR3_RENDER_CALL SetStub(War3RendererHandle, const War3RenderTerrainWaterV2*) { return 0; }
std::int32_t WAR3_RENDER_CALL FrameStub(War3RendererHandle, std::uint32_t) { return 0; }
}

int main() {
    try {
        War3RenderPluginApiV2 legacy{};
        legacy.structSize = static_cast<std::uint32_t>(offsetof(War3RenderPluginApiV2, setTerrainWater));
        legacy.apiVersion = WAR3_RENDER_PLUGIN_API_V2;
        legacy.setTerrainWater = SetStub; legacy.setTerrainWaterFrame = FrameStub;
        Check(!HasTerrainWater(legacy), "a table that ends at the sky light tail must not offer animated water");
        War3RenderPluginApiV2 half = legacy;
        half.structSize = static_cast<std::uint32_t>(offsetof(War3RenderPluginApiV2, setTerrainWaterFrame));
        Check(!HasTerrainWater(half), "a table with only the first entry must not offer animated water");
        War3RenderPluginApiV2 full = legacy;
        full.structSize = sizeof(full);
        Check(HasTerrainWater(full), "a full table with both entries offers animated water");
        full.setTerrainWaterFrame = nullptr;
        Check(!HasTerrainWater(full), "a null entry must not offer animated water");

        War3RenderTerrainWaterV2 water{};
        water.structSize = sizeof(water); water.flags = WAR3_RENDER_TERRAIN_WATER_LIT;
        water.cells = 2; water.frameCount = 45; water.mipCount = 8; water.minDepth = 10; water.maxDepth = 72;
        water.ramp[0][3] = 10; water.ramp[255][0] = 96; water.ramp[255][3] = 250;
        unsigned char bytes[sizeof(water)];
        std::memcpy(bytes, &water, sizeof(water));
        std::uint32_t cells = 0; float maximum = 0;
        std::memcpy(&cells, bytes + 8, sizeof(cells));
        std::memcpy(&maximum, bytes + 28, sizeof(maximum));
        Check(cells == 2 && maximum == 72.0f && bytes[32 + 3] == 10 && bytes[32 + 255 * 4] == 96
            && bytes[32 + 255 * 4 + 3] == 250, "terrain water layout");
        std::cout << "terrain water contract passed\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
