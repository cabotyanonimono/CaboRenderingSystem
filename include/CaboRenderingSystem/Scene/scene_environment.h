#pragma once
#include <array>

#include "CaboRenderingSystem/Core/math_types.h"
#include "CaboRenderingSystem/RHI/handles.h"

namespace CRS
{
// 平行光源の影を、カメラからの距離で何枚のシャドウマップに分けるか
constexpr uint32_t kShadowCascadeCount = 3;

/// <summary>
/// シーン全体で1つの描画設定です（スカイボックスや影の分割など）。
/// </summary>
struct SceneEnvironment
{
    // TextureCube。無効ならスカイボックスを描かない
    TextureHandle skybox;
    // カメラからの距離で、影のカスケードを切り替える位置
    std::array<float, kShadowCascadeCount> cascade_splits = {10.0f, 30.0f, 100.0f};
    // GPUでカリングするインスタンスが、平行光源の向きに落とす影の長さの上限。
    // この長さで届く範囲に影を使う場所がなければ、そのカスケードには描かない。短いほど多く省けるが、高い所にあるものの影が欠ける
    float max_shadow_length = 50.0f;
    // 環境光。どのライトにも照らされていない面の明るさとして、ライトの結果に足す
    Color ambient = Color(0.25f, 0.25f, 0.25f, 1.0f);
};
}
