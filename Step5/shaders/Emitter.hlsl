// Emitter IDs are one-based; sphere PDFs include the light selection probability.
struct DirectionSample
{
	float3 p;
	float3 n;
	float3 d;
	float dist;
	float pdf;
	uint emitter;
};

DirectionSample MakeDirectionSample(float3 referencePosition, SurfaceInteraction hit)
{
	DirectionSample ds = (DirectionSample)0;
	if (!hit.is_valid() || !any(hit.emission > 0.0f))
		return ds;
	float3 offset = hit.p - referencePosition;
	ds.dist = length(offset);
	if (ds.dist <= 0.0f)
		return ds;
	ds.p = hit.p;
	ds.n = hit.n;
	ds.d = offset / ds.dist;
	ds.emitter = hit.sphereLightIndex > 0 ? hit.sphereLightIndex : 1;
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

	float pdf_direction(float3 referencePosition, DirectionSample ds)
	{
		if (ds.emitter == 0 || ds.dist <= 0.0f || area <= 0.0f)
			return 0.0f;
		float lightCosine = dot(normal, -ds.d);
		if (lightCosine <= 0.0f)
			return 0.0f;
		// Uniform Area PDF=1/area를 Solid-angle PDF로 변환한다.
		// 광원 하나의 선택 확률은 1이다. 여러 광원으로 확장할 때는 그 확률도 포함해야 한다.
		return ds.dist * ds.dist / (area * lightCosine);
	}

	float3 sample_direction(float3 referencePosition, float2 sample2, out DirectionSample ds)
	{
		ds = (DirectionSample)0;
		ds.p = origin + sample2.x * edgeU + sample2.y * edgeV;
		ds.n = normal;
		float3 offset = ds.p - referencePosition;
		ds.dist = length(offset);
		if (ds.dist <= 0.0f)
			return float3(0, 0, 0);
		ds.d = offset / ds.dist;
		ds.emitter = 1;
		ds.pdf = pdf_direction(referencePosition, ds);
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
	light.normal = lightArea > 0.0f ? normalize(cross(lightEdgeU, lightEdgeV)) : float3(0, 0, 0);
	light.area = lightArea;
	light.radiance = lightRadiance;
	return light;
}

float SphereConeWidth(SphereLightData light, float3 centerOffset)
{
    float distanceSquared = dot(centerOffset, centerOffset);
    float radiusSquared = light.radius * light.radius;
    if (distanceSquared <= radiusSquared)
        return 0.0f;
    float sinSquared = radiusSquared / distanceSquared;
    // 1 - cos(thetaMax), evaluated without cancellation for the smallest sphere.
    return sinSquared / (1.0f + sqrt(1.0f - sinSquared));
}

float SphereLightPdf(float3 referencePosition, DirectionSample ds)
{
    if (ds.emitter == 0 || ds.emitter > sphereLightCount
        || dot(ds.n, -ds.d) <= 0.0f)
        return 0.0f;
    SphereLightData light = sphereLights[ds.emitter - 1];
    float coneWidth = SphereConeWidth(light, light.center - referencePosition);
    return coneWidth > 0.0f ? rcp(6.283185307179586f * coneWidth * sphereLightCount) : 0.0f;
}

float3 SampleSphereLight(float3 referencePosition, float2 sample2, out DirectionSample ds)
{
    ds = (DirectionSample)0;

    // Pick a sphere uniformly, then reuse the fractional part to sample the cone.
    float selection = sample2.x * sphereLightCount;
    uint index = min((uint)selection, sphereLightCount - 1);
    SphereLightData light = sphereLights[index];
    float3 offset = light.center - referencePosition;
    float coneWidth = SphereConeWidth(light, offset);
    if (coneWidth <= 0.0f)
        return 0.0f;

    float distance = length(offset);
    float oneMinusCosine = (selection - index) * coneWidth;
    float cosine = 1.0f - oneMinusCosine;
    float sineSquared = oneMinusCosine * (2.0f - oneMinusCosine);
    float sine = sqrt(sineSquared);
    float phi = 6.283185307179586f * sample2.y;
    Frame frame = MakeFrame(offset / distance);
    ds.d = normalize(frame.to_world(float3(sine * cos(phi), sine * sin(phi), cosine)));
    float halfChord = sqrt(max(0.0f, light.radius * light.radius - distance * distance * sineSquared));
    ds.dist = distance * cosine - halfChord;
    ds.p = referencePosition + ds.dist * ds.d;
    ds.n = normalize(ds.p - light.center);
    ds.emitter = index + 1;
    ds.pdf = SphereLightPdf(referencePosition, ds);
    return ds.pdf > 0.0f ? light.radiance / ds.pdf : float3(0, 0, 0);
}
