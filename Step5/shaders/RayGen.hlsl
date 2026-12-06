/* Copyright (c) 2018-2019, NVIDIA CORPORATION. All rights reserved.
 *
 * Redistribution and use in source and binary forms, with or without
 * modification, are permitted provided that the following conditions
 * are met:
 *  * Redistributions of source code must retain the above copyright
 *    notice, this list of conditions and the following disclaimer.
 *  * Redistributions in binary form must reproduce the above copyright
 *    notice, this list of conditions and the following disclaimer in the
 *    documentation and/or other materials provided with the distribution.
 *  * Neither the name of NVIDIA CORPORATION nor the names of its
 *    contributors may be used to endorse or promote products derived
 *    from this software without specific prior written permission.
 *
 * THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS ``AS IS'' AND ANY
 * EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE
 * IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR
 * PURPOSE ARE DISCLAIMED.  IN NO EVENT SHALL THE COPYRIGHT OWNER OR
 * CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL,
 * EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO,
 * PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR
 * PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY
 * OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT
 * (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE
 * OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
 */

#include "Scene.hlsl"
#include "Random.hlsl"
#include "Sampling.hlsl"
#include "Environment.hlsl"
#include "Phase.hlsl"
#include "Medium.hlsl"
#include "VolumeLighting.hlsl"

RayDesc CameraRay(uint2 pixel, float2 jitter)
{
	float2 d = ((float2(pixel) + jitter) / resolution) * 2.0f - 1.0f;
	float aspect = resolution.x / resolution.y;
	RayDesc ray;
	ray.Origin = viewOriginAndTanHalfFovY.xyz;
	ray.Direction = normalize(d.x * view[0].xyz * viewOriginAndTanHalfFovY.w * aspect - d.y * view[1].xyz * viewOriginAndTanHalfFovY.w + view[2].xyz);
	ray.TMin = 0.0f;
	ray.TMax = 100000.0f;
	return ray;
}

float3 EstimateRadiance(Scene scene, RayDesc ray, inout Sampler sampler)
{
    Medium medium;
    float3 radiance = float3(0, 0, 0);
    float3 throughput = float3(1, 1, 1);
    float3 previousPosition = float3(0, 0, 0);
    float previousPdf = 0;
    uint scatteringEvents = 0;
    for (uint depth = 0; depth < maxDepth; ++depth)
    {
        SurfaceInteraction si = scene.ray_intersect(ray);
        float surfaceDistance = si.is_valid() ? si.t : ray.TMax;
        MediumInteraction mi = medium.sample_interaction(ray, surfaceDistance, sampler);
        if (mi.is_valid())
        {
            if (scatteringEvents >= maxScatteringEvents || depth + 1 == maxDepth) break;
            ++scatteringEvents;
            // Collision sampling already includes extinction along this camera segment.
            // Multiplying another transmittance here would count attenuation twice.
            throughput *= mediumAlbedo;
            if (!any(throughput > 0)) break;
            radiance += throughput * EstimateMediumDirect(scene, medium, mi, sampler);
            HenyeyGreensteinPhase phase = mi.phase();
            PhaseSample ps;
            float weight = phase.sample(mi.wi, sampler.next_2d(), ps);
            throughput *= weight;
            previousPosition = mi.p;
            previousPdf = ps.pdf;
            ray = mi.spawn_ray(ps.wo);
            continue;
        }
        if (!si.is_valid())
        {
            float weight = depth == 0 ? 1 : MisWeight(previousPdf, EnvironmentPdf(ray.Direction));
            radiance += throughput * EnvironmentEval(ray.Direction) * weight;
            break;
        }
        float emissionWeight = 1;
        if (depth > 0 && any(si.emission > 0))
        {
            DirectionSample ds = MakeDirectionSample(previousPosition, si);
            emissionWeight = MisWeight(previousPdf, scene.pdf_emitter_direction(previousPosition, ds));
        }
        AreaEmitter emitter = si.emitter();
        radiance += throughput * emitter.eval(si) * emissionWeight;
        if (depth + 1 == maxDepth) break;
        BSDF bsdf = si.bsdf();
        radiance += throughput * EstimateSurfaceEnvironment(scene, medium, si, bsdf, sampler);
        radiance += throughput * EstimateSurfaceSpot(scene, medium, si, bsdf, sampler);
        radiance += throughput * EstimateSurfaceAreaLight(scene, medium, si, bsdf, sampler);
        BSDFSample bs;
        float3 weight = bsdf.sample(si, sampler.next_2d(), bs);
        if (bs.pdf <= 0 || !any(weight > 0)) break;
        throughput *= weight;
        previousPosition = si.p;
        previousPdf = bs.pdf;
        ray = si.spawn_ray(si.to_world(bs.wo));
    }
    return radiance;
}

float3 LinearToSrgb(float3 value)
{
	return float3(value.x <= 0.0031308f ? 12.92f * value.x : 1.055f * pow(value.x, 1.0f / 2.4f) - 0.055f,
		value.y <= 0.0031308f ? 12.92f * value.y : 1.055f * pow(value.y, 1.0f / 2.4f) - 0.055f,
		value.z <= 0.0031308f ? 12.92f * value.z : 1.055f * pow(value.z, 1.0f / 2.4f) - 0.055f);
}

// ---[ Ray Generation Shader ]---

[shader("raygeneration")]
void RayGen()
{
	uint2 pixel = DispatchRaysIndex().xy;
	Scene scene;
	Sampler sampler = MakeSampler(pixel, sampleIndex, randomSeed);
	float2 jitter = sampler.next_2d();
	RayDesc ray = CameraRay(pixel, jitter);
	float3 sampleValue = EstimateRadiance(scene, ray, sampler);
	float3 sum = sampleIndex == 0 ? float3(0, 0, 0) : Accumulation[pixel].rgb;
	float3 error = sampleIndex == 0 ? float3(0, 0, 0) : AccumulationError[pixel].rgb;

	// Kahan summation: subtract this addition's rounding error from the next sample
	// precise keeps the compiler from reassociating away the rounding error
	precise float3 adjustedSample = sampleValue - error;
	precise float3 nextSum = sum + adjustedSample;
	precise float3 nextError = (nextSum - sum) - adjustedSample;
	Accumulation[pixel] = float4(nextSum, 1);
	AccumulationError[pixel] = float4(nextError, 0);
	float3 average = nextSum / float(sampleIndex + 1);
	float3 display = LinearToSrgb(average / (1.0f + average));
	RTOutput[pixel] = float4(display, 1);
	
}
