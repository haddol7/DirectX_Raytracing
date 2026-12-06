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

// ---[ Structures ]---

struct HitInfo
{
    float4 AlbedoAndHitT;
    float4 Emission;

	// w : 0 - miss, 1 - hit
	float4 NormalAndHit;
};

struct SurfaceMaterial
{
    float4 albedo;
    float4 emission;
    float4 parameters;
};

struct Attributes 
{
	float2 uv;
};

struct ShadowPayload
{
	uint occluded;
};

// ---[ Constant Buffers ]---

cbuffer ViewCB : register(b0)
{
	matrix view;
	float4 viewOriginAndTanHalfFovY;
	float2 resolution;
};

cbuffer RenderCB : register(b1)
{
    uint sampleIndex;
    uint randomSeed;
    float rayEpsilon;
    float rayTMin;
    uint maxDepth;
    uint3 renderPadding;
};

cbuffer LightCB : register(b2)
{
	float3 lightOrigin;
	float shadowEpsilon;
	float3 lightEdgeU;
	float lightArea;
	float3 lightEdgeV;
	float lightPadding0;
	float3 lightRadiance;
	float lightPadding1;
};

// ---[ Resources ]---

RWTexture2D<float4> RTOutput				: register(u0);
RWTexture2D<float4> Accumulation			: register(u1);
RWTexture2D<float4> AccumulationError		: register(u2);
RaytracingAccelerationStructure SceneBVH	: register(t0);

ByteAddressBuffer indices					: register(t1);
ByteAddressBuffer vertices					: register(t2);

StructuredBuffer<SurfaceMaterial> materials	: register(t3);
StructuredBuffer<uint> triangleMaterials	: register(t4);


struct MeshData { uint vertexOffset, indexOffset, indexCount, vertexCount; uint triangleOffset; uint3 padding; };
struct InstanceData { uint meshIndex; float orientation; uint2 padding; };
StructuredBuffer<MeshData> meshData : register(t5);
StructuredBuffer<InstanceData> instanceData : register(t6);
HitInfo MakeEmptyHit()
{
    HitInfo result = (HitInfo)0;
    result.AlbedoAndHitT.w = -1;
    return result;
}
