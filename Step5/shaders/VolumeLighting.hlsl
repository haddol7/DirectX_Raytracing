// Surface visibility stays in DXR; attenuation along the connection is separate.
float ConnectionTransmittance(Scene scene, Medium medium, RayDesc shadow, float distance, inout Sampler sampler)
{
    if (scene.ray_test(shadow)) return 0;
    return medium.transmittance(shadow, distance, sampler);
}

float3 EstimateSurfaceEnvironment(Scene scene, Medium medium, SurfaceInteraction si, BSDF bsdf, inout Sampler sampler)
{
    if (environmentIntegral <= 0) return float3(0, 0, 0);
    float choose = sampler.next_1d();
    float2 jitter = sampler.next_2d();
    float pdf;
    float3 direction = EnvironmentSample(choose, jitter, pdf);
    if (pdf <= 0) return float3(0, 0, 0);
    float3 wo = si.to_local(direction);
    float3 value = bsdf.eval(si, wo);
    if (!any(value > 0)) return float3(0, 0, 0);
    RayDesc shadow = si.spawn_ray(direction);
    float transmittance = ConnectionTransmittance(scene, medium, shadow, shadow.TMax, sampler);
    return value * EnvironmentEval(direction) * MisWeight(pdf, bsdf.pdf(si, wo)) / pdf * transmittance;
}

float3 EstimateSurfaceSpot(Scene scene, Medium medium, SurfaceInteraction si, BSDF bsdf, inout Sampler sampler)
{
    if (!any(spotIntensity > 0)) return float3(0, 0, 0);
    float3 delta = spotPosition - si.p;
    float distanceSquared = dot(delta, delta);
    if (distanceSquared <= 0) return float3(0, 0, 0);
    float3 direction = delta * rsqrt(distanceSquared);
    float angle = acos(clamp(dot(-direction, spotDirection), -1, 1));
    float falloff = saturate((spotCutoff - angle) / max(spotCutoff - spotBeam, 1e-6f));
    if (falloff <= 0) return float3(0, 0, 0);
    RayDesc shadow = si.spawn_ray_to(spotPosition);
    float transmittance = ConnectionTransmittance(scene, medium, shadow, length(spotPosition - shadow.Origin), sampler);
    return bsdf.eval(si, si.to_local(direction)) * spotIntensity * falloff / distanceSquared * transmittance;
}

float3 EstimateSurfaceAreaLight(Scene scene, Medium medium, SurfaceInteraction si, BSDF bsdf, inout Sampler sampler)
{
    DirectionSample ds;
    float3 emitterWeight = scene.sample_emitter_direction(si.p, sampler.next_2d(), ds);
    if (ds.pdf <= 0) return float3(0, 0, 0);
    RayDesc shadow = si.spawn_ray_to(ds.p);
    float transmittance = ConnectionTransmittance(scene, medium, shadow, length(ds.p - shadow.Origin), sampler);
    float3 wo = si.to_local(ds.d);
    return bsdf.eval(si, wo) * emitterWeight * MisWeight(ds.pdf, bsdf.pdf(si, wo)) * transmittance;
}

float3 EstimateMediumDirect(Scene scene, Medium medium, MediumInteraction mi, inout Sampler sampler)
{
    HenyeyGreensteinPhase phase = mi.phase();
    float3 radiance = float3(0, 0, 0);
    if (environmentIntegral > 0)
    {
        float choose = sampler.next_1d();
        float2 jitter = sampler.next_2d();
        float pdf;
        float3 direction = EnvironmentSample(choose, jitter, pdf);
        if (pdf > 0)
        {
            RayDesc shadow = mi.spawn_ray(direction);
            float transmittance = ConnectionTransmittance(scene, medium, shadow, shadow.TMax, sampler);
            radiance += phase.eval(mi.wi, direction) * EnvironmentEval(direction)
                * MisWeight(pdf, phase.pdf(mi.wi, direction)) / pdf * transmittance;
        }
    }
    if (lightArea > 0 || sphereLightCount > 0)
    {
        DirectionSample ds;
        float3 emitterWeight = scene.sample_emitter_direction(mi.p, sampler.next_2d(), ds);
        if (ds.pdf > 0)
        {
            RayDesc shadow = mi.spawn_ray(ds.d);
            shadow.TMax = ds.dist * (1 - shadowEpsilon);
            float transmittance = ConnectionTransmittance(scene, medium, shadow, ds.dist, sampler);
            radiance += phase.eval(mi.wi, ds.d) * emitterWeight
                * MisWeight(ds.pdf, phase.pdf(mi.wi, ds.d)) * transmittance;
        }
    }
    if (any(spotIntensity > 0))
    {
        float3 offset = spotPosition - mi.p;
        float distanceSquared = dot(offset, offset);
        if (distanceSquared > 0)
        {
            float distance = sqrt(distanceSquared);
            float3 direction = offset / distance;
            float angle = acos(clamp(dot(-direction, spotDirection), -1, 1));
            float falloff = saturate((spotCutoff - angle) / max(spotCutoff - spotBeam, 1e-6f));
            if (falloff > 0)
            {
                RayDesc shadow = mi.spawn_ray(direction);
                shadow.TMax = distance * (1 - shadowEpsilon);
                float transmittance = ConnectionTransmittance(scene, medium, shadow, distance, sampler);
                radiance += phase.eval(mi.wi, direction) * spotIntensity * falloff / distanceSquared * transmittance;
            }
        }
    }
    return radiance;
}
