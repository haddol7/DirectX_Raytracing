#include "Common.hlsl"
#include "SurfaceInteraction.hlsl"
#include "Diffuse.hlsl"

struct Scene
{
    SurfaceInteraction ray_intersect(RayDesc ray)
    {
        HitInfo payload = MakeEmptyHit();
        TraceRay(SceneBVH, RAY_FLAG_NONE, 0xFF, 0, 0, 0, ray, payload);

		// HLSL - 모든 바이트를 0으로 초기화
        SurfaceInteraction si = (SurfaceInteraction) 0;
        si.t = payload.AlbedoAndHitT.w;
        if (!si.is_valid())
            return si;

        si.p = ray.Origin + si.t * ray.Direction;
        si.n = payload.NormalAndHit.xyz;
        si.albedo = payload.AlbedoAndHitT.rgb;
        si.emission = payload.Emission.rgb;
        if (dot(si.n, si.n) > 0.0f)
        {
            si.sh_frame = MakeFrame(si.n);
            si.wi = si.to_local(-ray.Direction);
        }
        return si;
    }
};