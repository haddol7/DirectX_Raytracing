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

#pragma once

#include "Common.h"
#include <cstddef>

//--------------------------------------------------------------------------------------
// Helpers
//--------------------------------------------------------------------------------------

static bool CompareVector3WithEpsilon(const DirectX::XMFLOAT3& lhs, const DirectX::XMFLOAT3& rhs)
{
	const DirectX::XMFLOAT3 vector3Epsilon = DirectX::XMFLOAT3(0.00001f, 0.00001f, 0.00001f);
	return DirectX::XMVector3NearEqual(DirectX::XMLoadFloat3(&lhs), DirectX::XMLoadFloat3(&rhs), DirectX::XMLoadFloat3(&vector3Epsilon)) == TRUE;
}

static bool CompareVector2WithEpsilon(const DirectX::XMFLOAT2& lhs, const DirectX::XMFLOAT2& rhs)
{
	const DirectX::XMFLOAT2 vector2Epsilon = DirectX::XMFLOAT2(0.00001f, 0.00001f);
	return DirectX::XMVector3NearEqual(DirectX::XMLoadFloat2(&lhs), DirectX::XMLoadFloat2(&rhs), DirectX::XMLoadFloat2(&vector2Epsilon)) == TRUE;
}

//--------------------------------------------------------------------------------------
// Global Structures
//--------------------------------------------------------------------------------------

//TODO : Structure 변수 최적화가 trivial한가?
//	어떻게 확인할 수 있을까?
struct ConfigInfo 
{
	int				width = 768;
	int				height = 768;
	bool			vsync = true;
	std::string		model = "models/cornell.obj";
	uint32_t samples = 128;
	std::string scene = "assets/house-refined/scene.arp";
    std::string medium;
	bool exitWhenDone = false;
	uint32_t seed = 0;
	uint32_t maxDepth = 18;
	std::string output = "results/volume.pfm";
	HINSTANCE		instance = NULL;
};

struct Vertex
{
	DirectX::XMFLOAT3 position;
	DirectX::XMFLOAT2 uv;
	DirectX::XMFLOAT3 normal = {};

	bool operator==(const Vertex &v) const 
	{
		return position.x == v.position.x
			&& position.y == v.position.y
			&& position.z == v.position.z
			&& uv.x == v.uv.x
			&& uv.y == v.uv.y;
	}

	Vertex& operator=(const Vertex& v) 
	{
		position = v.position;
		uv = v.uv;
		return *this;
	}
};

struct Material 
{
	std::string name = "defaultMaterial";
	std::string texturePath = "";
	float  textureResolution = 512;
};


//모델의 material
struct SurfaceMaterial
{
	DirectX::XMFLOAT4 albedo;
	// RGB is radiance. w holds a one-based Veach sphere-light ID, or 0.
	DirectX::XMFLOAT4 emission;
	// x=texture layer, y=alpha cutoff, z=two sided, w=Beckmann alpha (0 for diffuse).
	DirectX::XMFLOAT4 parameters = {-1, 0, 0, 0};
	DirectX::XMFLOAT4 conductorEta = {};
	DirectX::XMFLOAT4 conductorK = {};
};

// A Mesh owns a range of shared buffers. Its BLAS uses local vertex indices.
struct MeshData
{
    uint32_t vertexOffset, indexOffset, indexCount, vertexCount;
    uint32_t triangleOffset, padding[3];
};
static_assert(sizeof(MeshData) == 32);

struct InstanceSource
{
    // D3D12_RAYTRACING_INSTANCE_DESC::Transform: three row-major float4 rows.
    float transform[12];
    uint32_t meshIndex, padding[3];
};
static_assert(sizeof(InstanceSource) == 64);

struct InstanceData
{
    uint32_t meshIndex;
    float orientation;
    uint32_t padding[2];
};
static_assert(sizeof(InstanceData) == 16);

struct CameraData
{
    DirectX::XMFLOAT4 right, up, forward, origin;
};
static_assert(sizeof(CameraData) == 64);

