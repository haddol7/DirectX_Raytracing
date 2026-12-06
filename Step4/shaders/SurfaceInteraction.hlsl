struct Frame
{
	float3 s;
	float3 t;
	float3 n;

	float3 to_local(float3 v)
	{
		return float3(dot(v, s), dot(v, t), dot(v, n));
	}

	float3 to_world(float3 v)
	{
		return v.x * s + v.y * t + v.z * n;
	}
};

Frame MakeFrame(float3 normal)
{
	Frame frame;
	float3 axis = abs(normal.z) < 0.999f ? float3(0, 0, 1) : float3(0, 1, 0);
	frame.s = normalize(cross(axis, normal));
	frame.t = cross(normal, frame.s);
	frame.n = normal;
	return frame;
}

struct BSDF;
struct AreaEmitter;

struct SurfaceInteraction
{
	float t;
	float3 p;
	float3 n;
	Frame sh_frame;
	float3 wi;
	float3 albedo;
	float3 emission;
	uint materialIndex;
	uint sphereLightIndex;

	bool is_valid()
	{
		return t >= 0.0f;
	}

	float3 to_local(float3 direction)
	{
		return sh_frame.to_local(direction);
	}

	float3 to_world(float3 direction)
	{
		return sh_frame.to_world(direction);
	}

	RayDesc spawn_ray(float3 direction)
	{
		float distance = (1.0f + max(max(abs(p.x), abs(p.y)), abs(p.z))) * rayEpsilon;
		if (dot(n, direction) < 0.0f)
			distance = -distance;
		RayDesc ray;
		ray.Origin = mad(distance, n, p);
		ray.Direction = direction;
		ray.TMin = rayTMin;
		ray.TMax = 100000.0f;
		return ray;
	}

	BSDF bsdf();
	RayDesc spawn_ray_to(float3 target)
	{
		// Mitsuba spawn_ray_to와 같이 Origin을 옮긴 다음 방향과 거리를 다시 구한다.
		RayDesc ray = spawn_ray(target - p);
		float3 toTarget = target - ray.Origin;
		float distance = length(toTarget);
		ray.Direction = distance > 0.0f ? toTarget / distance : float3(0, 0, 0);
		// 목표 광원 자체를 Occluder로 판정하지 않도록 끝점을 조금 줄인다.
		ray.TMax = distance * (1.0f - shadowEpsilon);
		return ray;
	}

	AreaEmitter emitter();
};

struct AreaEmitter
{
	float3 radiance;

	float3 eval(SurfaceInteraction si)
	{
		if (!si.is_valid() || si.wi.z <= 0.0f)
			return float3(0, 0, 0);
		return radiance;
	}
};

AreaEmitter SurfaceInteraction::emitter()
{
	AreaEmitter result;
	result.radiance = emission;
	return result;
}
