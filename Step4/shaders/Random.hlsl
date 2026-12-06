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
    return float(pcg4d(state).x >> 8) * (1.0f / 16777216.0f);
}

// 이 아래는 해당 프로젝트에서 작성
struct Sampler
{
    uint4 state;

    float next_1d()
    {
        return RandomFloat(state);
    }

    float2 next_2d()
    {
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