struct SphereLightData
{
    DirectX::XMFLOAT3 center;
    float radius;
    DirectX::XMFLOAT3 radiance;
    float padding;
};
static_assert(sizeof(SphereLightData) == 32);

struct SceneConstants
{
    uint32_t environmentWidth, environmentHeight;
    float environmentIntegral, environmentScale;
    DirectX::XMFLOAT3 spotPosition;
    float spotCutoff;
    DirectX::XMFLOAT3 spotDirection;
    float spotBeam;
    DirectX::XMFLOAT3 spotIntensity;
    float padding;
    uint32_t sphereLightCount = 0;
    uint32_t lightPadding[3] = {};
    SphereLightData sphereLights[3] = {};
};
static_assert(offsetof(SceneConstants, sphereLightCount) == 64);
static_assert(sizeof(SceneConstants) == 176);
static_assert(sizeof(Vertex) == 32);
static_assert(sizeof(SurfaceMaterial) == 80);

struct Model
{
    std::vector<Vertex> vertices;
    std::vector<uint32_t> indices;
    std::vector<SurfaceMaterial> materials;
    std::vector<uint32_t> triangleMaterials;
    std::vector<MeshData> meshes;
    std::vector<InstanceSource> instances;
    std::vector<UINT8> albedoPixels;
    uint32_t textureSize = 1, textureLayers = 1;
    std::vector<DirectX::XMFLOAT4> environmentPixels;
    std::vector<float> environmentCdf;
    CameraData camera;
    SceneConstants scene;
    float rectangleLight[16] = {};
};

struct TextureInfo
{
	std::vector<UINT8> pixels;
	int width = 0;
	int height = 0;
	int stride = 0;
	int offset = 0;
};

//struct MaterialCB 
//{
//	DirectX::XMFLOAT4 resolution;
//};

struct RenderCB 
{
	uint32_t sampleIndex = 0;
	uint32_t seed = 0;
	// Mitsuba - Float32 RayEpsilon = 2^-24 * 1500
	float rayEpsilon = 0.00008940696716308594f;
	float rayTMin = 0.0f;
	uint32_t maxDepth = 8;
	uint32_t padding[3] = {};
};


static_assert(sizeof(RenderCB) == 32, "RenderCB must match HLSL");

struct LightCB
{
	DirectX::XMFLOAT3 origin;
	// Mitsuba ShadowEpsilon = RayEpsilon * 10.
	float shadowEpsilon = 0.0008940696716308594f;
	DirectX::XMFLOAT3 edgeU;
	float area = 0;
	DirectX::XMFLOAT3 edgeV;
	float padding0 = 0;
	DirectX::XMFLOAT3 emission;
	float padding1 = 0;
};
static_assert(sizeof(LightCB) == 64, "LightCB must match the HLSL 16-byte rows");

struct ViewCB
{
	DirectX::XMMATRIX view = DirectX::XMMatrixIdentity();
	DirectX::XMFLOAT4 viewOriginAndTanHalfFovY = DirectX::XMFLOAT4(0, 0.f, 0.f, 0.f);
	DirectX::XMFLOAT2 resolution = DirectX::XMFLOAT2(1280, 720);
};

//--------------------------------------------------------------------------------------
// D3D12
//--------------------------------------------------------------------------------------

struct D3D12BufferCreateInfo
{
	UINT64 size = 0;
	UINT64 alignment = 0;
	D3D12_HEAP_TYPE heapType = D3D12_HEAP_TYPE_DEFAULT;
	D3D12_RESOURCE_FLAGS flags = D3D12_RESOURCE_FLAG_NONE;
	D3D12_RESOURCE_STATES state = D3D12_RESOURCE_STATE_COMMON;

	D3D12BufferCreateInfo() {}

	D3D12BufferCreateInfo(UINT64 InSize, D3D12_RESOURCE_FLAGS InFlags) : size(InSize), flags(InFlags) {}

	D3D12BufferCreateInfo(UINT64 InSize, D3D12_HEAP_TYPE InHeapType, D3D12_RESOURCE_STATES InState) :
		size(InSize),
		heapType(InHeapType),
		state(InState) {}

