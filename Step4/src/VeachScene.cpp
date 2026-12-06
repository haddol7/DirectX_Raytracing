#include "SceneData.h"
#include <array>
#include <cmath>

namespace
{
using DirectX::XMFLOAT3;
constexpr float Pi = 3.14159265358979323846f;
using Transform = std::array<float, 12>;

XMFLOAT3 TransformPoint(const Transform& m, XMFLOAT3 p)
{
    return {
        m[0]*p.x + m[1]*p.y + m[2]*p.z + m[3],
        m[4]*p.x + m[5]*p.y + m[6]*p.z + m[7],
        m[8]*p.x + m[9]*p.y + m[10]*p.z + m[11]
    };
}

void AddTriangle(Model& model, uint32_t a, uint32_t b, uint32_t c, uint32_t material)
{
    model.indices.insert(model.indices.end(), {a, b, c});
    model.triangleMaterials.push_back(material);
}

void AddBox(Model& model, const Transform& transform, uint32_t material)
{
    constexpr XMFLOAT3 corners[] = {
        {-1, -1, -1}, {1, -1, -1}, {1, 1, -1}, {-1, 1, -1},
        {-1, -1, 1}, {1, -1, 1}, {1, 1, 1}, {-1, 1, 1}
    };
    constexpr uint32_t faces[][4] = {
        {0, 3, 2, 1}, {4, 5, 6, 7}, {0, 1, 5, 4},
        {3, 7, 6, 2}, {0, 4, 7, 3}, {1, 2, 6, 5}
    };
    const uint32_t start = static_cast<uint32_t>(model.vertices.size());
    for (auto corner : corners)
        model.vertices.push_back({TransformPoint(transform, corner), {}});
    for (const auto& f : faces)
    {
        AddTriangle(model, start + f[0], start + f[1], start + f[2], material);
        AddTriangle(model, start + f[0], start + f[2], start + f[3], material);
    }
}

void AddRectangle(Model& model, const Transform& transform, uint32_t material)
{
    constexpr XMFLOAT3 corners[] = {{-1, -1, 0}, {1, -1, 0}, {1, 1, 0}, {-1, 1, 0}};
    const uint32_t start = static_cast<uint32_t>(model.vertices.size());
    for (auto corner : corners)
        model.vertices.push_back({TransformPoint(transform, corner), {}});
    AddTriangle(model, start, start + 1, start + 2, material);
    AddTriangle(model, start, start + 2, start + 3, material);
}

void AddLightSphere(Model& model, const SphereLightData& light, uint32_t lightIndex)
{
    SurfaceMaterial surface = {};
    surface.emission = {light.radiance.x, light.radiance.y, light.radiance.z, float(lightIndex + 1)};
    const uint32_t material = static_cast<uint32_t>(model.materials.size());
    model.materials.push_back(surface);

    constexpr uint32_t rings = 64, slices = 128;
    const uint32_t start = static_cast<uint32_t>(model.vertices.size());
    for (uint32_t ring = 0; ring <= rings; ++ring)
    {
        const float theta = Pi * ring / rings;
        const float y = light.radius * std::cos(theta);
        const float radial = ring == 0 || ring == rings ? 0.0f : light.radius * std::sin(theta);
        for (uint32_t slice = 0; slice < slices; ++slice)
        {
            const float phi = 2 * Pi * slice / slices;
            model.vertices.push_back({{
                light.center.x + radial * std::cos(phi),
                light.center.y + y,
                light.center.z + radial * std::sin(phi)
            }, {}});
        }
    }
    for (uint32_t ring = 0; ring < rings; ++ring)
        for (uint32_t slice = 0; slice < slices; ++slice)
        {
            const uint32_t a = start + ring * slices + slice;
            const uint32_t b = start + ring * slices + (slice + 1) % slices;
            if (ring != 0) AddTriangle(model, a, b, a + slices, material);
            if (ring + 1 != rings) AddTriangle(model, b, b + slices, a + slices, material);
        }
}
}

void BuildVeachScene(Model& model)
{
    // Transforms, optical constants, and light powers from the class Veach MIS scene.xml.
    // Scene adaptation: Benedikt Bitterli, CC0, https://benedikt-bitterli.me/resources/
    model = {};
    SurfaceMaterial diffuse = {};
    diffuse.albedo = {0.5f, 0.5f, 0.5f, 0};
    diffuse.parameters.z = 1;
    model.materials.push_back(diffuse);

    constexpr float roughness[] = {0.01f, 0.05f, 0.1f, 0.25f};
    constexpr Transform boards[] = {
        {0.805757f, 0.0961775f, 0, 0.264069f, -0.673242f, 0.115108f, 0, 4.09801f, 0, 0, 4, 0},
        {0.972057f, 0.0567134f, 0, 3.06163f, -0.396994f, 0.138865f, 0, 2.71702f, 0, 0, 4, 0},
        {1.03191f, 0.0277252f, 0, 7.09981f, -0.194077f, 0.147415f, 0, 1.81891f, 0, 0, 4, 0},
        {1.04217f, 0.0182831f, 0, 10.6769f, -0.127982f, 0.148882f, 0, 1.23376f, 0, 0, 4, 0}
    };
    for (uint32_t i = 0; i < 4; ++i)
    {
        SurfaceMaterial conductor = {};
        conductor.albedo = {0.3f, 0.3f, 0.3f, 0};
        conductor.parameters.z = 1;
        conductor.parameters.w = roughness[i];
        conductor.conductorEta = {0.200438f, 0.924033f, 1.10221f, 0};
        conductor.conductorK = {3.91295f, 2.45285f, 2.14219f, 0};
        model.materials.push_back(conductor);
        AddBox(model, boards[i], i + 1);
    }

    AddRectangle(model, {9.9f, 0, 0, 4.9f, 0, -4.32743e-7f, 9.9f, 0, 0, -23.76f, -1.03858e-6f, 0}, 0);
    AddRectangle(model, {-4.32743e-7f, -4.32743e-7f, 9.9f, -5, -9.9f, 1.89158e-14f,
        -4.32743e-7f, 9.9f, 0, -23.76f, -1.03858e-6f, 0}, 0);

    model.scene.sphereLightCount = 3;
    model.scene.sphereLights[0] = {{0, 6.5f, -2.8f}, 1.0f, {7.59909f, 7.59909f, 7.59909f}, 0};
    model.scene.sphereLights[1] = {{0, 6.5f, 0}, 0.5f, {30.3964f, 30.3964f, 30.3964f}, 0};
    model.scene.sphereLights[2] = {{0, 6.5f, 2.7f}, 0.05f, {3039.64f, 3039.64f, 3039.64f}, 0};
    for (uint32_t i = 0; i < model.scene.sphereLightCount; ++i)
        AddLightSphere(model, model.scene.sphereLights[i], i);

    model.meshes.push_back({0, 0, static_cast<uint32_t>(model.indices.size()),
        static_cast<uint32_t>(model.vertices.size()), 0, {}});
    model.instances.push_back({{1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0}, 0, {}});

    model.camera = {{4.37113e-8f, 0, -1, 0}, {0, 1, 0, 0}, {-1, 0, -4.37113e-8f, 0},
        {28.2792f, 3.5f, 1.23612e-6f, std::tan(35.0f * Pi / 360.0f)}};
    model.scene.environmentWidth = model.scene.environmentHeight = 1;
    model.environmentPixels = {{0, 0, 0, 0}};
    model.environmentCdf = {0, 1};
    model.albedoPixels = {255, 255, 255, 255};
}
