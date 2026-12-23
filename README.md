<!-- SPDX-License-Identifier: GPL-3.0-only -->
<!-- Copyright (C) 2026 CallDisaster -->

# Audastra RenderCore

Audastra 地图编辑器与 WarVK 共用的经典版 Warcraft III（1.27a）模型渲染核心，当前版本 0.1.34（工程内部名 War3RenderCore）。
内容：经典 MDX 有界解析、冻结姿态参考、预热 CPU 批量求值、插件输入可移植校验与原创测试。
只依赖 C++20 编译器和标准库，不包含 Qt、设备、GPU 后端、MPQ 读取或游戏安装逻辑。
浮点选项为 MSVC `/fp:precise`、其他编译器 `-ffp-contract=off`。

```sh
cmake -S . -B build/x64 -A x64
cmake --build build/x64 --config Release --parallel 1
ctest --test-dir build/x64 -C Release -j 1 --output-on-failure
cmake -S . -B build/x86 -A Win32
cmake --build build/x86 --config Release --parallel 1
ctest --test-dir build/x86 -C Release -j 1 --output-on-failure
```

32 位 MinGW 的默认 x87 会保留扩展精度，可能连已解析 float 与相同 float 常量的比较也不同。
本轮标准库检查显式采用 SSE2，与 MSVC Win32 的计算精度配置对齐；不启用 fast-math，也不改变原断言。

```sh
cmake -S . -B build/mingw -G Ninja -DCMAKE_CXX_COMPILER=g++ -DCMAKE_BUILD_TYPE=Release "-DCMAKE_CXX_FLAGS=-msse2 -mfpmath=sse"
cmake --build build/mingw --parallel 1
ctest --test-dir build/mingw -j 1 --output-on-failure
```

该配置只用于 x86/SSE2 编译器，不应用到其他架构；跨编译器数值对照仍须实际重算夹具。

Audastra（原工作名 FORGE）通过 `WAR3_RENDER_CORE_SOURCE_DIR` 引用这个仓库，并检查锁定提交及已跟踪文件 SHA；
编辑器仓库的 `War3RenderCore.lock.json` 写明所用提交。
算法只保留一份。历史 War3Map 命名空间和部分头路径保留以减少 ABI/调用变动。
插件合同是原输入测试的标准库闭包，游戏渲染接口尚未接通。

许可见 COPYRIGHT.md（GPLv3 + 与 Audastra 组合的附加许可）；来源见 docs/PROVENANCE.md 和 docs/MIGRATION.tsv。
欢迎提 Issue；贡献者协议启用前暂不合并外部 Pull Request。不提交暴雪模型、贴图或反编译材料。

Computed/ExternalGroups 是近似预览；新外部帧输入验证并复制宿主提供的数值。
绘制只读资产视图本轮仅有规格；原版运行时、游戏集成与共享绘制尚未验证。

0.1.1 将 FORGE `eb35f87` 的轨迹接缝、动作局部逆序区间和模型层契约同步到唯一上游，
保留 0.1.0 已求值外部帧入口。迁移清单与行为边界见 `docs/UPDATES_0_1_1.md`。

修改流程固定为：先在本仓库修改并验证、建立本地提交，再在 FORGE 运行
`python tools/dev/update-render-core-lock.py`，由该脚本重新生成提交/版本/全文件 SHA 锁。
FORGE 配置及实际消费者构建都拒绝未提交的共享修改；不要在 FORGE 恢复第二份实现。

粒子逐draw Unfogged 的可选ABI合同见 `docs/PARTICLE_MATERIAL_CONTRACT.md`。
它保留旧draw/update/API表，通过已知 `getSkinStatus` 输出尾部发现能力；实际provider、
事务和GPU像素消费由消费者另行验收，核心合同本身不表示已经支持粒子无雾绘制。

0.1.13 增加显式 KMTA 同帧同位值兼容预览与 PREM typed 原始记录读取。
默认材质求值仍严格拒绝重复帧；兼容模式只对完整非全局、非递减且重复值/适用切线
逐位相同的轨迹生效，不改变源键序。成功警告通过独立有界视图提供材质层及原键偏移，
默认 PoseDiagnostic 仍为32字节。PREM 读取不代表子模型已经发射或 GPU 绘制。
接口和边界见 `docs/KMTA_PREM_PREVIEW.md`；候选验证回执由消费者记录。

