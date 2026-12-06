// 현재 비교 장면은 단면 Rectangle Light 하나다. emitter=0은 없음, 1은 이 광원이다.
// p/n/d는 World, dist는 원래 표면에서 잰 거리, pdf는 Solid-angle PDF다.
struct DirectionSample
{
	float3 p;
	float3 n;
	float3 d;
	float dist;
	float pdf;
	uint emitter;
};

DirectionSample MakeDirectionSample(SurfaceInteraction reference, SurfaceInteraction hit)
{
	DirectionSample ds = (DirectionSample)0;
	if (!hit.is_valid() || !any(hit.emission > 0.0f))
		return ds;
	float3 offset = hit.p - reference.p;
	ds.dist = length(offset);
	if (ds.dist <= 0.0f)
		return ds;
	ds.p = hit.p;
	ds.n = hit.n;
	ds.d = offset / ds.dist;
	ds.emitter = 1;
	return ds;
}

struct RectangleEmitter
{
	float3 origin;
	float3 edgeU;
	float3 edgeV;
	float3 normal;
	float area;
	float3 radiance;

	float pdf_direction(SurfaceInteraction reference, DirectionSample ds)
	{
		if (!reference.is_valid() || ds.emitter == 0 || ds.dist <= 0.0f || area <= 0.0f)
			return 0.0f;
		float lightCosine = dot(normal, -ds.d);
		if (lightCosine <= 0.0f)
			return 0.0f;
		// Uniform Area PDF=1/area를 Solid-angle PDF로 변환한다.
		// 광원 하나의 선택 확률은 1이다. 여러 광원으로 확장할 때는 그 확률도 포함해야 한다.
		return ds.dist * ds.dist / (area * lightCosine);
	}

	float3 sample_direction(SurfaceInteraction reference, float2 sample2, out DirectionSample ds)
	{
		ds = (DirectionSample)0;
		if (!reference.is_valid())
			return float3(0, 0, 0);
		ds.p = origin + sample2.x * edgeU + sample2.y * edgeV;
		ds.n = normal;
		float3 offset = ds.p - reference.p;
		ds.dist = length(offset);
		if (ds.dist <= 0.0f)
			return float3(0, 0, 0);
		ds.d = offset / ds.dist;
		ds.emitter = 1;
		ds.pdf = pdf_direction(reference, ds);
		// Mitsuba sample_emitter_direction의 weight처럼 Le/pdf를 반환한다.
		return ds.pdf > 0.0f ? radiance / ds.pdf : float3(0, 0, 0);
	}
};

RectangleEmitter GetRectangleEmitter()
{
	RectangleEmitter light;
	light.origin = lightOrigin;
	light.edgeU = lightEdgeU;
	light.edgeV = lightEdgeV;
	light.normal = normalize(cross(lightEdgeU, lightEdgeV));
	light.area = lightArea;
	light.radiance = lightRadiance;
	return light;
}
