// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 CallDisaster
#include "War3RenderCore/Legacy/RenderPluginViewportLighting.h"
#include "War3RenderCore/Legacy/RenderPluginTerrainGrid.h"
#include <cstring>
#include <iostream>
#include <stdexcept>

namespace {
// 冻结旧前缀：新尾部只能接在已有 46 个函数之后，旧场景/roster 结构的大小与偏移不变。
struct LegacyEditorModelScene {
    std::uint32_t structSize, reserved;
    const War3RenderModelSceneV2* staticModels;
    const War3RenderSkinnedModelSceneV2* models;
    const War3RenderParticleSceneV2* particles;
    const War3RenderEditorVisibilityUpdateV2* visibility;
};
static_assert(sizeof(LegacyEditorModelScene) == sizeof(War3RenderEditorModelSceneV2));
static_assert(offsetof(War3RenderEditorModelSceneAttributesV2, base) == 0);
static_assert(offsetof(War3RenderEditorModelSceneAttributesV2, attributes) == sizeof(War3RenderEditorModelSceneV2));
static_assert(offsetof(War3RenderEditorRosterAttributesV2, base) == 0);
static_assert(offsetof(War3RenderEditorRosterAttributesV2, assets) == offsetof(War3RenderEditorAssetRosterV2, assets));
static_assert(offsetof(War3RenderEditorRosterAttributesV2, attributes)
    == offsetof(War3RenderEditorAssetRosterV2, assets) + sizeof(void*));
static_assert(offsetof(War3RenderPluginApiV2, getTerrainGridCaptureFacts) == 8 + 45 * sizeof(void (*)()));
static_assert(offsetof(War3RenderPluginApiV2, getViewportLightingCapabilities) == 8 + 46 * sizeof(void (*)()));
static_assert(offsetof(War3RenderPluginApiV2, setCameraProjection) == 8 + 47 * sizeof(void (*)()));
static_assert(sizeof(War3RenderPluginApiV2) >= 8 + 48 * sizeof(void (*)())); // 之后的尾部由各自的合同测试冻结
static_assert(sizeof(War3RenderCameraV2) == 28 && sizeof(War3RenderCapturedFrameV2) == 8 + 40 + 120 + 28 + 4);
static_assert(WAR3_RENDER_TERRAIN_GRID_FETCH_V1 == 1 && WAR3_RENDER_TERRAIN_GRID_FETCH_UNLIT_V2 == 2);
static_assert(WAR3_RENDER_ROSTER_INSTANCE_ATTRIBUTES == 2u && WAR3_RENDER_ROSTER_APPEND_ASSETS == 1u);
static_assert((WAR3_RENDER_VIEWPORT_CAP_PROJECTION | WAR3_RENDER_VIEWPORT_CAP_TERRAIN_GRID_UNLIT
    | WAR3_RENDER_VIEWPORT_CAP_INSTANCE_ATTRIBUTES) == 7u);

void Check(bool value, const char* message) {
    if (!value) throw std::runtime_error(message);
}

// 宿主探测尾部的写法：先核表容量，再核指针非空；旧表（只到 getTerrainGridCaptureFacts）必须判为不支持。
bool HasViewportLighting(const War3RenderPluginApiV2& api) {
    return api.structSize >= offsetof(War3RenderPluginApiV2, setCameraProjection) + sizeof(api.setCameraProjection)
        && api.getViewportLightingCapabilities && api.setCameraProjection;
}
}

int main() {
    try {
        War3RenderPluginApiV2 legacy{};
        legacy.structSize = static_cast<std::uint32_t>(offsetof(War3RenderPluginApiV2, getViewportLightingCapabilities));
        legacy.apiVersion = WAR3_RENDER_PLUGIN_API_V2;
        Check(!HasViewportLighting(legacy), "a table that ends at the terrain grid tail must not offer viewport lighting");

        // 带属性的 roster 按字节截到旧 AssetRoster 前缀后，base 与 assets 原样可读。
        War3RenderEditorRosterAttributesV2 roster{};
        roster.base.structSize = sizeof(roster);
        roster.base.flags = WAR3_RENDER_ROSTER_APPEND_ASSETS | WAR3_RENDER_ROSTER_INSTANCE_ATTRIBUTES;
        roster.base.expectedPresentationRevision = 9;
        War3RenderAssetAppendV2 assets{};
        const War3RenderInstanceAttributeV2 attributes[]{{0x68666F6Fu, 0}, {0, 0}};
        roster.assets = &assets; roster.attributes = attributes;
        War3RenderEditorAssetRosterV2 prefix{};
        std::memcpy(&prefix, &roster, sizeof(prefix));
        Check(prefix.assets == &assets && prefix.base.expectedPresentationRevision == 9,
            "the asset roster prefix must survive inside the attribute roster");

        War3RenderCameraProjectionV2 projection{sizeof(projection), WAR3_RENDER_PROJECTION_PERSPECTIVE, 0.6f, 16.0f / 9.0f, 16, 5000};
        Check(projection.structSize == 24 && projection.farZ > projection.nearZ, "projection layout");
        std::cout << "viewport lighting contract passed\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
