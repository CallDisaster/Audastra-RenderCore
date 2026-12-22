// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 CallDisaster

#pragma once
#include "War3MapCore/RenderPluginSkyLight.h"
#include <cstddef>
#include <type_traits>

// 动态水面可选尾部：地表 grid 的水面按 1.27a 的做法画——贴图逐帧播放、跨格连续平铺，颜色与不透明度逐顶点按水深取色。
// 旧 ABI 前缀、旧结构与 submitTerrainGridFrame 的合同都不变；没设时水面照旧用帧里的 4×4 静态图集与逐格 alphaLevel。
// 宿主先核两个入口的 offsetof+sizeof 指针及非空，再查 getViewportLightingCapabilities 的 TERRAIN_WATER 位；
// 未报该位的插件两个入口都返回非 0。
extern "C" {
constexpr std::uint32_t WAR3_RENDER_VIEWPORT_CAP_TERRAIN_WATER = 128;
// flags：水面乘地表的光（Water.slk 的 lighting=1）。法线恒为 (0,0,1)。
constexpr std::uint32_t WAR3_RENDER_TERRAIN_WATER_LIT = 1;
constexpr std::uint32_t WAR3_RENDER_TERRAIN_WATER_RAMP_SIZE = 256;
constexpr std::uint32_t WAR3_RENDER_TERRAIN_WATER_MAX_FRAMES = 256;
constexpr std::uint32_t WAR3_RENDER_TERRAIN_WATER_MAX_CELLS = 4096;
constexpr std::uint32_t WAR3_RENDER_TERRAIN_WATER_MAX_DIMENSION = 1024;
constexpr std::uint32_t WAR3_RENDER_TERRAIN_WATER_MAX_MIPS = 11;
constexpr std::uint32_t WAR3_RENDER_TERRAIN_WATER_MAX_RGBA_BYTES = 64 * 1024 * 1024;

// setTerrainWater(handle, water)：有界校验并深拷贝，返回 0 仅表示 CPU 接收，下一次 Draw 起生效。
// - water 为空：清除，水面回到帧里的静态图集，与从未设置时逐像素相同。
// - 非空：之后每次画的 grid 水面都用这里的内容，重交地表帧不清除它；帧里的水面图集、顶点 RGB 与 alphaLevel 不再使用
//   （仍按原合同校验）。水面几何（哪些格、waterZ、groundZ）仍取自地表帧。
// - 贴图坐标：uv = (格角的列号, 格角的行号) / cells，重复寻址、三线性过滤；即一张贴图铺 cells×cells 格，格间没有接缝。
// - 取色：depth = waterZ - groundZ（同一格角），t = clamp((depth - minDepth) / (maxDepth - minDepth), 0, 1)，
//   逐顶点取 ramp[trunc(t*255)]，颜色与不透明度在三角形内线性插值。
// - 光：带 LIT 时逐顶点 rgb = saturate(rgb * (ambientColor + lightColor * max(normalize(towardLight).z, 0)))，光取
//   setTerrainLight 的值，没设时取 setEnvironment 的光；不带 LIT 时不乘光。
// - 输出：贴图 rgba × 顶点 rgba，按 alpha 混合，只测深度不写深度；alpha 为 0 的像素不画。雾照旧；静态阴影图不作用于水面。
// - frames：frameCount 帧、每帧 mipCount 级，按帧排列（frame*mipCount+level）。各帧尺寸相同；级 0 不超过
//   MAX_DIMENSION，之后逐级减半到 1；mipCount 可以少于完整链。全部 RGBA 合计不超过 MAX_RGBA_BYTES。
// - cells：1..MAX_CELLS；minDepth < maxDepth，均有限且绝对值不超过 1e6；reserved 须为 0；flags 只认 LIT。
// 任一字段越界或指针为空均拒绝（返回非 0）并保留旧内容。成功后当前帧回到 0。
struct War3RenderTerrainWaterV2 {
    std::uint32_t structSize;
    std::uint32_t flags;
    std::uint32_t cells;
    std::uint32_t frameCount;
    std::uint32_t mipCount;
    std::uint32_t reserved;
    float minDepth, maxDepth;
    std::uint8_t ramp[WAR3_RENDER_TERRAIN_WATER_RAMP_SIZE][4]; // R、G、B、A
    const War3RenderMipRgbaV2* frames;
};
// setTerrainWaterFrame(handle, frame)：选当前帧，须小于 frameCount；没设水面时拒绝。插件不自带时钟，节奏由宿主按
// Water.slk 的 texRate、numTex、texOffset 决定。只换帧号，不重传贴图。

static_assert(offsetof(War3RenderTerrainWaterV2, minDepth) == 24 && offsetof(War3RenderTerrainWaterV2, ramp) == 32);
static_assert(offsetof(War3RenderTerrainWaterV2, frames) == 32 + 1024);
static_assert(sizeof(War3RenderTerrainWaterV2) == (sizeof(void*) == 8 ? 1064 : 1060));
static_assert(std::is_standard_layout_v<War3RenderTerrainWaterV2> && std::is_trivially_copyable_v<War3RenderTerrainWaterV2>);
// 新入口接在 setSkyLight 之后。
static_assert(offsetof(War3RenderPluginApiV2, setTerrainWater) == 8 + 54 * sizeof(void (*)()));
static_assert(offsetof(War3RenderPluginApiV2, setTerrainWaterFrame) == 8 + 55 * sizeof(void (*)()));
}
