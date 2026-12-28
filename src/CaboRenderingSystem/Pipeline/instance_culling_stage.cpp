#include "pch.h"
#include "CaboRenderingSystem/Pipeline/instance_culling_stage.h"

#include <algorithm>
#include <bit>
#include <optional>

namespace CRS
{
namespace
{
constexpr uint32_t kThreadGroupSize = 64;

// instance_culling.computeのcbuffer Cullingと同じ並び
struct CullingConstants
{
    // xyz: 内側を向く法線, w: 原点からの距離。left, right, bottom, top, near, far
    std::array<Vector4, 6> planes;
    uint32_t instance_count = 0;
    uint32_t range_count = 0;
    uint32_t padding[2] = {};
    std::array<Vector4, 6> receiver_planes;
    Vector4 shadow_sweep;
};

/// <summary>
/// ビュー射影行列から、視錐台の6平面をワールド座標で取り出します。
/// </summary>
std::array<Vector4, 6> ExtractFrustumPlanes(const RenderView &view)
{
    const auto &m = view.view_projection;
    const Vector4 x(m._11, m._21, m._31, m._41);
    const Vector4 y(m._12, m._22, m._32, m._42);
    const Vector4 z(m._13, m._23, m._33, m._43);
    const Vector4 w(m._14, m._24, m._34, m._44);

    std::array<Vector4, 6> planes = {w + x, w - x, w + y, w - y, z, w - z};
    for (auto &plane : planes)
    {
        const float length = Vector3(plane.x, plane.y, plane.z).Length();
        if (length > 0.0f)
            plane /= length;
    }

    // すべてが内側になる平面に置き換えて、判定しないようにする
    if (view.kind == RenderViewKind::Shadow)
        planes[4] = Vector4(0, 0, 0, 1);
    return planes;
}
}

InstanceCullingStage::InstanceCullingStage(IRenderDevice &device, const ShaderHandle shader) : m_device_(device)
{
    if (shader.IsValid())
        m_pipeline_state_ = device.CreateComputePipelineState({shader});
}

void InstanceCullingStage::BeginFrame()
{
    m_next_buffer_set_ = 0;
}

InstanceCullingStage::BufferSet &InstanceCullingStage::AcquireBuffers(const uint32_t instance_count,
                                                                      const uint32_t range_count)
{
    if (m_next_buffer_set_ >= m_buffer_sets_.size())
        m_buffer_sets_.emplace_back();
    auto &buffers = m_buffer_sets_[m_next_buffer_set_++];

    // インスタンスが少しずつ増えても毎回作り直さないよう、2の累乗に切り上げる
    if (buffers.visible_instances.Count() < instance_count)
    {
        buffers.visible_instances = StructuredBuffer<uint32_t>(m_device_, std::bit_ceil(instance_count),
                                                               MemoryType::GpuOnly, BufferUsage::ReadWrite,
                                                               "CRS VisibleInstances");
    }

    if (buffers.initial_arguments.Count() < range_count)
    {
        buffers.initial_arguments = StructuredBuffer<DrawIndexedArguments>(
            m_device_, range_count, MemoryType::Upload, BufferUsage::None, "CRS InitialDrawArguments");
        BufferDesc desc;
        desc.size = sizeof(DrawIndexedArguments) * range_count;
        desc.usage = BufferUsage::Raw | BufferUsage::ReadWrite | BufferUsage::Indirect;
        desc.debug_name = "CRS DrawArguments";
        buffers.arguments = Buffer(m_device_, desc);
    }
    return buffers;
}

std::vector<CulledInstances> InstanceCullingStage::Cull(ICommandList &command_list, const RenderView &view,
                                                        const std::vector<uint32_t> &visible,
                                                        const std::vector<MeshRendererData> &meshes)
{
    std::vector<CulledInstances> results(visible.size());
    if (!m_pipeline_state_.IsValid())
        return results;

    CullingConstants constants;
    std::optional<ProfileScope> scope;
    for (size_t i = 0; i < visible.size(); ++i)
    {
        const auto &mesh = meshes[visible[i]];
        if (!mesh.instance_bounds.IsValid() || mesh.ranges.empty() || mesh.instance_count == 0)
            continue;

        const auto range_count = static_cast<uint32_t>(mesh.ranges.size());
        auto &buffers = AcquireBuffers(mesh.instance_count, range_count);
        if (!buffers.visible_instances.IsValid() || !buffers.arguments.IsValid() ||
            !buffers.initial_arguments.IsValid())
            continue;

        if (!scope)
        {
            scope.emplace(command_list, "Instance Culling");
            constants.planes = ExtractFrustumPlanes(view);
            constants.receiver_planes = view.receiver_planes;
            constants.shadow_sweep = Vector4(view.shadow_sweep.x, view.shadow_sweep.y, view.shadow_sweep.z, 0);
        }

        std::vector<DrawIndexedArguments> initial_arguments;
        initial_arguments.reserve(range_count);
        for (const auto &range : mesh.ranges)
            initial_arguments.push_back({range.index_count, 0, range.first_index, range.base_vertex, 0});
        buffers.initial_arguments.Set(initial_arguments);

        const auto arguments = buffers.arguments.GetHandle();
        const auto visible_instances = buffers.visible_instances.GetHandle();
        command_list.Transition(arguments, ResourceState::CopyDest);
        command_list.CopyBuffer(arguments, 0, buffers.initial_arguments.GetHandle(), 0,
                                sizeof(DrawIndexedArguments) * range_count);

        command_list.Transition(arguments, ResourceState::UnorderedAccess);
        command_list.Transition(visible_instances, ResourceState::UnorderedAccess);
        command_list.Transition(mesh.instance_bounds, ResourceState::ShaderResource);

        constants.instance_count = mesh.instance_count;
        constants.range_count = range_count;

        Bindings bindings;
        bindings.constants[0] = ConstantBinding::FromValue(constants);
        bindings.resources[0].buffer = mesh.instance_bounds;
        bindings.unordered_access[0].buffer = visible_instances;
        bindings.unordered_access[1].buffer = arguments;
        command_list.SetComputePipelineState(m_pipeline_state_);
        command_list.SetComputeBindings(bindings);
        command_list.Dispatch((mesh.instance_count + kThreadGroupSize - 1) / kThreadGroupSize);

        command_list.Transition(arguments, ResourceState::IndirectArgument);
        command_list.Transition(visible_instances, ResourceState::ShaderResource);
        results[i] = {visible_instances, arguments};
    }
    return results;
}
}
