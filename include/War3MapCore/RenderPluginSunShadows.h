// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 CallDisaster

#pragma once
#include "War3MapCore/RenderPluginViewportLighting.h"
#include <cstddef>
#include <type_traits>

// 太阳阴影（W3 M1 第 2b 步）可选尾部：按 WarVK 的级联阴影（CSM）画太阳的阴影。旧 ABI 前缀与旧结构不变。
// 宿主先分别核 setSunShadows、getSunShadowStatus 的 offsetof+sizeof 指针及非空，再查
// getViewportLightingCapabilities 的 SUN_SHADOWS 位；未报该位的插件不画阴影，setSunShadows 返回非 0。
extern "C" {
constexpr std::uint32_t WAR3_RENDER_VIEWPORT_CAP_SUN_SHADOWS = 8;

// setSunShadows(handle, settings)：复制输入，返回 0 仅表示 CPU 接收，下一次 Draw 起生效。
// enabled=0：关阴影，此时只核 structSize 与 enabled，其余字段不读；画面与从未设置时逐像素相同。
// enabled=1：每帧先按 castDirection 算级联（插件每个 renderer 持有一个级联计算器，帧号每帧加一），把地表 grid
// 基础层、悬崖与模型的不透明层、透明层和混合层画进阴影图，世界（含半透明物体）画完后用一遍全屏接收端乘上阴影，
// 再画叠加线。透明层与混合层按 1.27a 的 Alpha 测试阈值投影（192/255 与 4/255）：
// - 静态层 alpha 折进阈值（阈值除以层 alpha），层 alpha 低于阈值时整层不投影；
// - 动态层 alpha 与 GEOA 只决定画不画：为 0 时整片移出，否则阈值只比贴图 alpha（与 WarVK 只比贴图 alpha 相同）。
// 粒子、条带、叠加/调制层、地面贴花层、天空层、水面与叠加线不投影；材质层 flags 带 WAR3_RENDER_MODEL_NO_SHADOW_CAST
// （0.1.30）的层也不投影，不计入 casterDrawCount。
// - castDirection：从太阳指向地面（WarVK 太阳周期的 direction），长度须大于 1e-6；插件交给级联计算器。
// - fallbackDirection：本帧没有级联时接收端用的光向（WarVK 设置里太阳的 direction），长度须大于 1e-6。
// - shadowStrength 0..1：太阳周期的 shadowStrength；csm.setEnabled 关掉时宿主给 0。shadowTint 每通道 0..1。
// - cascadeCount 1..4、maxDistance (0, 1e6]：csm.setLayout。
// - receiverBias [0, 1]、cascadeBlendRange [0, 1e5]：csm.setTuning。
// - debugMode：0 正常、1 级联着色、2 可见度、3 深度（WarVK 的阴影调试模式）。
// - shadowResolution：0 取 4096，否则 512、1024、2048、4096 之一。阴影图建不出来时插件逐次减半（不低于 512）
//   再试，状态里报实际边长。
// - groundHintValid=1 时 groundHintZ 是镜头视线中部的地面高度（有限，绝对值不超过 1e7）：插件每帧以当帧帧号交给
//   级联计算器，提示因此不会过期，宿主在镜头变化后重发；为 0 时不给，32 帧后级联退回沿视线 1650 的默认距离。
// - reserved 须为 0。
// 任一字段非有限、越界或保留字段非 0 均拒绝（返回非 0）并保留旧设置。每次接受递增设置序号（从 1 起）。
struct War3RenderSunShadowsV2 {
    std::uint32_t structSize, enabled;
    float castDirection[3], fallbackDirection[3];
    float shadowStrength, shadowTint[3];
    std::uint32_t cascadeCount;
    float maxDistance, receiverBias, cascadeBlendRange;
    std::uint32_t debugMode, shadowResolution;
    float groundHintZ;
    std::uint32_t groundHintValid;
    std::uint32_t reserved[2];
};

// getSunShadowStatus 的 flags。
constexpr std::uint32_t WAR3_RENDER_SUN_SHADOWS_DRAWN = 1;          // 这一帧画了投射物与接收端
constexpr std::uint32_t WAR3_RENDER_SUN_SHADOWS_GPU_TIME = 2;       // casterGpuNs、receiverGpuNs 是这一帧的 GPU 时间戳差
constexpr std::uint32_t WAR3_RENDER_SUN_SHADOWS_LINEAR_COMPARE = 4; // 比较采样用线性过滤（接收端比较方式 1）
constexpr std::uint32_t WAR3_RENDER_SUN_SHADOWS_OBLIQUE = 8;        // 级联走了地平面斜投影
constexpr std::uint32_t WAR3_RENDER_SUN_SHADOWS_GROUND_HINT = 16;   // 这一帧交给级联计算器的地面提示
constexpr std::uint32_t WAR3_RENDER_SUN_SHADOWS_UNSUPPORTED = 32;   // 设备画不了阴影（缺深度夹紧或深度采样），本帧未画

// getSunShadowStatus(handle, status)：最近一帧的阴影事实，不等待 GPU、不请求新帧。
// - frameCount 与 getViewInfo、截图回执的 frameCount 同一计数：宿主据它把截图与计时绑到实际画出的那一帧；
//   从未画过时为 0。settingsRevision 是那一帧所用设置的序号（0 = 从未设置）。
// - 发布时机：那一帧的 GPU 时间戳读出后才发布并带 GPU_TIME；设备没有时间戳查询时画完即发布、不带 GPU_TIME。
//   所以 frameCount 可能落后 getViewInfo 一两帧，但不会把一帧的计时贴到另一帧上。
// - 没画阴影的帧 flags 不含 DRAWN，数值字段为 0。
// - shadowResolution、cascadeCount：实际阴影图边长与级数；splitFar：各级远端（视空间距离，未用的级为 0）。
// - casterDrawCount：各级投射物 draw 次数之和；compareMode：交给接收端的比较方式（1 线性、2 先比较再插值）。
// - shadowStrength：实际交给接收端的强度；obliqueZ0：斜投影的平面高度（CsmData.obliqueZ0），不走斜投影为 0；
//   lightDirection：级联实际用的光向（从太阳指向地面）。
// status->structSize 为调用方输入，至少为本结构大小；更大的结构只写已知前缀。成功（返回 0）才写输出。
struct War3RenderSunShadowStatusV2 {
    std::uint32_t structSize, flags;
    std::uint64_t frameCount, settingsRevision;
    std::uint32_t shadowResolution, cascadeCount;
    std::uint32_t casterDrawCount, compareMode;
    float splitFar[4];
    float shadowStrength, obliqueZ0;
    float lightDirection[3];
    std::uint32_t reserved;
    std::uint64_t casterGpuNs, receiverGpuNs;
};

static_assert(sizeof(War3RenderSunShadowsV2) == 88);
static_assert(sizeof(War3RenderSunShadowStatusV2) == 96);
static_assert(offsetof(War3RenderSunShadowStatusV2, casterGpuNs) == 80);
static_assert(std::is_standard_layout_v<War3RenderSunShadowsV2> && std::is_trivially_copyable_v<War3RenderSunShadowsV2>);
static_assert(std::is_standard_layout_v<War3RenderSunShadowStatusV2> && std::is_trivially_copyable_v<War3RenderSunShadowStatusV2>);
// 两个新入口接在 setCameraProjection 之后。
static_assert(offsetof(War3RenderPluginApiV2, setSunShadows) == 8 + 48 * sizeof(void (*)()));
static_assert(offsetof(War3RenderPluginApiV2, getSunShadowStatus) == 8 + 49 * sizeof(void (*)()));
}