0.1.34 锁 Z 的节点沿世界的竖直方向立着：方向取自 `LocalCamera::up`（调用方按实例变换的逆换算的世界竖直），
以前固定用模型自己的 Z 轴，倾斜摆放的物体上会歪。没有倾斜的实例结果逐位不变。

0.1.33 按游戏的规则处理朝向镜头的节点：锁 Z、锁 Y 时面片的 +X 朝镜头（之前朝的是另一面，面片会侧对镜头），锁 X 时第三轴与原版一样镜像；整体朝向优先于锁轴，多个锁轴取第一个。
转向按游戏的次序放在继承流程里，和“不继承旋转/缩放”同时出现时结果也一致（见 `src/RenderCore/Inheritance.md`）。
限制：游戏用全场景同一个视线方向，这里用镜头到轴心的方向，画面边缘会偏一些；`0x80`（锚定镜头）仍按整体朝向预览，不是游戏的算法。

0.1.32 新增动态水面可选尾部（`RenderPluginTerrainWater.h`，能力位 `WAR3_RENDER_VIEWPORT_CAP_TERRAIN_WATER`）：
`setTerrainWater` 交水面贴图的全部帧、平铺格数与按水深取色的 256 级色带，`setTerrainWaterFrame` 换帧。水面跨格连续平铺、
颜色与不透明度逐顶点插值（1.27a 的画法）；传空回到地表帧里的静态图集。旧结构体布局与旧入口不变。

0.1.31 新增天空光可选尾部（`RenderPluginSkyLight.h`，能力位 `WAR3_RENDER_VIEWPORT_CAP_SKY_LIGHT`）：
`setSkyLight` 给天空模型层单独的方向光与环境光（1.27a 画天空用天空模型自己的光，不用单位或地形的昼夜光），
传空回到 `setEnvironment` 的那一组。旧结构体布局与旧入口不变。

0.1.30 材质层 flags 新增 16 `WAR3_RENDER_MODEL_NO_SHADOW_CAST`（能力位 `WAR3_RENDER_MODEL_LAYER_CAP_NO_SHADOW_CAST` = 4，
经 `getModelLayerCapabilities` 报告）：带这一位的层不进太阳阴影级联和点光立方阴影，不计入投射物统计；
光照和接收阴影不受影响。用于编辑器辅助模型。旧插件仍按未知位整份拒绝，宿主先查询能力。结构体布局不变。

0.1.29 新增点光可选尾部（`RenderPluginPointLights.h`，能力位 `WAR3_RENDER_VIEWPORT_CAP_POINT_LIGHTS`）：
`setPointLights` 传入 WarVK 灯表里开着的灯（按创建顺序）与两个全局开关、立方阴影边长与偏移，插件按 WarVK 的规则
每帧排序、打包灯块并画立方阴影；`getPointLightStatus` 报告同一帧的灯数、投影灯数、实际边长与投射物 GPU 时间。
旧结构体布局与旧入口不变。

0.1.28 新增地表光可选尾部（`RenderPluginTerrainLight.h`，能力位 `WAR3_RENDER_VIEWPORT_CAP_TERRAIN_LIGHT`）：
`setTerrainLight` 给格式 2 地表单独的方向光与环境光（1.27a 地表与模型各设一次光源 0，分别取地形与单位昼夜光），
传空回到 `setEnvironment` 的那一组。太阳阴影的投射物说明改为与 1.27a 一致：混合层按 Alpha 测试 4/255 投影。
旧结构体布局与旧入口不变。

0.1.27 新增太阳阴影可选尾部（`RenderPluginSunShadows.h`，能力位 `WAR3_RENDER_VIEWPORT_CAP_SUN_SHADOWS`）：
`setSunShadows` 传入 WarVK 级联阴影的输入（投影光向、强度与色调、级数与距离、接收端偏移、调试模式、阴影图边长、
地面提示），插件画投射物与全屏接收端；`getSunShadowStatus` 按 `getViewInfo` 的同一帧号报告实际画法与两遍的 GPU 时间。
旧结构体布局与旧入口不变。

