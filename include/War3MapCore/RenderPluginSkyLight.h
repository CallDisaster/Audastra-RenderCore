// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 CallDisaster

#pragma once
#include "War3MapCore/RenderPluginPointLights.h"
#include <cstddef>
#include <type_traits>

// 天空光可选尾部：天空模型层（WAR3_RENDER_MODEL_LAYER_SKY）单独的方向光与环境光。旧 ABI 前缀与旧结构不变。
// 1.27a 画天空用光照组 0，即天空模型自己带的光；地形用组 1（地形昼夜光），单位用组 2（单位昼夜光）。
// 宿主先核 setSkyLight 的 offsetof+sizeof 指针及非空，再查 getViewportLightingCapabilities 的 SKY_LIGHT 位；
// 未报该位的插件 setSkyLight 返回非 0，天空照旧用 setEnvironment 的光。
extern "C" {
constexpr std::uint32_t WAR3_RENDER_VIEWPORT_CAP_SKY_LIGHT = 64;

// setSkyLight(handle, light)：复制输入，返回 0 仅表示 CPU 接收，下一次 Draw 起生效。
// - light 为空：清除，天空层回到 setEnvironment 的 towardLight/lightColor/ambientColor，与从未设置时逐像素相同。
// - 非空：天空层里受光的材质改用这里的值；不受光（UNSHADED）的层不变。其他模型、地表、水面、雾、阴影与点光都不受影响；
//   setEnvironment 不清除这里的值。
// - towardLight：指向光源，长度须大于 1e-6；lightColor、ambientColor：颜色 × 强度，每通道 0..16（与 setEnvironment 相同）。
// - reserved 须为 0。
// 任一字段非有限、越界或保留字段非 0 均拒绝（返回非 0）并保留旧值。
struct War3RenderSkyLightV2 {
    std::uint32_t structSize;
    float towardLight[3];
    float lightColor[3];
    float ambientColor[3];
    std::uint32_t reserved[2];
};

static_assert(sizeof(War3RenderSkyLightV2) == 48);
static_assert(offsetof(War3RenderSkyLightV2, towardLight) == 4 && offsetof(War3RenderSkyLightV2, lightColor) == 16);
static_assert(offsetof(War3RenderSkyLightV2, ambientColor) == 28 && offsetof(War3RenderSkyLightV2, reserved) == 40);
static_assert(std::is_standard_layout_v<War3RenderSkyLightV2> && std::is_trivially_copyable_v<War3RenderSkyLightV2>);
// 新入口接在 getPointLightStatus 之后。
static_assert(offsetof(War3RenderPluginApiV2, setSkyLight) == 8 + 53 * sizeof(void (*)()));
}