	D3D12BufferCreateInfo(UINT64 InSize, D3D12_RESOURCE_FLAGS InFlags, D3D12_RESOURCE_STATES InState) :
		size(InSize),
		flags(InFlags),
		state(InState) {}

	D3D12BufferCreateInfo(UINT64 InSize, UINT64 InAlignment, D3D12_HEAP_TYPE InHeapType, D3D12_RESOURCE_FLAGS InFlags, D3D12_RESOURCE_STATES InState) :
		size(InSize),
		alignment(InAlignment),
		heapType(InHeapType),
		flags(InFlags),
		state(InState) {}
};

struct D3D12ShaderCompilerInfo 
{
	dxc::DxcDllSupport		DxcDllHelper;
	IDxcCompiler*			compiler = nullptr;
	IDxcLibrary*			library = nullptr;
};

struct D3D12ShaderInfo 
{
	LPCWSTR		filename = nullptr;
	LPCWSTR		entryPoint = nullptr;
	LPCWSTR		targetProfile = nullptr;
	LPCWSTR*	arguments = nullptr;
	DxcDefine*	defines = nullptr;
	UINT32		argCount = 0;
	UINT32		defineCount = 0;

	D3D12ShaderInfo() {}
	D3D12ShaderInfo(LPCWSTR inFilename, LPCWSTR inEntryPoint, LPCWSTR inProfile)
	{
		filename = inFilename;
		entryPoint = inEntryPoint;
		targetProfile = inProfile;
	}
};

struct MediumConstants
{
    DirectX::XMFLOAT3 minimum;
    float extinction;
    DirectX::XMFLOAT3 maximum;
    float albedo;
    float anisotropy;
    uint32_t resolution[3];
    float majorant;
    uint32_t maxScatteringEvents;
    uint32_t padding[2];
};
static_assert(sizeof(MediumConstants) == 64);
struct MediumData
{
    MediumConstants constants;
    std::vector<float> density;
};

struct D3D12Resources 
{
	ID3D12Resource*									DXROutput;

	ID3D12Resource*									vertexBuffer = nullptr;
	D3D12_VERTEX_BUFFER_VIEW						vertexBufferView;
	ID3D12Resource*									indexBuffer = nullptr;
	D3D12_INDEX_BUFFER_VIEW							indexBufferView;

	ID3D12Resource*									viewCB = nullptr;
	ViewCB											viewCBData;
	UINT8*											viewCBStart = nullptr;

	//ID3D12Resource*									materialCB = nullptr;
	//MaterialCB										materialCBData;	
	//UINT8*											materialCBStart = nullptr;

	ID3D12Resource* renderCB = nullptr; // SampleIndex, seed, Epsilon
	RenderCB renderCBData;
	ID3D12Resource* lightCB = nullptr;
	LightCB lightCBData;
	UINT8* renderCBStart = nullptr;
	
	ID3D12Resource* surfaceMaterials = nullptr; // SRV - Albedo + Emission
	ID3D12Resource* triangleMaterials = nullptr; // SRV - Material index 
	ID3D12Resource* accumulation = nullptr;
    ID3D12Resource* meshData = nullptr;
    ID3D12Resource* instanceData = nullptr;
    ID3D12Resource* albedoMaps = nullptr;
    ID3D12Resource* environmentMap = nullptr;
    ID3D12Resource* environmentCdf = nullptr;
    ID3D12Resource* sceneCB = nullptr;
    ID3D12Resource* mediumCB = nullptr;
    ID3D12Resource* densityGrid = nullptr;
    std::vector<ID3D12Resource*> textureUploads;
    CameraData camera;
    SceneConstants sceneCBData;
	ID3D12Resource* accumulationError = nullptr; // UAV
	uint32_t sampleCount = 0;

	ID3D12DescriptorHeap*							rtvHeap = nullptr;
	ID3D12DescriptorHeap*							descriptorHeap = nullptr;

	ID3D12Resource*									texture = nullptr;
	ID3D12Resource*									textureUploadResource = nullptr;

	UINT											rtvDescSize = 0;

