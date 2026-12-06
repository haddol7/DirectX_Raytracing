#include "MediumData.h"
#include "Utils.h"
#include <fstream>
#include <cmath>
#include <stdexcept>

void LoadMedium(const std::string& filename, MediumData& medium)
{
    std::ifstream file(filename, std::ios::binary);
    if (!file) throw std::runtime_error("Cannot open medium: " + filename);
    char magic[4]; uint32_t version;
    file.read(magic, 4); file.read(reinterpret_cast<char*>(&version), sizeof(version));
    if (!file || memcmp(magic, "ARV5", 4) || version != 1) throw std::runtime_error("Unsupported medium package");
    file.read(reinterpret_cast<char*>(&medium.constants), sizeof(MediumConstants));
    if (!file) throw std::runtime_error("Incomplete medium header: " + filename);
    auto& c = medium.constants;
    const float* low = &c.minimum.x; const float* high = &c.maximum.x;
    for (uint32_t i = 0; i < 3; ++i)
        if (!std::isfinite(low[i]) || !std::isfinite(high[i]) || high[i] <= low[i]) throw std::runtime_error("Invalid medium bounds");
    if (!std::isfinite(c.extinction) || c.extinction < 0 || !std::isfinite(c.albedo) || c.albedo < 0 || c.albedo > 1
        || !std::isfinite(c.anisotropy) || fabsf(c.anisotropy) > .95f || c.maxScatteringEvents > 64)
        throw std::runtime_error("Invalid medium coefficients");
    uint64_t count = 1;
    for (uint32_t d : c.resolution)
    {
        if (!d || d > 512) throw std::runtime_error("Invalid density resolution");
        count *= d;
    }
    if (count > 32000000) throw std::runtime_error("Density grid is too large");
    medium.density.resize(static_cast<size_t>(count));
    file.read(reinterpret_cast<char*>(medium.density.data()), count * sizeof(float));
    if (!file || file.peek() != EOF) throw std::runtime_error("Medium package length mismatch");
    float maximum = 0;
    for (float density : medium.density)
    {
        if (!std::isfinite(density) || density < 0) throw std::runtime_error("Density must be finite and nonnegative");
        maximum = max(maximum, density);
    }
    if (!std::isfinite(c.majorant) || c.majorant < maximum) throw std::runtime_error("Density majorant is too small");
}

void CreateMediumResources(D3D12Global& d3d, D3D12Resources& resources, const MediumData& medium)
{
    D3DResources::Create_Constant_Buffer(d3d, &resources.mediumCB, sizeof(MediumConstants));
    void* destination = nullptr;
    Utils::Validate(resources.mediumCB->Map(0, nullptr, &destination), L"Map medium constants failed");
    memcpy(destination, &medium.constants, sizeof(MediumConstants));
    resources.mediumCB->Unmap(0, nullptr);

    const auto& c = medium.constants;
    D3D12_RESOURCE_DESC desc = {};
    desc.Dimension = D3D12_RESOURCE_DIMENSION_TEXTURE3D;
    desc.Width = c.resolution[0]; desc.Height = c.resolution[1];
    desc.DepthOrArraySize = static_cast<UINT16>(c.resolution[2]);
    desc.MipLevels = 1; desc.Format = DXGI_FORMAT_R32_FLOAT; desc.SampleDesc.Count = 1;
    Utils::Validate(d3d.device->CreateCommittedResource(&DefaultHeapProperties, D3D12_HEAP_FLAG_NONE,
        &desc, D3D12_RESOURCE_STATE_COPY_DEST, nullptr, IID_PPV_ARGS(&resources.densityGrid)), L"Create density texture failed");
    D3D12_PLACED_SUBRESOURCE_FOOTPRINT footprint = {};
    UINT64 bytes = 0;
    d3d.device->GetCopyableFootprints(&desc, 0, 1, 0, &footprint, nullptr, nullptr, &bytes);
    ID3D12Resource* upload = nullptr;
    D3D12BufferCreateInfo info(bytes, D3D12_HEAP_TYPE_UPLOAD, D3D12_RESOURCE_STATE_GENERIC_READ);
    D3DResources::Create_Buffer(d3d, info, &upload);
    UINT8* mapped = nullptr;
    Utils::Validate(upload->Map(0, nullptr, reinterpret_cast<void**>(&mapped)), L"Map density upload failed");
    const size_t rowBytes = size_t(c.resolution[0]) * sizeof(float);
    const size_t slicePitch = size_t(footprint.Footprint.RowPitch) * c.resolution[1];
    for (uint32_t z = 0; z < c.resolution[2]; ++z)
        for (uint32_t y = 0; y < c.resolution[1]; ++y)
            memcpy(mapped + footprint.Offset + z * slicePitch + size_t(y) * footprint.Footprint.RowPitch,
                medium.density.data() + (size_t(z) * c.resolution[1] + y) * c.resolution[0], rowBytes);
    upload->Unmap(0, nullptr);
    D3D12_TEXTURE_COPY_LOCATION source = {}, target = {};
    source.pResource = upload; source.Type = D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT; source.PlacedFootprint = footprint;
    target.pResource = resources.densityGrid; target.Type = D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX;
    d3d.cmdList->CopyTextureRegion(&target, 0, 0, 0, &source, nullptr);
    D3D12_RESOURCE_BARRIER barrier = {};
    barrier.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
    barrier.Transition.pResource = resources.densityGrid;
    barrier.Transition.StateBefore = D3D12_RESOURCE_STATE_COPY_DEST;
    barrier.Transition.StateAfter = D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE;
    barrier.Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
    d3d.cmdList->ResourceBarrier(1, &barrier);
    resources.textureUploads.push_back(upload);
}