0.1.26 新增视口光照可选尾部（`RenderPluginViewportLighting.h`，能力查询 `getViewportLightingCapabilities`）：
`setCameraProjection` 设置通用透视（竖直视场、固定宽高比、near/far），视图矩阵不变，投影变化递增 viewEpoch；
地表 grid 格式 2（`WAR3_RENDER_TERRAIN_GRID_FETCH_UNLIT_V2`）颜色不含烘焙光照，插件按 groundZ 求法线、
用场景环境的光向/直射光/环境光逐顶点打光；编辑器模型场景与 roster 可随同一次提交带每实例 rawcode
（`War3RenderEditorModelSceneAttributesV2` / `War3RenderEditorRosterAttributesV2`），不带属性即视为未知。
模型包围盒不经 ABI，由插件从顶点计算。旧结构体布局与旧入口不变。

0.1.25 新增可选表面材质尾部（`RenderPluginSurfaceMaterial.h`）：按模型附加切线空间法线图与遮蔽/粗糙度/金属度图
（glTF 通道）、按世界坐标三平面平铺的细节法线/ORM/颜色亮度及强度参数，供地图给物体类型加的表面材质在预览里着色。经 `War3RenderSurfaceSkinnedSceneV2`
（彩色蒙皮场景之后）与 `War3RenderSurfaceAssetAppendV2`（资产追加之后）提交，`getSkinStatus` 的
`War3RenderSkinSurfaceCapabilitiesV2` 报告支持；只作用于不透明与透明测试层。
同版本的附加模型层新增天空角色（`WAR3_RENDER_MODEL_LAYER_SKY`，能力位 `WAR3_RENDER_MODEL_LAYER_CAP_SKY`）：
以镜头为原点最先绘制、雾按各材质层自己的标志（0.1.31 起）、画完清深度，用于预览地图天空模型。
旧结构体布局与旧入口不变。

0.1.24 模型场景顶点与索引上限各放宽一倍（4194304 顶点、12582912 索引），做成公开常量
`WAR3_RENDER_MODEL_MAX_VERTICES` / `WAR3_RENDER_MODEL_MAX_INDICES` 供宿主共用；整份提交载荷 320MiB、
层、网格、模型、贴图上限与 ABI 结构体布局不变。

0.1.23 新增 `CopySkinUpdateInstances`：在同一场景版本、同尺寸的已校验旧姿势副本上，只校验并复制调用方列出的实例（逐实例固定布局），未列出实例保持旧值；结果与整份复制逐字节相同，失败不改旧副本。供消费者按“本帧变化的实例”增量更新姿势，ABI 与结构体布局不变。

0.1.22 为模型层新增 `WAR3_RENDER_MODEL_CULL_BACK`（8）：MDX 非双面层在游戏里剔除背面，
消费者据此选择背面剔除光栅状态；未置位的层仍双面绘制。地表批次的约定改为与游戏一致：
基础层也按贴图 alpha 混合，alpha 为 0 的像素不写颜色和深度；`WAR3_RENDER_TERRAIN_ALPHA_BLEND`
只标记过渡层。结构体布局不变。

0.1.21 在显式原序预览中按 1.27a 反汇编补齐三处取值：零长度旋转四元数取单位旋转（原版建矩阵不归一化）、
全局轨迹逆序键按整表源序查找、GEOA/KMTA 全局时间过末键时接回首键。严格模式拒绝码不变。
规则与依据见 `docs/SOURCE_ORDER_NODE_PREVIEW.md` 末节。

0.1.20 新增静态caster专用 `ParseMdxNoControllerStaticBudgeted`：先无模型分配预扫静态条目及有界临时表，
预算通过后复用共享parser精确reserve，并封存真实无控制器来源。预算不代表分配器/RSS承诺；普通 `ParseMdx` 默认行为不变。
接口、阶段峰值和验证边界见 `docs/NO_CONTROLLER_STATIC_MODELS.md`。

