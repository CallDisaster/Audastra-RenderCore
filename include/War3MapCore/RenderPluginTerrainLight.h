// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 CallDisaster

#pragma once
#include "War3MapCore/RenderPluginSunShadows.h"
#include <cstddef>
#include <type_traits>

// 地表光（W3 M1 第 2d 步）可选尾部：格式 2 地表单独的方向光与环境光。旧 ABI 前缀与旧结构不变。
// 1.27a 画地表与画模型时各设一次光源 0：地表取地形昼夜模型的光，模型取单位昼夜模型的光，所以两者可以不同。
// 宿主先核 setTerrainLight 的 offsetof+sizeof 指针及非空，再查 getViewportLightingCapabilities 的 TERRAIN_LIGHT 位；
// 未报该位的插件 setTerrainLight 返回非 0，格式 2 地表照旧用 setEnvironment 的光。
extern "C" {
constexpr std::uint32_t WAR3_RENDER_VIEWPORT_CAP_TERRAIN_LIGHT = 16;

// setTerrainLight(handle, light)：复制输入，返回 0 仅表示 CPU 接收，下一次 Draw 起生效。
// - light 为空：清除，格式 2 地表回到 setEnvironment 的 towardLight/lightColor/ambientColor，与从未设置时逐像素相同。
// - 非空：格式 2 地表的逐顶点方向光与环境光改用这里的值（公式见 RenderPluginTerrainGrid.h）。模型、格式 1 地表、
//   水面、雾、静态阴影与太阳阴影都不受影响；setEnvironment 不清除这里的值。
// - towardLight：指向光源，长度须大于 1e-6；lightColor、ambientColor：颜色 × 强度，每通道 0..16（与 setEnvironment 相同）。
// - reserved 须为 0。
// 任一字段非有限、越界或保留字段非 0 均拒绝（返回非 0）并保留旧值。
struct War3RenderTerrainLightV2 {
    std::uint32_t structSize;
    float towardLight[3];
    float lightColor[3];
    float ambientColor[3];
    std::uint32_t reserved[2];
};

static_assert(sizeof(War3RenderTerrainLightV2) == 48);
static_assert(offsetof(War3RenderTerrainLightV2, towardLight) == 4 && offsetof(War3RenderTerrainLightV2, lightColor) == 16);
static_assert(offsetof(War3RenderTerrainLightV2, ambientColor) == 28 && offsetof(War3RenderTerrainLightV2, reserved) == 40);
static_assert(std::is_standard_layout_v<War3RenderTerrainLightV2> && std::is_trivially_copyable_v<War3RenderTerrainLightV2>);
// 新入口接在 getSunShadowStatus 之后。
static_assert(offsetof(War3RenderPluginApiV2, setTerrainLight) == 8 + 50 * sizeof(void (*)()));
}
