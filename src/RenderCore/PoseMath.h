// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 CallDisaster

#pragma once
#include "ModelData.h"

#include <algorithm>
#include <cmath>

namespace War3RenderCore::Detail {

template <std::size_t N>
bool Finite(const std::array<float, N>& value) noexcept {
    return std::all_of(value.begin(), value.end(), [](float x) { return std::isfinite(x); });
}
template <std::size_t N>
bool CheckFinite(const std::array<float, N>& value, Evaluation& evaluation) noexcept {
    if (!Finite(value)) evaluation.Fail(Code::PoseNumberInvalid);
    return evaluation.Good();
}
[[nodiscard]] Quaternion Normalize(Quaternion value, Evaluation& evaluation) noexcept;
[[nodiscard]] Quaternion Slerp(Quaternion first, Quaternion second, double factor, Evaluation& evaluation) noexcept;
[[nodiscard]] Quaternion Squad(const Quaternion& first, const Quaternion& outControl,
    const Quaternion& inControl, const Quaternion& second, double factor, Evaluation& evaluation) noexcept;
[[nodiscard]] Matrix4 Identity() noexcept;
[[nodiscard]] Matrix4 LocalMatrix(const NodePose& node, Evaluation& evaluation) noexcept;
// camera 非空时，朝向镜头的节点按游戏的次序在继承流程里转向。
[[nodiscard]] Matrix4 InheritedWorld(const NodePose& node, const NodePose* parent,
    std::uint32_t flags, const LocalCamera* camera, Evaluation& evaluation) noexcept;
[[nodiscard]] Matrix4 Multiply(const Matrix4& first, const Matrix4& second, Evaluation& evaluation) noexcept;
[[nodiscard]] bool CheckCamera(const LocalCamera& camera, Evaluation& evaluation) noexcept;
[[nodiscard]] inline bool IsAxisLocked(std::uint32_t flags) noexcept { return (flags & 0x8u) == 0 && (flags & 0x70u) != 0; }
// 朝向镜头的基。axes 是节点当前的矩阵，平移就是它的轴心位置。
[[nodiscard]] Matrix4 FacingBasis(const LocalCamera& camera, const Matrix4& axes, std::uint32_t flags, Evaluation& evaluation) noexcept;
[[nodiscard]] Vec3 TransformPosition(const Matrix4& matrix, const Vec3& point, Evaluation& evaluation) noexcept;
[[nodiscard]] Vec3 TransformNormal(const Matrix4& matrix, const Vec3& normal, Evaluation& evaluation) noexcept;
[[nodiscard]] GroupMatrix Pack(const Matrix4& matrix) noexcept;
[[nodiscard]] Matrix4 Unpack(const GroupMatrix& matrix) noexcept;

} // namespace War3RenderCore::Detail
