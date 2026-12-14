#include "MeshModel.h"
#include "Check.h"
#include "MeshVS.h"
#include "MeshPS.h"
#include <algorithm>
#include <cmath>
#include <climits>
#include <cstring>

static DirectX::XMFLOAT4X4 FrameModel(const MeshData& mesh, float aspect)
{
    using namespace DirectX;
    XMVECTOR low = XMLoadFloat3(&mesh.vertices.at(0).position);
    XMVECTOR high = low;
    for (const auto& vertex : mesh.vertices)
    {
        const auto p = XMLoadFloat3(&vertex.position);
        low = XMVectorMin(low, p);
        high = XMVectorMax(high, p);
    }
    const auto center = XMVectorScale(XMVectorAdd(low, high), 0.5f);
    const float diameter = XMVectorGetX(XMVector3Length(XMVectorSubtract(high, low)));
    if (!(diameter > 0) || !std::isfinite(diameter))
        throw std::runtime_error("Invalid model bounds");
    const auto world = XMMatrixTranslationFromVector(XMVectorNegate(center)) * XMMatrixScalingFromVector(XMVectorReplicate(2 / diameter));
    const auto view = XMMatrixLookAtLH(XMVectorSet(1.7f, 1.2f, -2.6f, 1), XMVectorZero(), XMVectorSet(0, 1, 0, 0));
    const auto projection = XMMatrixPerspectiveFovLH(XM_PIDIV4, aspect, 0.1f, 10.0f);
    XMFLOAT4X4 matrix;
    XMStoreFloat4x4(&matrix, world * view * projection);
    return matrix;
}

MeshModel::MeshModel(ID3D12Device* device, DXGI_FORMAT colorFormat, float aspectRatio, const MeshData& mesh)
{
    CreateRootSignature(device);
    CreatePipelineState(device, colorFormat);
    CreateGeometryBuffers(device, mesh);
    transform = FrameModel(mesh, aspectRatio);
}

void MeshModel::CreateRootSignature(ID3D12Device* device)
{
    D3D12_ROOT_PARAMETER matrix{};
    matrix.ParameterType = D3D12_ROOT_PARAMETER_TYPE_32BIT_CONSTANTS;
    matrix.Constants.Num32BitValues = 16;
    matrix.ShaderVisibility = D3D12_SHADER_VISIBILITY_VERTEX;
    D3D12_ROOT_SIGNATURE_DESC root{};
    root.NumParameters = 1;
    root.pParameters = &matrix;
    root.Flags = D3D12_ROOT_SIGNATURE_FLAG_ALLOW_INPUT_ASSEMBLER_INPUT_LAYOUT;
    Microsoft::WRL::ComPtr<ID3DBlob> serialized;
    Check(D3D12SerializeRootSignature(&root, D3D_ROOT_SIGNATURE_VERSION_1, &serialized, nullptr),
        "Serialize root signature");
    Check(device->CreateRootSignature(0, serialized->GetBufferPointer(), serialized->GetBufferSize(),
        IID_PPV_ARGS(&rootSignature)), "CreateRootSignature");
}

void MeshModel::CreatePipelineState(ID3D12Device* device, DXGI_FORMAT colorFormat)
{
    const D3D12_INPUT_ELEMENT_DESC layout[] = {
        {"POSITION", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, offsetof(Vertex, position), D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0},
        {"COLOR", 0, DXGI_FORMAT_R32G32B32A32_FLOAT, 0, offsetof(Vertex, color), D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0},
    };
    D3D12_GRAPHICS_PIPELINE_STATE_DESC pso{};
    pso.pRootSignature = rootSignature.Get();
    pso.VS = {MeshVS, sizeof(MeshVS)};
    pso.PS = {MeshPS, sizeof(MeshPS)};
    pso.InputLayout = {layout, _countof(layout)};
    pso.PrimitiveTopologyType = D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE;
    pso.RasterizerState.FillMode = D3D12_FILL_MODE_SOLID;
    pso.RasterizerState.CullMode = D3D12_CULL_MODE_NONE;
    pso.RasterizerState.DepthClipEnable = TRUE;
    auto& blend = pso.BlendState.RenderTarget[0];
    blend.SrcBlend = blend.SrcBlendAlpha = D3D12_BLEND_ONE;
    blend.DestBlend = blend.DestBlendAlpha = D3D12_BLEND_ZERO;
    blend.BlendOp = blend.BlendOpAlpha = D3D12_BLEND_OP_ADD;
    blend.LogicOp = D3D12_LOGIC_OP_NOOP;
    blend.RenderTargetWriteMask = D3D12_COLOR_WRITE_ENABLE_ALL;
    pso.DepthStencilState.DepthEnable = TRUE;
    pso.DepthStencilState.DepthWriteMask = D3D12_DEPTH_WRITE_MASK_ALL;
    pso.DepthStencilState.DepthFunc = D3D12_COMPARISON_FUNC_LESS;
    pso.DSVFormat = DXGI_FORMAT_D32_FLOAT;
    pso.NumRenderTargets = 1;
    pso.RTVFormats[0] = colorFormat;
    pso.SampleMask = UINT_MAX;
    pso.SampleDesc.Count = 1;
    Check(device->CreateGraphicsPipelineState(&pso, IID_PPV_ARGS(&pipeline)), "CreateGraphicsPipelineState");
}

