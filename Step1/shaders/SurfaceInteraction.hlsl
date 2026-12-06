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

struct DiffuseBSDF;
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
		ray.TMax = 1000.0f;
		return ray;
	}

	DiffuseBSDF bsdf();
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