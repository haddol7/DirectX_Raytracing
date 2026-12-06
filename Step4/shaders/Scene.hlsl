#include "Common.hlsl"
#include "SurfaceInteraction.hlsl"
#include "BSDF.hlsl"
#include "Emitter.hlsl"

struct Scene
{
	bool ray_test(RayDesc ray)
	{
		if (ray.TMax <= ray.TMin)
			return false;
		// Hit이면 이 값이 유지된다. Miss에서 ShadowMiss가 0으로 바꾼다.
		ShadowPayload payload;
		payload.occluded = 1;
		TraceRay(SceneBVH,
			RAY_FLAG_ACCEPT_FIRST_HIT_AND_END_SEARCH | RAY_FLAG_SKIP_CLOSEST_HIT_SHADER,
			0xFF, 1, 0, 1, ray, payload);
		// MissShaderIndex=1은 Shader Table의 두 번째 Miss인 ShadowMiss다.
		return payload.occluded != 0;
	}

	float3 sample_emitter_direction(SurfaceInteraction reference, float2 sample2,
		out DirectionSample ds, bool testVisibility)
	{
		float3 weight;
		if (sphereLightCount > 0)
			weight = SampleSphereLight(reference, sample2, ds);
		else
		{
			RectangleEmitter emitter = GetRectangleEmitter();
			weight = emitter.sample_direction(reference, sample2, ds);
		}
		if (testVisibility && ds.pdf > 0.0f && ray_test(reference.spawn_ray_to(ds.p)))
			weight = float3(0, 0, 0);
		// 가려져도 PDF는 지우지 않는다. PDF와 Visibility는 다른 값이다.
		return weight;
	}

	float pdf_emitter_direction(SurfaceInteraction reference, DirectionSample ds)
	{
		if (sphereLightCount > 0)
			return SphereLightPdf(reference, ds);
		RectangleEmitter emitter = GetRectangleEmitter();
		return emitter.pdf_direction(reference, ds);
	}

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
        si.n = payload.Normal;
        si.albedo = payload.AlbedoAndHitT.rgb;
        si.emission = payload.Emission;
        si.materialIndex = payload.MaterialIndex;
        si.sphereLightIndex = payload.SphereLightIndex;
        if (dot(si.n, si.n) > 0.0f)
        {
            si.sh_frame = MakeFrame(si.n);
            si.wi = si.to_local(-ray.Direction);
        }
        return si;
    }
};
