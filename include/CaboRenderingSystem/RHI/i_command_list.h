#pragma once
#include "CaboRenderingSystem/RHI/rhi_types.h"

namespace CRS
{
/// <summary>
/// 描画コマンドを記録するInterfaceです。当面はフレームに1本です（IRenderDevice::BeginCommandListで取得します）。
/// </summary>
class ICommandList
{
public:
    virtual ~ICommandList() = default;

    /// <summary>
    /// ネイティブのコマンドリストです。D3D12では ID3D12GraphicsCommandList* にキャストして使います。
    /// AddRefしていないのでReleaseしないでください。記録中（BeginFrame〜EndFrame）だけ有効です。
    /// <para>直接コマンドを積むと、CRS側が覚えている状態（バインド中のPSOやルートシグネチャ、
    /// ディスクリプタヒープ、リソースの状態）とずれることがあります。使ったあとは必要な状態を戻してください。</para>
    /// </summary>
    virtual void *GetNativeCommandList() const = 0;

    /// <summary>
    /// テクスチャの状態を切り替えます（描画先にする前、シェーダーで読む前など）。
    /// 今の状態と同じ場合と、外部から取り込んだ状態固定のテクスチャの場合は何もしません。
    /// </summary>
    virtual void Transition(TextureHandle texture, ResourceState state) = 0;
    /// <summary>
    /// バッファの状態を切り替えます。今の状態と同じ場合と、Upload / Readbackのバッファ（状態が固定）の場合は何もしません。
    /// </summary>
    virtual void Transition(BufferHandle buffer, ResourceState state) = 0;

    /// <summary>
    /// 描画先を設定し、必要ならクリアします。描画先のTransitionは先に済ませておきます。
    /// </summary>
    virtual void BeginRenderPass(const RenderPassDesc &desc) = 0;
    /// <summary>
    /// BeginRenderPassで始めた描画を終えます。今は何もしませんが、将来の状態の自動解決のために対にして呼んでください。
    /// </summary>
    virtual void EndRenderPass() = 0;

    /// <summary>
    /// 描画する範囲を設定します。
    /// </summary>
    virtual void SetViewport(const Viewport &viewport) = 0;
    /// <summary>
    /// 描画を切り抜く範囲を設定します。
    /// </summary>
    virtual void SetScissor(const ScissorRect &scissor) = 0;

    /// <summary>
    /// PSOを設定します。トポロジ（三角形 / 線）もPSOの設定から決まります。
    /// </summary>
    virtual void SetPipelineState(PipelineStateHandle pipeline_state) = 0;
    /// <summary>
    /// 定数・テクスチャ・サンプラーをまとめて設定します。CPUの定数とディスクリプタは、ここでこのフレーム用のリングにコピーされます。
    /// </summary>
    virtual void SetBindings(const Bindings &bindings) = 0;

    /// <summary>
    /// GPUにある頂点バッファを設定します。
    /// </summary>
    virtual void SetVertexBuffer(BufferHandle buffer, uint32_t stride, uint64_t offset = 0) = 0;
    /// <summary>
    /// CPUの頂点データをその場でアップロードして使います（線やUIなど、毎フレーム作り直すもの）。
    /// </summary>
    virtual void SetVertexData(const TransientVertices &vertices) = 0;
    /// <summary>
    /// インデックスバッファを設定します。インデックスは32bit固定です。
    /// </summary>
    virtual void SetIndexBuffer(BufferHandle buffer, uint64_t offset = 0) = 0;

