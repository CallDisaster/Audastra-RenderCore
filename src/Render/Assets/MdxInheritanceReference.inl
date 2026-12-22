// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 CallDisaster

// 只用于参考求值器；独立于 RenderCore。完整静态汇编依据见 RenderCore/Inheritance.md。
// 根输入固定为模型局部单位变换；0x1/0x2/0x4 分别为不继承平移/缩放/旋转。
// camera 非空时，朝向镜头的节点按游戏的次序在继承流程里转向。
Matrix InheritedWorld(const MdxPoseNode& node, const MdxPoseNode* parent, std::uint32_t flags,
    const MdxPoseCamera* camera, std::vector<Diagnostic>& warnings) {
    auto matrix = parent ? parent->worldMatrix : Identity();
    const Vec3 parentPivot = parent ? parent->pivot : Vec3{};
    // 原生遍历栈保存变换后的父轴心，而 worldMatrix 已包含末尾 T(-pivot)。
    if (parent) {
        const auto anchor = PivotWorld(matrix, parentPivot);
        for (std::size_t row = 0; row < 3; ++row) matrix[12 + row] = anchor[row];
    }
    const auto strip = [&](std::uint32_t mode) {
        mode &= 6u;
        if (mode == 6u) {
            for (std::size_t column = 0; column < 3; ++column)
                for (std::size_t row = 0; row < 3; ++row) matrix[column * 4 + row] = column == row ? 1.0f : 0.0f;
        } else if (mode != 0) {
            for (std::size_t column = 0; column < 3; ++column) {
                const auto at = column * 4;
                const auto length = std::hypot(static_cast<double>(matrix[at]), matrix[at + 1], matrix[at + 2]);
                if (!std::isfinite(length) || (mode == 2u && length <= 1e-20))
                    Fail("MDX_POSE_INHERITANCE_SINGULAR", "剥离继承变换时基列退化，无法确定有限姿势。");
                for (std::size_t row = 0; row < 3; ++row)
                    matrix[at + row] = mode == 2u ? static_cast<float>(matrix[at + row] / length)
                        : (column == row ? static_cast<float>(length) : 0.0f);
            }
        }
    };
    const auto translate = [&](const Vec3& delta) {
        const auto moved = PivotWorld(matrix, delta);
        for (std::size_t row = 0; row < 3; ++row) matrix[12 + row] = moved[row];
    };
    if ((flags & 1u) != 0) {
        matrix[12] = matrix[13] = matrix[14] = 0.0f;
        strip(flags); // 不继承平移时，旋转/缩放剥离前移到轴心平移之前。
    }
    Vec3 delta{};
    for (std::size_t axis = 0; axis < 3; ++axis)
        delta[axis] = (node.pivot[axis] - ((flags & 1u) ? 0.0f : parentPivot[axis])) + node.translation[axis];
    translate(delta);
    // 转向镜头（6F77E5A0/E650/E830/EA10）：线性部分先换成各轴长度，再乘朝向基。
    const auto face = [&] {
        const auto basis = FacingBasis(*camera, matrix, flags, warnings, node.objectId);
        strip(4u);
        matrix = Multiply(matrix, basis);
    };
    const bool locked = IsAxisLocked(flags);
    // 整体朝向在剥离父级旋转之前，所以同时“不继承旋转”的节点转完又被清掉，不朝镜头。
    if (camera && !locked) face();
    if ((flags & 7u) == 4u) strip(4u);
    auto rotation = node;
    rotation.translation = {}; rotation.pivot = {}; rotation.scaling = {1, 1, 1};
    matrix = Multiply(matrix, LocalMatrix(rotation));
    // 锁轴在自身旋转之后、剥离父级缩放之前，用的是转过之后的轴。
    if (camera && locked) face();
    // 原版此分支在本节点旋转之后执行；不是分解父矩阵后一次性重组 TRS。
    if ((flags & 3u) == 2u) strip(flags);
    for (std::size_t column = 0; column < 3; ++column)
        for (std::size_t row = 0; row < 3; ++row) matrix[column * 4 + row] *= node.scaling[column];
    translate({-node.pivot[0], -node.pivot[1], -node.pivot[2]});
    CheckFinite(matrix);
    return matrix;
}
