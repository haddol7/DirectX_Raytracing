#include "Diffuse.hlsl"
#include "RoughConductor.hlsl"

struct BSDF
{
    DiffuseBSDF diffuse;
    RoughConductorBSDF conductor;

    float3 eval(SurfaceInteraction si, float3 wo)
    {
        if (conductor.alpha > 0.0f)
            return conductor.eval(si, wo);
        return diffuse.eval(si, wo);
    }

    float pdf(SurfaceInteraction si, float3 wo)
    {
        if (conductor.alpha > 0.0f)
            return conductor.pdf(si, wo);
        return diffuse.pdf(si, wo);
    }

    float3 sample(SurfaceInteraction si, float2 sample2, out BSDFSample bs)
    {
        if (conductor.alpha > 0.0f)
            return conductor.sample(si, sample2, bs);
        return diffuse.sample(si, sample2, bs);
    }
};

BSDF SurfaceInteraction::bsdf()
{
    SurfaceMaterial material = materials[materialIndex];
    BSDF result;
    result.diffuse.reflectance = albedo;
    result.conductor.alpha = material.parameters.w;
    result.conductor.reflectance = albedo;
    result.conductor.eta = material.conductorEta.rgb;
    result.conductor.k = material.conductorK.rgb;
    return result;
}
