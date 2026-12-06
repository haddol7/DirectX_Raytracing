/* Creative Commons CC0 Public Domain. To the extent possible under law,
Jakub Boksansky has waived all copyright and related or neighboring rights
to Crash Course in BRDF Implementation Code Sample.
This work is published from: Germany. */

// referencePT commit c949ad2b854ea2e982dd50aab889131fd1ffd0d7, shaders/brdf.h v1.1.

// Constants are expanded locally; no combined Fresnel/specular BRDF is imported.
float3 sampleHemisphere(float2 u, out float pdf)
{
    float a = sqrt(u.x);
    float b = 6.283185307179586f * u.y;
    float3 direction = float3(a * cos(b), a * sin(b), sqrt(1.0f - u.x));
    pdf = direction.z * 0.318309886183791f;
    return direction;
}

float diffusePdf(float NdotL)
{
    return NdotL * 0.318309886183791f;
}

float3 evalLambertian(float3 diffuseReflectance, float NdotL)
{
    return diffuseReflectance * (0.318309886183791f * NdotL);
}

// 아래는 해당 프로젝트에서 작성
struct BSDFSample
{
    float3 wo;
    float pdf;
};

struct DiffuseBSDF
{
    float3 reflectance;

    float3 eval(SurfaceInteraction si, float3 wo)
    {
        if (!si.is_valid() || si.wi.z <= 0.0f || wo.z <= 0.0f)
            return float3(0, 0, 0);
		// Mitsuba와 같이 f * cos를 반환
        return evalLambertian(reflectance, wo.z);
    }

    float pdf(SurfaceInteraction si, float3 wo)
    {
        if (!si.is_valid() || si.wi.z <= 0.0f || wo.z <= 0.0f)
            return 0.0f;
        return diffusePdf(wo.z);
    }

    float3 sample(SurfaceInteraction si, float2 sample2, out BSDFSample bs)
    {
        bs = (BSDFSample) 0;
        if (!si.is_valid() || si.wi.z <= 0.0f)
            return float3(0, 0, 0);
        bs.wo = sampleHemisphere(sample2, bs.pdf);
        if (bs.pdf <= 0.0f)
            return float3(0, 0, 0);
		// Python - (bs, weight) / HLSL의 out bs와 return weight로 표현
		// weight =  f * cos / pdf
        return eval(si, bs.wo) / bs.pdf;
    }
};

DiffuseBSDF SurfaceInteraction::bsdf()
{
    DiffuseBSDF result;
    result.reflectance = albedo;
    return result;
}