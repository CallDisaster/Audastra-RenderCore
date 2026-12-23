// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 CallDisaster

#include "PoseMath.h"

namespace War3RenderCore::Detail {

// 保持 FORGE 冻结参考的 float 存储、double 中间量和运算顺序。
// MdxPose.cpp 是独立差分裁判；同一规格分别实现，不包含 WarVK 或第三方实现。
Quaternion Normalize(Quaternion value, Evaluation& e) noexcept {
    if (!CheckFinite(value, e)) return {};
    double squared = 0;
    for (const auto component : value) squared += static_cast<double>(component) * component;
    // 1.27a 6F1AAC70 直接按 1-2(yy+zz) 等二次式由四元数建矩阵、不归一化，零长度即单位矩阵；
    // 6F883CA0 球面插值也不先归一化端点。显式预览按此取单位旋转并汇总警告，严格模式仍拒绝。
    if (std::isfinite(squared) && squared < 1e-20 && e.nodeKeys == NodeKeySamplingPolicy::SourceOrderPreview) {
        e.zeroRotation = true;
        return {0, 0, 0, 1};
    }
    if (!std::isfinite(squared) || squared < 1e-20) { e.Fail(Code::PoseRotationInvalid); return {}; }
    const auto factor = 1.0 / std::sqrt(squared);
    for (auto& component : value) component = static_cast<float>(component * factor);
    (void)CheckFinite(value, e);
    return value;
}
Quaternion Slerp(Quaternion first, Quaternion second, double factor, Evaluation& e) noexcept {
    first = Normalize(first, e); second = Normalize(second, e);
    if (!e.Good()) return {};
    double cosine = 0;
    for (std::size_t i = 0; i < 4; ++i) cosine += static_cast<double>(first[i]) * second[i];
    if (cosine < 0) {
        for (auto& component : second) component = -component;
        cosine = -cosine;
    }
    cosine = std::clamp(cosine, 0.0, 1.0);
    double a = 1.0 - factor, b = factor;
    if (cosine < 0.9995) {
        const auto angle = std::acos(cosine), denominator = std::sin(angle);
        if (!(denominator > 0)) { e.Fail(Code::PoseRotationInvalid); return {}; }
        a = std::sin((1.0 - factor) * angle) / denominator;
        b = std::sin(factor * angle) / denominator;
    }
    Quaternion result{};
    for (std::size_t i = 0; i < 4; ++i) result[i] = static_cast<float>(a * first[i] + b * second[i]);
    return Normalize(result, e);
}
Quaternion Squad(const Quaternion& first, const Quaternion& outControl, const Quaternion& inControl,
    const Quaternion& second, double factor, Evaluation& e) noexcept {
    const auto endpoints = Slerp(first, second, factor, e);
    const auto controls = Slerp(outControl, inControl, factor, e);
    return Slerp(endpoints, controls, 2.0 * factor * (1.0 - factor), e);
}
Matrix4 Identity() noexcept { return {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1}; }
Matrix4 LocalMatrix(const NodePose& node, Evaluation& e) noexcept {
    if (!e.Good()) return {};
    const auto& q = node.rotation;
    const double x = q[0], y = q[1], z = q[2], w = q[3];
    auto matrix = Identity();
    matrix[0] = static_cast<float>((1 - 2 * (y * y + z * z)) * node.scaling[0]);
    matrix[1] = static_cast<float>((2 * (x * y + z * w)) * node.scaling[0]);
    matrix[2] = static_cast<float>((2 * (x * z - y * w)) * node.scaling[0]);
    matrix[4] = static_cast<float>((2 * (x * y - z * w)) * node.scaling[1]);
    matrix[5] = static_cast<float>((1 - 2 * (x * x + z * z)) * node.scaling[1]);
    matrix[6] = static_cast<float>((2 * (y * z + x * w)) * node.scaling[1]);
    matrix[8] = static_cast<float>((2 * (x * z + y * w)) * node.scaling[2]);
    matrix[9] = static_cast<float>((2 * (y * z - x * w)) * node.scaling[2]);
    matrix[10] = static_cast<float>((1 - 2 * (x * x + y * y)) * node.scaling[2]);
    for (std::size_t row = 0; row < 3; ++row) {
        double moved = node.translation[row] + node.pivot[row];
        for (std::size_t column = 0; column < 3; ++column)
            moved -= static_cast<double>(matrix[column * 4 + row]) * node.pivot[column];
        matrix[12 + row] = static_cast<float>(moved);
    }
    (void)CheckFinite(matrix, e);
    return matrix;
}
Matrix4 Multiply(const Matrix4& first, const Matrix4& second, Evaluation& e) noexcept {
    Matrix4 result{};
    if (!e.Good()) return result;
    for (std::size_t column = 0; column < 4; ++column) {
        for (std::size_t row = 0; row < 4; ++row) {
            double value = 0;
            for (std::size_t inner = 0; inner < 4; ++inner)
                value += static_cast<double>(first[inner * 4 + row]) * second[column * 4 + inner];
            result[column * 4 + row] = static_cast<float>(value);
        }
    }
    (void)CheckFinite(result, e);
    return result;
}
namespace {
Vec3 Subtract(const Vec3& a, const Vec3& b) noexcept { return {a[0] - b[0], a[1] - b[1], a[2] - b[2]}; }
Vec3 Cross(const Vec3& a, const Vec3& b) noexcept {
    return {a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]};
}
Vec3 UnitVector(const Vec3& value, Code code, Evaluation& e) noexcept {
    if (!CheckFinite(value, e)) return {};
    const auto length = std::hypot(static_cast<double>(value[0]), value[1], value[2]);
    if (!std::isfinite(length) || length < 1e-8) { e.Fail(code); return {}; }
    Vec3 result{};
    for (std::size_t i = 0; i < 3; ++i) result[i] = static_cast<float>(value[i] / length);
    (void)CheckFinite(result, e);
    return result;
}
Matrix4 Columns(const Vec3& x, const Vec3& y, const Vec3& z) noexcept {
    auto matrix = Identity();
    for (std::size_t row = 0; row < 3; ++row) {
        matrix[row] = x[row]; matrix[4 + row] = y[row]; matrix[8 + row] = z[row];
    }
    return matrix;
}
} // namespace

