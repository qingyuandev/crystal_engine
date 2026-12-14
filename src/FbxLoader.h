#pragma once
#include <DirectXMath.h>
#include <cstdint>
#include <filesystem>
#include <vector>

struct Vertex
{
    DirectX::XMFLOAT3 position;
    DirectX::XMFLOAT4 color;
};

struct MeshData
{
    std::vector<Vertex> vertices;
    std::vector<std::uint32_t> indices;
};

class FbxLoader
{
public:
    static MeshData Load(const std::filesystem::path& path);
};
