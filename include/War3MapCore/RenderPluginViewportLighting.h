// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 CallDisaster

#pragma once
#include "War3MapCore/RenderPluginInstanceRoster.h"
#include <cstddef>
#include <type_traits>

// 视口光照（W3）可选尾部：相机投影、无烘焙光照地表、实例属性。旧 ABI 前缀与旧结构不变；
// 宿主先核 offsetof+sizeof 指针及非空，再查 getViewportLightingCapabilities 的明确位，不能按 API 大小推断。
extern "C" {
// getViewportLightingCapabilities(handle, uint32_t* flags)：成功写 flags，失败不写；未知位不能推断支持。
constexpr std::uint32_t WAR3_RENDER_VIEWPORT_CAP_PROJECTION = 1;          // setCameraProjection 生效
constexpr std::uint32_t WAR3_RENDER_VIEWPORT_CAP_TERRAIN_GRID_UNLIT = 2;  // submitTerrainGridFrame 接受 gridFormat 2
constexpr std::uint32_t WAR3_RENDER_VIEWPORT_CAP_INSTANCE_ATTRIBUTES = 4; // 编辑器模型场景/roster 可带实例属性

// 相机投影。从未设置或 mode=DEFAULT：旧投影（竖直 45°、按目标宽高比、near 1、far 1e6）。
// mode=PERSPECTIVE：竖直视场 verticalFovRadians，P11=1/tan(fov/2)；aspect>0 时 P00=P11/aspect、
// 不随目标尺寸变化，aspect=0 时按目标宽高比；nearZ/farZ 为裁剪面。全部有限，0<fov<π，
// 0<nearZ<farZ<=1e7，aspect 为 0 或在 [0.1,10]；其余 mode 与越界值拒绝且保留旧投影。
// 视图矩阵不受影响：eye = target + distance·(cos pitch·cos yaw, cos pitch·sin yaw, sin pitch)，Z 向上，
// 与游戏 f=(cos rot·cos aoa, sin rot·cos aoa, sin aoa)、eye=target−distance·f 在 rot=yaw+π、aoa=−pitch 时一致。
// 投影变化递增 viewEpoch；getViewInfo 与各截图回执的 viewProjection 是实际使用的矩阵。天空层用同一视场与
// 宽高比，near/far 保持旧值（天空模型远大于游戏 far，画完清深度）。
// 输入复制，返回 0 仅表示 CPU 接收。
constexpr std::uint32_t WAR3_RENDER_PROJECTION_DEFAULT = 0;
constexpr std::uint32_t WAR3_RENDER_PROJECTION_PERSPECTIVE = 1;
struct War3RenderCameraProjectionV2 {
    std::uint32_t structSize, mode;
    float verticalFovRadians, aspect, nearZ, farZ;
};

// 实例属性：与实例同序，每个实例一条。rawcode 为物体类型四字符按大端拼成的 uint32（'hfoo' → 0x68666F6F），
// 0 表示无/未知。模型空间包围盒不经 ABI：插件从已上传顶点自行计算（蒙皮模型取绑定姿势）。
struct War3RenderInstanceAttributeV2 {
    std::uint32_t rawcode, reserved; // reserved 须为 0
};
// 带属性的编辑器模型场景：经 submitEditorModelScene 发送，base.structSize 为本结构大小即表示带属性；
// base 语义不变，attributes 恰新场景实例数条，与场景同次发布。粒子场景不带属性（attributes 须为空）。
// 宿主确认 INSTANCE_ATTRIBUTES 后才发送；旧插件按精确大小拒绝，不会误读。
struct War3RenderEditorModelSceneAttributesV2 {
    War3RenderEditorModelSceneV2 base;
    const War3RenderInstanceAttributeV2* attributes;
};
// 带属性的 roster：经 submitEditorInstanceRoster 发送，base.structSize 为本结构大小且 base.flags 含
// WAR3_RENDER_ROSTER_INSTANCE_ATTRIBUTES；含 APPEND_ASSETS 时 assets 语义同 War3RenderEditorAssetRosterV2，
// 否则 assets 须为空。attributes 恰新 roster 实例数条，与新 roster 同次发布；被拒绝或被替代时一起作废。
// 不带属性的场景或 roster 提交后，插件把全部实例视为属性未知，不沿用旧表。
constexpr std::uint32_t WAR3_RENDER_ROSTER_INSTANCE_ATTRIBUTES = 2u;
struct War3RenderEditorRosterAttributesV2 {
    War3RenderEditorInstanceRosterV2 base;
    const War3RenderAssetAppendV2* assets;
    const War3RenderInstanceAttributeV2* attributes;
};

static_assert(sizeof(War3RenderCameraProjectionV2) == 24);
static_assert(sizeof(War3RenderInstanceAttributeV2) == 8);
static_assert(std::is_standard_layout_v<War3RenderCameraProjectionV2> && std::is_trivially_copyable_v<War3RenderCameraProjectionV2>);
static_assert(std::is_standard_layout_v<War3RenderEditorModelSceneAttributesV2>);
static_assert(std::is_standard_layout_v<War3RenderEditorRosterAttributesV2>);
// assets 与 War3RenderEditorAssetRosterV2::assets 同偏移；两个新入口接在 getTerrainGridCaptureFacts 之后。
static_assert(offsetof(War3RenderEditorRosterAttributesV2, assets) == offsetof(War3RenderEditorAssetRosterV2, assets));
static_assert(offsetof(War3RenderPluginApiV2, getViewportLightingCapabilities) == 8 + 46 * sizeof(void (*)()));
static_assert(offsetof(War3RenderPluginApiV2, setCameraProjection) == 8 + 47 * sizeof(void (*)()));
}
