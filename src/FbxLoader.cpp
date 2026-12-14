#include "FbxLoader.h"
#include "ufbx.h"
#include <algorithm>
#include <memory>
#include <stdexcept>

static void AppendMesh(const ufbx_node& node, MeshData& output)
{
    const ufbx_mesh& mesh = *node.mesh;
    if (mesh.num_triangles == 0)
        return;
    if (mesh.num_indices > UINT32_MAX - output.vertices.size())
        throw std::length_error("Too many FBX vertices");

    // FBX polygon corners can have distinct colors or normals at the same position.
    const auto base = static_cast<std::uint32_t>(output.vertices.size());
    const auto normalMatrix = ufbx_matrix_for_normals(&node.geometry_to_world);
    for (size_t corner = 0; corner < mesh.num_indices; ++corner)
    {
        const auto local = ufbx_get_vertex_vec3(&mesh.vertex_position, corner);
        const auto p = ufbx_transform_position(&node.geometry_to_world, local);
        const auto n = ufbx_get_vertex_vec3(&mesh.vertex_normal, corner);
        const auto normal = ufbx_vec3_normalize(ufbx_transform_direction(&normalMatrix, n));
        const double light = 0.45 + 0.55 * std::clamp(normal.x * 0.3 + normal.y * 0.8 - normal.z * 0.5, 0.0, 1.0);
        const ufbx_vec4 tint = mesh.vertex_color.exists
            ? ufbx_get_vertex_vec4(&mesh.vertex_color, corner) : ufbx_vec4{0.95, 0.65, 0.24, 1};
        output.vertices.push_back({{float(p.x), float(p.y), float(p.z)},
            {float(tint.x * light), float(tint.y * light), float(tint.z * light), 1}});
    }

    std::vector<std::uint32_t> corners(mesh.max_face_triangles * 3);
    for (const ufbx_face& face : mesh.faces)
    {
        if (face.num_indices < 3)
            continue;
        const size_t triangles = ufbx_triangulate_face(corners.data(), corners.size(), &mesh, face);
        for (size_t i = 0; i < triangles * 3; ++i)
            output.indices.push_back(base + corners[i]);
    }
}

MeshData FbxLoader::Load(const std::filesystem::path& path)
{
    ufbx_load_opts options{};
    options.file_format = UFBX_FILE_FORMAT_FBX;
    options.generate_missing_normals = true;
    options.target_axes = ufbx_axes_left_handed_y_up;
    ufbx_error error{};
    const std::string filename = path.u8string();
    std::unique_ptr<ufbx_scene, decltype(&ufbx_free_scene)> scene(
        ufbx_load_file(filename.c_str(), &options, &error), ufbx_free_scene);
    if (!scene)
    {
        char reason[1024]{};
        ufbx_format_error(reason, sizeof(reason), &error);
        throw std::runtime_error(filename + "\n" + reason);
    }

    MeshData result;
    for (const ufbx_node* node : scene->nodes)
        if (node->mesh)
            AppendMesh(*node, result);
    if (result.indices.empty())
        throw std::runtime_error("No triangles in " + filename);
    return result;
}