// 游戏（1.27a）与原版编辑器同一段代码的朝向规则，列向量基 [X,Y,Z]：
//   0x8  整体朝向：X 朝镜头，Y 水平，Z = X×Y；优先于锁轴。多个锁轴同时出现时按 X、Y、Z 取第一个。
//   0x10 锁 X：X 保持节点当前的轴，Y 朝镜头，Z = Y×X（原版这一种就是镜像的）。
//   0x20 锁 Y：Y 保持节点当前的轴，X 朝镜头，Z = X×Y。
//   0x40 锁 Z：Z 固定为世界的竖直方向，X 朝镜头，Y = Z×X。
Matrix4 FacingBasis(const LocalCamera& camera, const Matrix4& axes, std::uint32_t flags, Evaluation& e) noexcept {
    const auto cameraUp = UnitVector(camera.up, Code::PoseCameraInvalid, e);
    if (!e.Good()) return {};
    const Vec3 towardEye = Subtract(camera.eye, {axes[12], axes[13], axes[14]});
    if (IsAxisLocked(flags)) {
        const std::size_t axis = (flags & 0x10u) != 0 ? 0 : (flags & 0x20u) != 0 ? 1 : 2;
        Vec3 fixed = cameraUp; // 倾斜摆放的实例，世界竖直在模型局部不是 (0,0,1)
        if (axis != 2)
            for (std::size_t row = 0; row < 3; ++row) fixed[row] = axes[axis * 4 + row];
        const auto fixedLength = std::hypot(static_cast<double>(fixed[0]), fixed[1], fixed[2]);
        const auto side = Cross(towardEye, fixed);
        const auto sideLength = std::hypot(static_cast<double>(side[0]), side[1], side[2]);
        if (fixedLength < 1e-8 || sideLength < 1e-8) {
            e.Warn(Code::CameraAxisSingular);
            return Identity();
        }
        Vec3 unitFixed{}, unitSide{};
        for (std::size_t row = 0; row < 3; ++row) {
            unitFixed[row] = static_cast<float>(fixed[row] / fixedLength);
            unitSide[row] = static_cast<float>(side[row] / sideLength);
        }
        const auto toward = Cross(unitFixed, unitSide);
        if (axis == 0) return Columns(unitFixed, toward, unitSide);
        if (axis == 1) return Columns(toward, unitFixed, unitSide);
        return Columns(toward, Cross(unitFixed, toward), unitFixed);
    }
    const auto facing = UnitVector(towardEye, Code::PoseCameraInvalid, e);
    if (!e.Good()) return {};
    auto right = Cross(cameraUp, facing);
    if (std::hypot(static_cast<double>(right[0]), right[1], right[2]) < 1e-8)
        right = Cross(std::abs(facing[2]) < 0.9f ? Vec3{0, 0, 1} : Vec3{0, 1, 0}, facing);
    right = UnitVector(right, Code::PoseCameraInvalid, e);
    return Columns(facing, right, UnitVector(Cross(facing, right), Code::PoseCameraInvalid, e));
}

