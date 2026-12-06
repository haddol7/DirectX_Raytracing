// Henyey-Greenstein formula: Mitsuba HG phase / PBRT Phase Functions.
// Independent HLSL implementation. wi points toward the previous vertex.
struct PhaseSample
{
    float3 wo;
    float pdf;
};

struct HenyeyGreensteinPhase
{
    float g;

    float eval(float3 wi, float3 wo)
    {
        float cosine = dot(-wi, wo);
        float denominator = 1 + g * g - 2 * g * cosine;
        return (1 - g * g) / (12.566370614359172f * denominator * sqrt(denominator));
    }

    float pdf(float3 wi, float3 wo)
    {
        // Near isotropy use a uniform proposal, still evaluate the true HG value.
        return abs(g) < 0.001f ? 0.079577471545948f : eval(wi, wo);
    }

    float sample(float3 wi, float2 sample2, out PhaseSample ps)
    {
        float cosine;
        if (abs(g) < 0.001f)
            cosine = 1 - 2 * sample2.x;
        else
        {
            float ratio = (1 - g * g) / (1 - g + 2 * g * sample2.x);
            cosine = clamp((1 + g * g - ratio * ratio) / (2 * g), -1, 1);
        }
        float sine = sqrt(max(0, 1 - cosine * cosine));
        float phi = 6.283185307179586f * sample2.y;
        Frame frame = MakeFrame(-wi);
        ps.wo = frame.to_world(float3(sine * cos(phi), sine * sin(phi), cosine));
        ps.pdf = pdf(wi, ps.wo);
        return eval(wi, ps.wo) / ps.pdf;
    }
};

struct MediumInteraction
{
    float t;
    float3 p;
    float3 wi;

    bool is_valid() { return t >= 0; }

    HenyeyGreensteinPhase phase()
    {
        HenyeyGreensteinPhase result;
        result.g = mediumAnisotropy;
        return result;
    }

    RayDesc spawn_ray(float3 direction)
    {
        RayDesc ray;
        ray.Origin = p;
        ray.Direction = direction;
        ray.TMin = 0;
        ray.TMax = 100000.0f;
        return ray;
    }
};