	float											translationOffset = 0;
	DirectX::XMFLOAT3								eyePosition;
};

struct D3D12Global
{
	IDXGIFactory4*									factory = nullptr;
	IDXGIAdapter1*									adapter = nullptr;
	ID3D12Device5*									device = nullptr;
	ID3D12GraphicsCommandList4*						cmdList = nullptr;
	ID3D12CommandQueue*								cmdQueue = nullptr;
	ID3D12CommandAllocator*							cmdAlloc[2] = { nullptr, nullptr };

	IDXGISwapChain3*								swapChain = nullptr;
	ID3D12Resource*									backBuffer[2] = { nullptr, nullptr };

	ID3D12Fence*									fence = nullptr;
	UINT64											fenceValues[2] = { 0, 0 };
	HANDLE											fenceEvent;
	UINT											frameIndex = 0;

	int												width = 640;
	int												height = 360;
	bool											vsync = false;
};

//--------------------------------------------------------------------------------------
//  DXR
//--------------------------------------------------------------------------------------

struct AccelerationStructureBuffer
{
	ID3D12Resource* pScratch = nullptr;
	ID3D12Resource* pResult = nullptr;
	ID3D12Resource* pInstanceDesc = nullptr;	// only used in top-level AS
};

struct RtProgram
{
	D3D12ShaderInfo			info = {};
	IDxcBlob*				blob = nullptr;
	ID3D12RootSignature*	pRootSignature = nullptr;

	D3D12_DXIL_LIBRARY_DESC	dxilLibDesc;
	D3D12_EXPORT_DESC		exportDesc;
	D3D12_STATE_SUBOBJECT	subobject;
	std::wstring			exportName;

	RtProgram()
	{
		exportDesc.ExportToRename = nullptr;
	}

	RtProgram(D3D12ShaderInfo shaderInfo)
	{
		info = shaderInfo;
		subobject.Type = D3D12_STATE_SUBOBJECT_TYPE_DXIL_LIBRARY;
		exportName = shaderInfo.entryPoint;
		exportDesc.ExportToRename = nullptr;
		exportDesc.Flags = D3D12_EXPORT_FLAG_NONE;
	}

	void SetBytecode()
	{
		exportDesc.Name = exportName.c_str();

		dxilLibDesc.NumExports = 1;
		dxilLibDesc.pExports = &exportDesc;
		dxilLibDesc.DXILLibrary.BytecodeLength = blob->GetBufferSize();
		dxilLibDesc.DXILLibrary.pShaderBytecode = blob->GetBufferPointer();

		subobject.pDesc = &dxilLibDesc;
	}

};

struct HitProgram
{
	RtProgram ahs;
	RtProgram chs;

	std::wstring exportName;
	D3D12_HIT_GROUP_DESC desc = {};
	D3D12_STATE_SUBOBJECT subobject = {};

	HitProgram() {}
	HitProgram(LPCWSTR name) : exportName(name)
	{
		desc = {};
		desc.HitGroupExport = exportName.c_str();
		subobject.Type = D3D12_STATE_SUBOBJECT_TYPE_HIT_GROUP;
		subobject.pDesc = &desc;
	}

	void SetExports(bool anyHit)
	{
		desc.HitGroupExport = exportName.c_str();
		if (anyHit) desc.AnyHitShaderImport = ahs.exportDesc.Name;
		desc.ClosestHitShaderImport = chs.exportDesc.Name;
	}

};

struct DXRGlobal
{
	AccelerationStructureBuffer						TLAS;
	AccelerationStructureBuffer						BLAS;
	std::vector<AccelerationStructureBuffer> bottomLevels;
	std::vector<InstanceSource> instances;
	uint64_t										tlasSize;

	ID3D12Resource*									shaderTable = nullptr;
	uint32_t										shaderTableRecordSize = 0;

	RtProgram										rgs;
	RtProgram										miss;
	HitProgram										hit;

	ID3D12StateObject*								rtpso = nullptr;
	ID3D12StateObjectProperties*					rtpsoInfo = nullptr;
};