static Microsoft::WRL::ComPtr<ID3D12Resource> CreateUploadBuffer(
    ID3D12Device* device, const void* data, size_t byteCount)
{
    D3D12_HEAP_PROPERTIES heap{};
    heap.Type = D3D12_HEAP_TYPE_UPLOAD;
    heap.CreationNodeMask = heap.VisibleNodeMask = 1;
    D3D12_RESOURCE_DESC buffer{};
    buffer.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER;
    buffer.Width = byteCount;
    buffer.Height = 1;
    buffer.DepthOrArraySize = 1;
    buffer.MipLevels = 1;
    buffer.SampleDesc.Count = 1;
    buffer.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
    Microsoft::WRL::ComPtr<ID3D12Resource> resource;
    Check(device->CreateCommittedResource(&heap, D3D12_HEAP_FLAG_NONE, &buffer,
        D3D12_RESOURCE_STATE_GENERIC_READ, nullptr, IID_PPV_ARGS(&resource)), "Create upload buffer");
    void* destination = nullptr;
    D3D12_RANGE noCpuReads{0, 0};
    Check(resource->Map(0, &noCpuReads, &destination), "Map upload buffer");
    std::memcpy(destination, data, byteCount);
    resource->Unmap(0, nullptr);
    return resource;
}

void MeshModel::CreateGeometryBuffers(ID3D12Device* device, const MeshData& mesh)
{
    const size_t vertexCount = mesh.vertices.size();
    const size_t numIndices = mesh.indices.size();
    if (vertexCount == 0 || numIndices == 0)
        throw std::invalid_argument("Mesh requires vertices and indices");

    // D3D12 buffer views store their byte lengths in UINT fields.
    if (vertexCount > UINT_MAX / sizeof(Vertex) || numIndices > UINT_MAX / sizeof(std::uint32_t))
        throw std::length_error("Mesh exceeds the D3D12 buffer view size limit");

    const UINT vertexBytes = static_cast<UINT>(vertexCount * sizeof(Vertex));
    const UINT indexBytes = static_cast<UINT>(numIndices * sizeof(std::uint32_t));
    vertexBuffer = CreateUploadBuffer(device, mesh.vertices.data(), vertexBytes);
    vertexView = {vertexBuffer->GetGPUVirtualAddress(), vertexBytes, sizeof(Vertex)};
    indexBuffer = CreateUploadBuffer(device, mesh.indices.data(), indexBytes);
    indexView = {indexBuffer->GetGPUVirtualAddress(), indexBytes, DXGI_FORMAT_R32_UINT};
    indexCount = static_cast<UINT>(numIndices);
}

void MeshModel::Draw(ID3D12GraphicsCommandList* list) const
{
    list->SetPipelineState(pipeline.Get());
    list->SetGraphicsRootSignature(rootSignature.Get());
    list->SetGraphicsRoot32BitConstants(0, 16, &transform, 0);
    list->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    list->IASetVertexBuffers(0, 1, &vertexView);
    list->IASetIndexBuffer(&indexView);
    list->DrawIndexedInstanced(indexCount, 1, 0, 0, 0);
}