0.1.19 实现贴图坐标动画（TXAN，流动/滚动贴图）：解析器读取 TXAN 的 KTAT/KTAR/KTAS，材质贴图 sidecar
按原版节点轨迹编译器（同一逐动作区间与全局时钟规则，代码与节点共用 `NodeTrackCompile.h`）编译，并按 IDA 6F77C730
的合成顺序求值：坐标先平移，再绕 (0.5,0.5) 缩放，最后绕 (0.5,0.5) 旋转。`PoseBatchEvaluator::LayerUvTransforms`
输出与 `LayerTextureIds` 同序的二维仿射（与 `War3RenderMaterialStateV2::uvTransform` 同义），无 TXAN 的层为单位变换；
`CompiledMaterialTextures::HasAnimatedUv` 供宿主决定是否逐帧发布材质状态。KMTF 层带 TXAN 不再拒绝；非零坐标组仍拒绝。
坏 TXAN 块整块不采用（`MDX_TXAN_UNINTERPRETED`），引用不存在或轨迹无效的条目保持静态坐标并报
`MATERIAL_UV_ANIMATION_STATIC`，都不连带隐藏模型。原版贴图矩阵在设备侧的应用方式尚未取证，按 (u,v,0,1) 仿射处理。

0.1.18 让材质层透明度（KMTA）的非全局轨迹也按原版逐动作区间取值：IDA 确认材质层经 6F785260 → 6F780270
编译，与 GEOA 透明度是同一个编译器（调用 6F78A090 切区间）。同帧键在区间内本就合法；区间含逆序边时严格模式报
`MDX_MATERIAL_ALPHA_KEYS_INVALID`，原序预览按原版顺序查找。全局轨迹仍须严格递增。
因此 `MaterialAlphaKeySamplingPolicy::IdenticalDuplicatesPreview` 对非全局轨迹不再触发、不再产生同帧同值警告；
接口暂时保留以免破坏使用者，后续版本移除。SEQS 不按时间排序时，排在更晚动作之后的动作区间为空、取静态值，与原版一致。

0.1.17 让几何体动画（GEOA 的 KGAO/KGAC）的非全局轨迹也按原版规则取值：编译时用同一逐动作区间，
源键不排序、不因逆序拒绝整条轨迹；首键之前取末键并向首键回绕（比例为负），末键之后接回首键，负跨度加动作长度
（IDA：6F789EB0 → 6F77A720 → 6F78A1B0，与节点轨迹一致）。当前动作区间含逆序键时，严格模式报
`MDX_GEOA_KEYS_INVALID`，原序预览（`NodeKeySamplingPolicy::SourceOrderPreview`）按原版顺序查找。
全局轨迹与材质透明度（KMTA）保持原严格递增合同。

0.1.16 把逐动作区间切分与区间内查找移到公开头 `War3RenderCore/GameKeyRanges.h`：原版对节点、透明度、
粒子参数等全部非全局轨迹用同一切分和查找（sub_6F78A090 由各轨迹编译函数调用，标量轨迹取值 sub_6F789EB0
同样调用 sub_6F789830），宿主的粒子参数轨迹改为共用这一份实现，不再各写一套。

0.1.15 按 1.27a Game.dll 反汇编改写非全局节点轨迹的逐动作取键：动作按文件顺序共享一个只进游标，
把源键切成连续区间（sub_6F78A090），区间内从首键顺序查找（sub_6F789830，取值 sub_6F77AAD0/AE30）。
源键不排序；逆序键留在所在动作，重叠或倒序排列的动作可能拿不到被前一个动作收走的键而取默认值。
严格模式仍拒绝区间内含逆序边的动作；显式原序预览改用原版顺序查找（不再是推测规则）。
详见 `docs/SOURCE_ORDER_NODE_PREVIEW.md` 末节。

0.1.14 改变同一 geoset 多条 GEOA 的处理：原先把该 geoset 标为未解释数据并整体隐藏，
现在按文件顺序最后一条生效，并为每个被覆盖的 geoset 报告 `MDX_GEOA_DUPLICATE` 警告。
依据是合并动作的模型（如巫妖王全动作模型）追加的新条目覆盖全部动作；游戏 Game.dll
的取舍尚未用反汇编核实，核实前此规则视为与 mdx-m3-viewer / HiveWE 一致的兼容选择。

0.1.12 增加宿主显式选择的普通节点原序近似预览，保留默认 Strict、全局轨迹和所有旧入口。
核心批量与参考共用唯一原序选择 helper；源键不排序、不删、不改，逐节点警告持续声明
未确认原版缓存等价。接口、预算、合成和可选本机 SHA 绑定回归见
`docs/SOURCE_ORDER_NODE_PREVIEW.md`。尚须候选本地 Release/CTest 及消费者实际预览验收。
