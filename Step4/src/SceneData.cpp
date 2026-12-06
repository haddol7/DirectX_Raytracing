#include "SceneData.h"
#include "Utils.h"
#include <fstream>
#include <stdexcept>
#include <cmath>

namespace
{
template<class T> void ReadArray(std::ifstream& file, std::vector<T>& values, size_t count)
{
    if (count > 100000000) throw std::runtime_error("Scene array is too large");
    values.resize(count);
    file.read(reinterpret_cast<char*>(values.data()), count * sizeof(T));
    if (!file) throw std::runtime_error("Truncated scene package");
}

template<class T> void UploadArray(D3D12Global& d3d, ID3D12Resource** buffer, const std::vector<T>& values)
{
    D3D12BufferCreateInfo info(values.size() * sizeof(T), D3D12_HEAP_TYPE_UPLOAD,
        D3D12_RESOURCE_STATE_GENERIC_READ);
    D3DResources::Create_Buffer(d3d, info, buffer);
    void* mapped = nullptr;
    Utils::Validate((*buffer)->Map(0, nullptr, &mapped), L"Map scene array failed");
    memcpy(mapped, values.data(), info.size);
    (*buffer)->Unmap(0, nullptr);
}


}

void LoadScenePackage(const std::string& filename, Model& model)
{
    std::ifstream file(filename, std::ios::binary);
    if (!file) throw std::runtime_error("Scene package missing: " + filename);
    char magic[4]; uint32_t h[11];
    file.read(magic, 4); file.read(reinterpret_cast<char*>(h), sizeof(h));
    if (!file || memcmp(magic, "ARP4", 4) || h[0] != 1)
        throw std::runtime_error("Unsupported scene package version");
    if (!h[1] || !h[2] || h[2] % 3 || !h[3] || !h[4] || !h[5]
        || !h[6] || h[6] > 2048 || !h[7] || h[7] > 256
        || !h[8] || h[8] > 4096 || !h[9] || h[9] > 2048)
        throw std::runtime_error("Invalid scene counts");
    ReadArray(file, model.vertices, h[1]); ReadArray(file, model.indices, h[2]);
    ReadArray(file, model.materials, h[5]); ReadArray(file, model.triangleMaterials, h[2] / 3);
    ReadArray(file, model.meshes, h[3]); ReadArray(file, model.instances, h[4]);
    file.read(reinterpret_cast<char*>(&model.camera), sizeof(CameraData));
    file.read(reinterpret_cast<char*>(&model.scene), sizeof(SceneConstants));
    file.read(reinterpret_cast<char*>(model.rectangleLight), sizeof(model.rectangleLight));
    model.textureSize = h[6]; model.textureLayers = h[7];
    if (model.scene.environmentWidth != h[8] || model.scene.environmentHeight != h[9])
        throw std::runtime_error("Environment header mismatch");
    ReadArray(file, model.albedoPixels, size_t(h[6]) * h[6] * h[7] * 4);
    ReadArray(file, model.environmentPixels, size_t(h[8]) * h[9]);
    ReadArray(file, model.environmentCdf, size_t(h[8]) * h[9] + 1);
    if (file.peek() != EOF) throw std::runtime_error("Unexpected data after scene package");
    for (const auto& mesh : model.meshes)
    {
        if (uint64_t(mesh.vertexOffset) + mesh.vertexCount > model.vertices.size()
            || uint64_t(mesh.indexOffset) + mesh.indexCount > model.indices.size()
            || mesh.indexCount % 3 || uint64_t(mesh.triangleOffset) + mesh.indexCount / 3 > model.triangleMaterials.size())
            throw std::runtime_error("Mesh buffer range is invalid");
        for (uint32_t j = 0; j < mesh.indexCount; ++j)
            if (model.indices[mesh.indexOffset + j] >= mesh.vertexCount) throw std::runtime_error("Invalid local vertex index");
    }
    for (const auto& instance : model.instances)
    {
        if (instance.meshIndex >= model.meshes.size()) throw std::runtime_error("Invalid instance mesh");
        for (float value : instance.transform) if (!std::isfinite(value)) throw std::runtime_error("Invalid transform");
    }
    for (auto id : model.triangleMaterials)
        if (id >= model.materials.size()) throw std::runtime_error("Invalid triangle material");
    if (model.environmentCdf.front() != 0 || model.environmentCdf.back() != 1)
        throw std::runtime_error("Invalid environment CDF endpoints");
}

void CreateSceneResources(D3D12Global& d3d, D3D12Resources& resources, const Model& model)
{
    UploadArray(d3d, &resources.meshData, model.meshes);
    std::vector<InstanceData> instances;
    for (const auto& source : model.instances)
    {
        const auto m = source.transform;
        float determinant = m[0] * (m[5]*m[10]-m[6]*m[9])
            - m[1] * (m[4]*m[10]-m[6]*m[8]) + m[2] * (m[4]*m[9]-m[5]*m[8]);
        if (fabsf(determinant) < 1e-12f) throw std::runtime_error("Singular instance transform");
        instances.push_back({source.meshIndex, determinant < 0 ? -1.0f : 1.0f, {0,0}});
    }
    UploadArray(d3d, &resources.instanceData, instances);
}
