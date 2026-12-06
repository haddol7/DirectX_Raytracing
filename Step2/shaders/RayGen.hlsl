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

RayDesc CameraRay(uint2 pixel, float2 jitter)
{
	float2 d = ((float2(pixel) + jitter) / resolution) * 2.0f - 1.0f;
	float aspect = resolution.x / resolution.y;
	RayDesc ray;
	ray.Origin = viewOriginAndTanHalfFovY.xyz;
	ray.Direction = normalize(d.x * view[0].xyz * viewOriginAndTanHalfFovY.w * aspect - d.y * view[1].xyz * viewOriginAndTanHalfFovY.w + view[2].xyz);
	ray.TMin = 0.0f;
	ray.TMax = 1000.0f;
	return ray;
}

float3 EstimateDirect(Scene scene, RayDesc ray, inout Sampler sampler)
{
	SurfaceInteraction si = scene.ray_intersect(ray);
	if (!si.is_valid())
		return float3(0, 0, 0);

	AreaEmitter emitter = si.emitter();
	float3 radiance = emitter.eval(si);

	DiffuseBSDF bsdf = si.bsdf();

	// 1. Emitter Sampling: 광원을 직접 고른 뒤, 그 방향의 BSDF를 평가한다.
	DirectionSample ds;
	float3 emitterWeight = scene.sample_emitter_direction(si, sampler.next_2d(), ds, true);
	if (ds.pdf > 0.0f)
	{
		float3 wo = si.to_local(ds.d);
		float3 bsdfValue = bsdf.eval(si, wo);
		float bsdfPdf = bsdf.pdf(si, wo);
		radiance += bsdfValue * emitterWeight * MisWeight(ds.pdf, bsdfPdf);
	}

	// 2. BSDF Sampling: Step1의 경로에 Light PDF와 MIS 가중치를 추가한다.
	BSDFSample bs;

	float3 weight = bsdf.sample(si, sampler.next_2d(), bs);
	if (bs.pdf <= 0.0f || !any(weight > 0.0f))
		return radiance;

	// bs.wo는 Local 방향이다. World로 한 번 옮긴 뒤 표면에서 새 Ray를 만든다.
	RayDesc nextRay = si.spawn_ray(si.to_world(bs.wo));
	SurfaceInteraction nextSi = scene.ray_intersect(nextRay);
	AreaEmitter nextEmitter = nextSi.emitter();
	// 다음 표면의 Albedo가 아니라 Emission만 사용한다
	// TODO : 다중 Bounce
	DirectionSample bsdfDirection = MakeDirectionSample(si, nextSi);
	float emitterPdf = scene.pdf_emitter_direction(si, bsdfDirection);
	return radiance + weight * nextEmitter.eval(nextSi) * MisWeight(bs.pdf, emitterPdf);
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
	float3 sampleValue = EstimateDirect(scene, ray, sampler);
	float3 sum = sampleIndex == 0 ? float3(0, 0, 0) : Accumulation[pixel].rgb;
	float3 error = sampleIndex == 0 ? float3(0, 0, 0) : AccumulationError[pixel].rgb;

	// Kahan summation: subtract this addition's rounding error from the next sample.
	// precise keeps the compiler from reassociating away the rounding error.
	precise float3 adjustedSample = sampleValue - error;
	precise float3 nextSum = sum + adjustedSample;
	precise float3 nextError = (nextSum - sum) - adjustedSample;
	Accumulation[pixel] = float4(nextSum, 1);
	AccumulationError[pixel] = float4(nextError, 0);
	float3 average = nextSum / float(sampleIndex + 1);
	float3 display = LinearToSrgb(average / (1.0f + average));
	RTOutput[pixel] = float4(display, 1);
	
	//<일정 관련>
	//기말고사 일주일 전부터, 기간 중간까지
	//발표 평가 부교수님 시간 맞춰야 하기 때문에
	//3주 안에 MIS 구현을 해야 뒤에 좀 생각해보고 할 수 있는 기간이 있어야 한다
	
	//<프로젝트 방향>
	//문제점 - 한번 반사했을 때 미츠바랑 값이 달랐다
	//정리할 내용이 있어야 한다
	//- 깃허브 파기
	//- 프로젝트 파일 여러개 만들기 (주차별)
	//- 미츠바와의 비교군
	//- 수치같은 부분들도 미츠바에서 가져오기 (엡실론 같은거)
	
	//실습 파일에서 과정별로 잘 되어 있다.
	//파이썬 파일에서 비교군을 만들고 나서, 그 부분을 DX로 옮긴다.
}