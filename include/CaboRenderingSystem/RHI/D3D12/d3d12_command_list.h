#pragma once
#include "CaboRenderingSystem/export.h"
#include "CaboRenderingSystem/RHI/i_command_list.h"
#include "CaboRenderingSystem/RHI/D3D12/d3d12_common.h"

namespace CRS
{
class D3D12RenderDevice;

/// <summary>
/// ICommandListのD3D12実装です。ルートシグネチャとディスクリプタヒープの設定はこの中に隠します。
/// </summary>
class CRS_API D3D12CommandList final : public ICommandList
{
public:
    // DLLから公開するクラスはコピー関数も実体化されるので、コピーできないことを明示する
    D3D12CommandList(const D3D12CommandList &) = delete;
    D3D12CommandList &operator=(const D3D12CommandList &) = delete;

private:
    D3D12RenderDevice &m_device_;
    ComPtr<ID3D12GraphicsCommandList> m_list_;

    // 同じ設定を何度も送らないよう、最後に設定したものを覚えておく
    PipelineStateHandle m_current_pipeline_state_;
    PrimitiveTopology m_current_topology_ = PrimitiveTopology::TriangleList;
    bool m_root_state_bound_ = false;

    // ディスクリプタヒープと共通ルートシグネチャ（グラフィックス / コンピュートの両方）を、まだなら設定する
    void BindRootState();
    // Bindingsをルートパラメーターに設定する。computeならSetComputeRoot*を使う
    void BindParameters(const Bindings &bindings, bool compute);

public:
    void *GetNativeCommandList() const override
    {
        return m_list_.Get();
    }

    /// <summary>
    /// デバイスが作ったコマンドリストを包みます。D3D12RenderDeviceの中からだけ作ります。
    /// </summary>
    D3D12CommandList(D3D12RenderDevice &device, ComPtr<ID3D12GraphicsCommandList> list);

    /// <summary>
    /// D3D12のコマンドリストです。外部のライブラリ（ImGuiなど）に直接記録させるときに使います。
    /// </summary>
    ID3D12GraphicsCommandList *Native() const
    {
        return m_list_.Get();
    }

    /// <summary>
    /// 覚えている設定（PSO、ルートシグネチャ）を捨て、次の呼び出しで設定し直すようにします。
    /// フレームの始めや、外部（ImGuiなど）が同じコマンドリストに記録した後に呼びます。
    /// </summary>
    void InvalidateState();

    // ---- ICommandListの実装（説明はICommandListを参照） ----
    void Transition(TextureHandle texture, ResourceState state) override;
    void Transition(BufferHandle buffer, ResourceState state) override;

    void BeginRenderPass(const RenderPassDesc &desc) override;
    void EndRenderPass() override;

    void SetViewport(const Viewport &viewport) override;
    void SetScissor(const ScissorRect &scissor) override;

    void SetPipelineState(PipelineStateHandle pipeline_state) override;
    void SetBindings(const Bindings &bindings) override;

    void SetComputePipelineState(PipelineStateHandle pipeline_state) override;
    void SetComputeBindings(const Bindings &bindings) override;
    void Dispatch(uint32_t group_count_x, uint32_t group_count_y = 1, uint32_t group_count_z = 1) override;
    void UavBarrier(BufferHandle buffer) override;
    void UavBarrier(TextureHandle texture) override;

    void SetVertexBuffer(BufferHandle buffer, uint32_t stride, uint64_t offset = 0) override;
    void SetVertexData(const TransientVertices &vertices) override;
    void SetIndexBuffer(BufferHandle buffer, uint64_t offset = 0) override;

    void Draw(uint32_t vertex_count, uint32_t instance_count = 1, uint32_t first_vertex = 0,
              uint32_t first_instance = 0) override;
    void DrawIndexed(uint32_t index_count, uint32_t instance_count = 1, uint32_t first_index = 0,
                     int32_t base_vertex = 0, uint32_t first_instance = 0) override;
    void DrawIndexedIndirect(BufferHandle arguments, uint64_t offset = 0) override;

    void CopyBuffer(BufferHandle dst, uint64_t dst_offset, BufferHandle src, uint64_t src_offset,
                    uint64_t size) override;

    void BeginDebugEvent(const char *name) override;
    void EndDebugEvent() override;

    void BeginProfileScope(const char *name) override;
    void EndProfileScope() override;
};
}