#pragma once
#include "FbxLoader.h"
#include <d3d12.h>
#include <wrl/client.h>
#include <cstddef>
#include <cstdint>

class MeshModel
{
public:
    MeshModel(ID3D12Device* device, DXGI_FORMAT colorFormat, float aspectRatio, const MeshData& mesh);
    void Draw(ID3D12GraphicsCommandList* list) const;
private:
    void CreateRootSignature(ID3D12Device* device);
    void CreatePipelineState(ID3D12Device* device, DXGI_FORMAT colorFormat);
    void CreateGeometryBuffers(ID3D12Device* device, const MeshData& mesh);
    DirectX::XMFLOAT4X4 transform{};

    Microsoft::WRL::ComPtr<ID3D12RootSignature> rootSignature;
    Microsoft::WRL::ComPtr<ID3D12PipelineState> pipeline;
    Microsoft::WRL::ComPtr<ID3D12Resource> vertexBuffer;
    D3D12_VERTEX_BUFFER_VIEW vertexView{};
    Microsoft::WRL::ComPtr<ID3D12Resource> indexBuffer;
    D3D12_INDEX_BUFFER_VIEW indexView{};
    UINT indexCount = 0;
};
