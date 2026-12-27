#pragma once
#include "CaboRenderingSystem/export.h"
#include <vector>

#include "CaboRenderingSystem/Pipeline/render_stages.h"
#include "CaboRenderingSystem/Pipeline/render_view.h"
#include "CaboRenderingSystem/RHI/gpu_resources.h"
#include "CaboRenderingSystem/RHI/i_command_list.h"

namespace CRS
{
/// <summary>
/// インスタンス描画のうち、ビューから見えるインスタンスだけをComputeShaderで選びます。
/// 対象はMeshRendererData::instance_boundsが設定されたメッシュで、描く数はGPUが決めて間接描画の引数に書きます。
/// </summary>
class CRS_API InstanceCullingStage
{
public:
    // DLLから公開するクラスはコピー関数も実体化されるので、コピーできないことを明示する
    InstanceCullingStage(const InstanceCullingStage &) = delete;
    InstanceCullingStage &operator=(const InstanceCullingStage &) = delete;

private:
    // 1つのビューの1つのメッシュに使うバッファ。毎フレーム先頭から使い回す
    struct BufferSet
    {
        StructuredBuffer<uint32_t> visible_instances;
        Buffer arguments;
        // 描画数を0にした引数。フレームごとにargumentsへコピーする
        StructuredBuffer<DrawIndexedArguments> initial_arguments;
    };

    IRenderDevice &m_device_;
    PipelineStateHandle m_pipeline_state_;
    std::vector<BufferSet> m_buffer_sets_;
    size_t m_next_buffer_set_ = 0;

    // 次のバッファを取り出す。小さければ作り直す
    BufferSet &AcquireBuffers(uint32_t instance_count, uint32_t range_count);

public:
    /// <param name="shader">instance_culling.computeのCSMain。無効ならカリングせず、全インスタンスを描きます</param>
    InstanceCullingStage(IRenderDevice &device, ShaderHandle shader);

    /// <summary>
    /// フレームの始めに呼び、バッファを先頭から使い直すようにします。
    /// </summary>
    void BeginFrame();
    /// <summary>
    /// 見えるインスタンスを選ぶコマンドを記録します。描画の途中（BeginRenderPassとEndRenderPassの間）では呼べません。
    /// 影のビューでは、ライトの手前から影を落とすものを消さないよう、near平面を判定しません。
    /// </summary>
    /// <param name="visible">CullingStage::Cullの結果（meshesの番号）</param>
    /// <returns>visibleと同じ並びの結果。カリングしないメッシュの要素は無効なハンドルになります</returns>
    std::vector<CulledInstances> Cull(ICommandList &command_list, const RenderView &view,
                                      const std::vector<uint32_t> &visible,
                                      const std::vector<MeshRendererData> &meshes);
};
}
