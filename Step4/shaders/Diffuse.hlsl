/* Creative Commons CC0 Public Domain. To the extent possible under law,
Jakub Boksansky has waived all copyright and related or neighboring rights
to Crash Course in BRDF Implementation Code Sample.
This work is published from: Germany. */

// referencePT commit c949ad2b854ea2e982dd50aab889131fd1ffd0d7, shaders/brdf.h v1.1.
// 아래 세 함수만 추출. evalLambertian의 BrdfData 입력을 두 인자로 바꿨고 식은 유지했다.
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
	// 이미 Cosine을 포함한다. 호출자가 다시 NdotL을 곱하지 않는다.
	return diffuseReflectance * (0.318309886183791f * NdotL);
}

// 아래 인터페이스는 이 프로젝트에서 작성했다. 방향은 모두 표면의 Local 좌표다.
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
		// Mitsuba와 같이 f*cos를 반환한다. 호출자가 Cosine을 다시 곱하지 않는다.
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
		bs = (BSDFSample)0;
		if (!si.is_valid() || si.wi.z <= 0.0f)
			return float3(0, 0, 0);
		bs.wo = sampleHemisphere(sample2, bs.pdf);
		if (bs.pdf <= 0.0f)
			return float3(0, 0, 0);
		// Python의 (bs, weight)를 HLSL의 out bs와 return weight로 표현한다.
		// weight=f*cos/pdf. 이번 Diffuse와 Cosine Sampling에서는 reflectance가 된다.
		return eval(si, bs.wo) / bs.pdf;
	}
};

DiffuseBSDF SurfaceInteraction::bsdf()
{
	DiffuseBSDF result;
	result.reflectance = albedo;
	return result;
}
