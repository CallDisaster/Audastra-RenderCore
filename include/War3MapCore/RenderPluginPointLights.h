// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 CallDisaster

#pragma once
#include "War3MapCore/RenderPluginTerrainLight.h"
#include <cstddef>
#include <type_traits>

// 点光与立方阴影（W3 M2）可选尾部：按 WarVK 的点光（灯表排序、灯块、立方阴影）给地表与模型加点光。旧 ABI 前缀与旧结构不变。
// 宿主先分别核 setPointLights、getPointLightStatus 的 offsetof+sizeof 指针及非空，再查
// getViewportLightingCapabilities 的 POINT_LIGHTS 位；未报该位的插件不画点光，setPointLights 返回非 0。
extern "C" {
constexpr std::uint32_t WAR3_RENDER_VIEWPORT_CAP_POINT_LIGHTS = 32;
constexpr std::uint32_t WAR3_RENDER_POINT_LIGHT_MAX = 16;

// 一盏灯：WarVK 灯表里活着且开着（pointLight.setEnabled）的灯。宿主不排序。
// - position：世界坐标；range ≥ 1（WarVK 存 max(1, 给定半径)）；color 每通道 ≥ 0、intensity ≥ 0。
// - 数值上限（position 绝对值 1e7、range 1e6、color 与 intensity 1e4）是插件的安全边界，WarVK 本身没有。
//   宿主先逐盏筛：超界或非有限的那一盏由宿主丢掉并说明是哪盏，其余照传，不要让一盏坏灯拖累整份。
// - shadowIntensity：0..1（pointLight.setShadowEnabled 只给 0 或 1，接口不拒小数）；按 WarVK 的规则大于 1e-4 才算投影。
// - reserved 须为 0。
struct War3RenderPointLightV2 {
    float position[3];
    float range;
    float color[3];
    float intensity;
    float shadowIntensity;
    std::uint32_t reserved[3];
};

// War3RenderPointLightsV2::flags（WarVK 的两个全局开关；只有 pointLight.setShadowConfig 成功时同时打开）。
constexpr std::uint32_t WAR3_RENDER_POINT_LIGHTS_ENABLED = 1; // pointLightsEnabled：关时一盏都不画
constexpr std::uint32_t WAR3_RENDER_POINT_LIGHTS_SHADOWS = 2; // pointShadowEnabled：关时不画立方阴影

// setPointLights(handle, lights)：复制输入，返回 0 仅表示 CPU 接收，下一次 Draw 起生效。
// lights 为 null：没有点光，画面与从未设置时逐像素相同。
// - lights[0..count)：按创建顺序（WarVK 的排序是稳定排序，同分时按这个顺序）；count 0..16，其余项不读。
// - 插件每帧用镜头的世界位置按 WarVK 的灯表规则排序（核心 RankPointLights），打包灯块；
//   flags 含 SHADOWS 时按核心 PlanPointShadows 决定哪几盏画立方阴影（同时最多 shadowMaxLights 盏）。
// - 点光在太阳阴影的同一遍全屏接收端里加上：太阳阴影关（未设置或 enabled=0）时接收端照样跑，只加点光；
//   ENABLED 关或排序后没有灯时接收端与没有点光时相同。点光与太阳阴影、描边的开关无关
//   （WarVK 在级联阴影与描边都关时整遍跳过、点光随之不画，属 WarVK 待修的差别，插件不跟）。
// - shadowResolution：请求的立方阴影图边长，128..2048 的 2 的幂（pointLight.setShadowConfig，默认 1024）。
//   规划（哪几盏、几盏投影）始终按请求边长调 PlanPointShadows，与游戏一致；立方图建不出来时插件逐次减半
//   （不低于 128）再试，按实际边长画（投射物推常量里的边长填实际值），状态里报实际边长并置 RESOLUTION_REDUCED。
//   减半是编辑器的退路，WarVK 不这么做。
// - shadowBias 0..10（setShadowConfig 的偏移，默认 0.05）；shadowMaxLights 1..4（WarVK 固定为 1，没有命令能改）。
// - flags 只用低两位，其余位、reserved 须为 0。
// 任一字段非有限、越界或保留字段非 0 均拒绝（返回非 0）并保留旧设置。每次接受（含 null）递增设置序号（从 1 起）。
struct War3RenderPointLightsV2 {
    std::uint32_t structSize, count;
    std::uint32_t flags, shadowResolution;
    float shadowBias;
    std::uint32_t shadowMaxLights;
    std::uint32_t reserved[2];
    War3RenderPointLightV2 lights[WAR3_RENDER_POINT_LIGHT_MAX];
};

// getPointLightStatus 的 flags。
constexpr std::uint32_t WAR3_RENDER_POINT_LIGHTS_DRAWN = 1;              // 这一帧接收端加了点光（灯块里至少一盏）
constexpr std::uint32_t WAR3_RENDER_POINT_LIGHTS_SHADOW_DRAWN = 2;       // 这一帧画了立方阴影（投射物与接收端采样）
constexpr std::uint32_t WAR3_RENDER_POINT_LIGHTS_GPU_TIME = 4;           // casterGpuNs 是这一帧立方阴影投射物的 GPU 时间戳差
constexpr std::uint32_t WAR3_RENDER_POINT_LIGHTS_UNSUPPORTED = 8;        // 设备画不了（缺 imageCubeArray 或 depthClamp），本帧未画
constexpr std::uint32_t WAR3_RENDER_POINT_LIGHTS_RESOLUTION_REDUCED = 16; // 实际立方图边长小于请求（与游戏不同）

// getPointLightStatus(handle, status)：最近一帧的点光事实，不等待 GPU、不请求新帧。帧号与发布时机同
// getSunShadowStatus：frameCount 与截图回执同一计数，带 GPU_TIME 时计时属于这一帧。
// - lightCount：排序后进灯块的灯数；shadowLightCount：画了立方阴影的灯数（PlanPointShadows 的 lightCount）。
// - shadowResolution：实际立方图边长（没画阴影为 0）；casterDrawCount：各灯各面投射物 draw 次数之和。
//   材质层 flags 带 WAR3_RENDER_MODEL_NO_SHADOW_CAST（0.1.30）的层不进立方面，不计入。
// - settingsRevision：那一帧所用设置的序号（0 = 从未设置）。没加点光的帧 flags 不含 DRAWN，数值字段为 0。
// status->structSize 为调用方输入，至少为本结构大小；更大的结构只写已知前缀。成功（返回 0）才写输出。
struct War3RenderPointLightStatusV2 {
    std::uint32_t structSize, flags;
    std::uint64_t frameCount, settingsRevision;
    std::uint32_t lightCount, shadowLightCount;
    std::uint32_t shadowResolution, casterDrawCount;
    std::uint64_t casterGpuNs;
};

static_assert(sizeof(War3RenderPointLightV2) == 48);
static_assert(offsetof(War3RenderPointLightV2, shadowIntensity) == 32);
static_assert(sizeof(War3RenderPointLightsV2) == 32 + 16 * 48);
static_assert(offsetof(War3RenderPointLightsV2, lights) == 32);
static_assert(sizeof(War3RenderPointLightStatusV2) == 48);
static_assert(offsetof(War3RenderPointLightStatusV2, casterGpuNs) == 40);
static_assert(std::is_standard_layout_v<War3RenderPointLightsV2> && std::is_trivially_copyable_v<War3RenderPointLightsV2>);
static_assert(std::is_standard_layout_v<War3RenderPointLightStatusV2> && std::is_trivially_copyable_v<War3RenderPointLightStatusV2>);
// 两个新入口接在 setTerrainLight 之后。
static_assert(offsetof(War3RenderPluginApiV2, setPointLights) == 8 + 51 * sizeof(void (*)()));
static_assert(offsetof(War3RenderPluginApiV2, getPointLightStatus) == 8 + 52 * sizeof(void (*)()));
}