    /// <summary>
    /// インデックスなしで描画します。
    /// </summary>
    virtual void Draw(uint32_t vertex_count, uint32_t instance_count = 1, uint32_t first_vertex = 0,
                      uint32_t first_instance = 0) = 0;
    /// <summary>
    /// インデックスバッファを使って描画します。
    /// </summary>
    /// <param name="base_vertex">インデックスの値に足す頂点番号（サブメッシュが頂点バッファの途中から始まる場合など）</param>
    virtual void DrawIndexed(uint32_t index_count, uint32_t instance_count = 1, uint32_t first_index = 0,
                             int32_t base_vertex = 0, uint32_t first_instance = 0) = 0;
    /// <summary>
    /// インデックスバッファを使って描画します。引数（DrawIndexedArguments）はGPUのバッファから読むので、描く数をGPUで決められます。
    /// バッファはBufferUsage::Indirectで作り、IndirectArgumentへのTransitionを先に済ませておきます。
    /// 描く数はCPUからは分からないので、プロファイラは描画の回数だけを数えます。
    /// </summary>
    /// <param name="offset">引数の先頭のバイト位置（4の倍数）</param>
    virtual void DrawIndexedIndirect(BufferHandle arguments, uint64_t offset = 0) = 0;

    /// <summary>
    /// コンピュートシェーダーのPSOを設定します（CreateComputePipelineStateで作ったもの）。
    /// </summary>
    virtual void SetComputePipelineState(PipelineStateHandle pipeline_state) = 0;
    /// <summary>
    /// コンピュートシェーダーに定数・リソース・UAV・サンプラーをまとめて設定します。形はSetBindingsと同じです。
    /// </summary>
    virtual void SetComputeBindings(const Bindings &bindings) = 0;
    /// <summary>
    /// コンピュートシェーダーを実行します。引数はスレッドグループの数です。
    /// </summary>
    virtual void Dispatch(uint32_t group_count_x, uint32_t group_count_y = 1, uint32_t group_count_z = 1) = 0;
    /// <summary>
    /// 前のDispatchの書き込みが終わってから次の読み書きをするよう待ちます（同じUAVを続けて使う場合）。
    /// </summary>
    virtual void UavBarrier(BufferHandle buffer) = 0;
    /// <summary>
    /// 前のDispatchの書き込みが終わってから次の読み書きをするよう待ちます（同じUAVを続けて使う場合）。
    /// </summary>
    virtual void UavBarrier(TextureHandle texture) = 0;

    /// <summary>
    /// GPU上でバッファの一部をコピーします。状態の切り替え（CopyDest / CopySource）は呼び出し側で先に行います。
    /// コピー先はGpuOnlyのバッファだけです。コピー元がUploadなら今のフレームのコピーを使います。
    /// </summary>
    virtual void CopyBuffer(BufferHandle dst, uint64_t dst_offset, BufferHandle src, uint64_t src_offset,
                            uint64_t size) = 0;

    /// <summary>
    /// PIXなどのデバッガーで見える区切りを始めます。EndDebugEventと対にします。
    /// </summary>
    virtual void BeginDebugEvent(const char *name) = 0;
    /// <summary>
    /// BeginDebugEventで始めた区切りを終えます。
    /// </summary>
    virtual void EndDebugEvent() = 0;

    /// <summary>
    /// GPU時間と描画数を測る区間を始めます。EndProfileScopeと対にします。入れ子にできます。
    /// PIXなどのデバッガーにも同じ名前の区切りとして見えます。プロファイラが無効なら区切りだけを記録します。
    /// </summary>
    virtual void BeginProfileScope(const char *name) = 0;
    /// <summary>
    /// BeginProfileScopeで始めた区間を終えます。
    /// </summary>
    virtual void EndProfileScope() = 0;
};

/// <summary>
/// コンストラクタでBeginProfileScope、デストラクタでEndProfileScopeを呼ぶ補助です。
/// </summary>
class ProfileScope
{
    ICommandList &m_command_list_;

public:
    ProfileScope(ICommandList &command_list, const char *name) : m_command_list_(command_list)
    {
        m_command_list_.BeginProfileScope(name);
    }
    ~ProfileScope()
    {
        m_command_list_.EndProfileScope();
    }

    ProfileScope(const ProfileScope &) = delete;
    ProfileScope &operator=(const ProfileScope &) = delete;
};
}
