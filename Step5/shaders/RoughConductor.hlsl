// Isotropic Beckmann microfacets with Smith masking and conductor Fresnel.
// Sampling uses the full normal distribution. eval and pdf share the reflection half-vector.
struct RoughConductorBSDF
{
    float alpha;
    float3 reflectance;
    float3 eta;
    float3 k;

    float distribution(float3 m)
    {
        if (m.z <= 1e-6f)
            return 0.0f;
        float cosineSquared = m.z * m.z;
        float alphaSquared = alpha * alpha;
        float slopeSquared = dot(m.xy, m.xy) / cosineSquared;
        return exp(-slopeSquared / alphaSquared)
            / (3.141592653589793f * alphaSquared * cosineSquared * cosineSquared);
    }

    float masking(float3 v)
    {
        float sine = length(v.xy);
        if (sine <= 0.0f)
            return 1.0f;
        float a = v.z / (alpha * sine);
        if (a >= 1.6f)
            return 1.0f;
        return a * (3.535f + 2.181f * a) / (1.0f + a * (2.276f + 2.577f * a));
    }

    float3 fresnel(float cosine)
    {
        float c2 = cosine * cosine;
        float s2 = 1.0f - c2;
        float3 eta2 = eta * eta, k2 = k * k;
        float3 t = eta2 - k2 - s2;
        float3 magnitude = sqrt(t * t + 4.0f * eta2 * k2);
        float3 a = sqrt(max(0.0f, 0.5f * (magnitude + t)));
        float3 twiceACosine = 2.0f * a * cosine;
        float3 perpendicular = (magnitude + c2 - twiceACosine) / (magnitude + c2 + twiceACosine);
        float3 parallelBase = c2 * magnitude + s2 * s2;
        float3 parallel = perpendicular * (parallelBase - twiceACosine * s2)
            / (parallelBase + twiceACosine * s2);
        return 0.5f * (perpendicular + parallel);
    }

    float3 eval(SurfaceInteraction si, float3 wo)
    {
        if (si.wi.z <= 0.0f || wo.z <= 0.0f)
            return 0.0f;
        float3 m = normalize(si.wi + wo);
        // eval returns f * cos(wo), matching the diffuse BSDF interface.
        return reflectance * fresnel(saturate(dot(si.wi, m))) * distribution(m)
            * masking(si.wi) * masking(wo) / (4.0f * si.wi.z);
    }

    float pdf(SurfaceInteraction si, float3 wo)
    {
        if (si.wi.z <= 0.0f || wo.z <= 0.0f)
            return 0.0f;
        float3 m = normalize(si.wi + wo);
        return distribution(m) * m.z / (4.0f * dot(wo, m));
    }

    float3 sample(SurfaceInteraction si, float2 sample2, out BSDFSample bs)
    {
        bs = (BSDFSample)0;
        if (si.wi.z <= 0.0f)
            return 0.0f;
        float slope = alpha * sqrt(-log(max(1e-7f, 1.0f - sample2.x)));
        float phi = 6.283185307179586f * sample2.y;
        float3 m = normalize(float3(slope * cos(phi), slope * sin(phi), 1.0f));
        bs.wo = reflect(-si.wi, m);
        bs.pdf = pdf(si, bs.wo);
        return bs.pdf > 0.0f ? eval(si, bs.wo) / bs.pdf : float3(0, 0, 0);
    }
};
