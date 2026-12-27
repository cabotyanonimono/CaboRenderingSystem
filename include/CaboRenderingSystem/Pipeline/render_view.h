#pragma once
#include <array>

#include "CaboRenderingSystem/Core/math_types.h"
#include "CaboRenderingSystem/RHI/rhi_types.h"
#include "CaboRenderingSystem/Scene/camera_data_store.h"

namespace CRS
{
/// <summary>
/// ビューの出どころです。パスはこれを見て、そのビューを描くかを決めます（AcceptsView）。
/// </summary>
enum class RenderViewKind : uint8_t
{
    Camera,
    Shadow,
    Composite,
};

/// <summary>
/// 「どこから、どこへ、何を描くか」です。カメラ由来も影由来も同じ形にし、同じ経路で処理します。
/// depth_sliceは深度の描画先が配列テクスチャの場合のスライス、scene_colorはCompositeのビューが読むHDRのシーンカラーです。
/// camera_settingsはカメラ由来のビューのパイプライン固有の設定で、影のビューではnullptrです。
/// </summary>
struct RenderView
{
    RenderViewKind kind = RenderViewKind::Camera;

    Matrix view;
    Matrix projection;
    Matrix view_projection;
    Matrix previous_view_projection;
    Vector3 position;

    Viewport viewport;
    ScissorRect scissor;

    TextureHandle color_target;
    TextureHandle depth_target;
    TextureHandle scene_color;
    uint32_t depth_slice = kAllSlices;
    Format color_format = Format::Unknown;
    Format depth_format = Format::Unknown;
    uint32_t sample_count = 1;
    LoadOp color_load = LoadOp::Load;
    LoadOp depth_load = LoadOp::Load;
    std::array<float, 4> clear_color = {0, 0, 0, 1};

    uint32_t culling_mask = UINT32_MAX;
    bool frustum_cull = true;
    bool depth_only = false;
    bool draw_overlays = false;

    // 影のビューで、この影が使われる範囲を囲む平面（xyz: 内側を向く法線, w: 原点からの距離）。
    // shadow_sweepだけ影を伸ばしても範囲に届かないインスタンスは描かない。既定値ではすべてを描く
    std::array<Vector4, 6> receiver_planes = {
        Vector4(0, 0, 0, 1), Vector4(0, 0, 0, 1), Vector4(0, 0, 0, 1),
        Vector4(0, 0, 0, 1), Vector4(0, 0, 0, 1), Vector4(0, 0, 0, 1)
    };
    Vector3 shadow_sweep;

    const ICameraSettings *camera_settings = nullptr;
};

/// <summary>
/// シェーダーに渡すライティングの定数です。HLSL側のcbuffer Lightingと同じ並びです。
/// </summary>
struct LightingConstants
{
    uint32_t light_count = 0;
    uint32_t shadow_map_count = 0;
    Vector2 shadow_map_size;
    Vector4 cascade_splits;
    Color ambient;
};

/// <summary>
/// 1つのカメラビューを描くときのライティングのリソースです。
/// </summary>
struct FrameLighting
{
    LightingConstants constants;
    BufferHandle lights;
    BufferHandle light_view_projections;
    TextureHandle shadow_maps;
};

/// <summary>
/// シェーダーに渡すビュー定数です。HLSL側のcbuffer Viewと同じ並びです。
/// </summary>
struct ViewConstants
{
    Matrix view;
    Matrix projection;
    Matrix view_projection;
    Matrix previous_view_projection;
    Vector4 camera_position;
    Vector4 time;
};

/// <summary>
/// シェーダーに渡すオブジェクト定数です。HLSL側のcbuffer Objectと同じ並びです。
/// </summary>
struct ObjectConstants
{
    static constexpr uint32_t kFlagSkinned = 1;
    // InstanceCullingStageで絞り込んだインスタンスを描く（visible_instancesで元の番号を引く）
    static constexpr uint32_t kFlagGpuCulled = 2;

    Matrix world;
    Matrix previous_world;
    uint32_t flags = 0;
    uint32_t padding[3] = {};
};
}