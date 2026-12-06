// Copyright (c) 2021, NVIDIA CORPORATION. All rights reserved.
// Redistribution terms and disclaimer: ../ReferencePT-LICENSE.txt (retained in full).
// Adapted from referencePT/PathTracer.hlsl pcg4d (same pinned commit as Diffuse.hlsl).
// Original source: "Hash Functions for GPU Rendering", Jarzynski & Olano.
// referencePT NVIDIA license is retained in ReferencePT-LICENSE.txt.
uint4 pcg4d(uint4 v)
{
	v = v * 1664525u + 1013904223u;
	v.x += v.y * v.w;
	v.y += v.z * v.x;
	v.z += v.x * v.y;
	v.w += v.y * v.z;
	v = v ^ (v >> 16u);
	v.x += v.y * v.w;
	v.y += v.z * v.x;
	v.z += v.x * v.y;
	v.w += v.y * v.z;
	return v;
}

float RandomFloat(inout uint4 state)
{
	++state.w;
	// 상위 24 bit를 사용한다. float로 바꿔도 1이 되지 않는 [0,1) 값이다.
	return float(pcg4d(state).x >> 8) * (1.0f / 16777216.0f);
}

// 이 아래는 프로젝트에서 작성한 Sampler 인터페이스다.
struct Sampler
{
	uint4 state;

	float next_1d()
	{
		return RandomFloat(state);
	}

	float2 next_2d()
	{
		// 호출 순서를 명시해 두 차원이 서로 다른 난수를 사용하게 한다.
		float x = next_1d();
		float y = next_1d();
		return float2(x, y);
	}
};

Sampler MakeSampler(uint2 pixel, uint index, uint seed)
{
	Sampler sampler;
	// Pixel, 누적 Sample, 실험 Seed를 구분하고 차원 번호는 0부터 시작한다.
	sampler.state = pcg4d(uint4(pixel, index, seed));
	sampler.state.w = 0;
	return sampler;
}