bool CheckCamera(const LocalCamera& camera, Evaluation& e) noexcept {
    if (!CheckFinite(camera.eye, e) || !CheckFinite(camera.up, e)) return false;
    for (const auto coordinate : camera.eye)
        if (std::abs(coordinate) > 400000.0f) { e.Fail(Code::PoseCameraInvalid); return false; }
    for (const auto coordinate : camera.up)
        if (std::abs(coordinate) > 10000.0f) { e.Fail(Code::PoseCameraInvalid); return false; }
    (void)UnitVector(camera.up, Code::PoseCameraInvalid, e);
    return e.Good();
}
Vec3 TransformPosition(const Matrix4& matrix, const Vec3& point, Evaluation& e) noexcept {
    if (!CheckFinite(point, e)) return {};
    Vec3 result{};
    for (std::size_t row = 0; row < 3; ++row) {
        const double value = static_cast<double>(matrix[12 + row])
            + static_cast<double>(matrix[row]) * point[0]
            + static_cast<double>(matrix[4 + row]) * point[1]
            + static_cast<double>(matrix[8 + row]) * point[2];
        result[row] = static_cast<float>(value);
    }
    (void)CheckFinite(result, e);
    return result;
}
Vec3 TransformNormal(const Matrix4& matrix, const Vec3& normal, Evaluation& e) noexcept {
    if (!CheckFinite(normal, e)) return {};
    // 仅原始零法线降级。非零法线被姿势压成零时，继续保留旧的退化拒绝。
    if (normal[0] == 0 && normal[1] == 0 && normal[2] == 0) return {};
    std::array<double, 3> result{};
    for (std::size_t row = 0; row < 3; ++row)
        for (std::size_t column = 0; column < 3; ++column)
            result[row] += static_cast<double>(matrix[column * 4 + row]) * normal[column];
    const auto magnitude = std::hypot(result[0], result[1], result[2]);
    if (!std::isfinite(magnitude) || magnitude <= 1e-20) { e.Fail(Code::SkinNormalInvalid); return {}; }
    Vec3 normalized{};
    for (std::size_t row = 0; row < 3; ++row) normalized[row] = static_cast<float>(result[row] / magnitude);
    (void)CheckFinite(normalized, e);
    return normalized;
}
GroupMatrix Pack(const Matrix4& matrix) noexcept {
    GroupMatrix result;
    for (std::size_t column = 0; column < 4; ++column)
        for (std::size_t row = 0; row < 3; ++row) result.values[column * 3 + row] = matrix[column * 4 + row];
    return result;
}
Matrix4 Unpack(const GroupMatrix& matrix) noexcept {
    auto result = Identity();
    for (std::size_t column = 0; column < 4; ++column)
        for (std::size_t row = 0; row < 3; ++row) result[column * 4 + row] = matrix.values[column * 3 + row];
    return result;
}
} // namespace War3RenderCore::Detail
