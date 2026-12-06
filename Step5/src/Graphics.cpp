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

#include <wrl.h>
#include <atlcomcli.h>
#include <filesystem> 
#include <fstream>
#include <stdexcept>
#include <cmath>

#include "Graphics.h"
#include "SceneData.h"
#include "Utils.h"

using namespace std;
using namespace DirectX;
using Microsoft::WRL::ComPtr;

//--------------------------------------------------------------------------------------
// Resource Functions
//--------------------------------------------------------------------------------------

namespace D3DResources
{

/**
* Create a GPU buffer resource.
*/
void Create_Buffer(D3D12Global &d3d, D3D12BufferCreateInfo& info, ID3D12Resource** ppResource)
{
	D3D12_HEAP_PROPERTIES heapDesc = {};
	heapDesc.Type = info.heapType;
	heapDesc.CreationNodeMask = 1;
	heapDesc.VisibleNodeMask = 1;

	D3D12_RESOURCE_DESC resourceDesc = {};
	resourceDesc.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER;
	resourceDesc.Alignment = info.alignment;
	resourceDesc.Height = 1;
	resourceDesc.DepthOrArraySize = 1;
	resourceDesc.MipLevels = 1;
	resourceDesc.Format = DXGI_FORMAT_UNKNOWN;
	resourceDesc.SampleDesc.Count = 1;
	resourceDesc.SampleDesc.Quality = 0;
	resourceDesc.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
	resourceDesc.Width = info.size;
	resourceDesc.Flags = info.flags;

	// Create the GPU resource
	HRESULT hr = d3d.device->CreateCommittedResource(&heapDesc, D3D12_HEAP_FLAG_NONE, &resourceDesc, info.state, nullptr, IID_PPV_ARGS(ppResource));
	Utils::Validate(hr, L"Error: failed to create buffer resource!");
}

/**
* Create a texture.
*/
void Create_Texture(D3D12Global &d3d, D3D12Resources &resources, Material &material) 
{
	// Load the texture
	TextureInfo texture = Utils::LoadTexture(material.texturePath);
	material.textureResolution = static_cast<float>(texture.width);

	// Describe the texture
	D3D12_RESOURCE_DESC textureDesc = {};
	textureDesc.Width = texture.width;
	textureDesc.Height = texture.height;
	textureDesc.MipLevels = 1;
	textureDesc.DepthOrArraySize = 1;
	textureDesc.SampleDesc.Count = 1;
	textureDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
	textureDesc.Dimension = D3D12_RESOURCE_DIMENSION_TEXTURE2D;

	// Create the texture resource
	HRESULT hr = d3d.device->CreateCommittedResource(&DefaultHeapProperties, D3D12_HEAP_FLAG_NONE, &textureDesc, D3D12_RESOURCE_STATE_COPY_DEST, nullptr, IID_PPV_ARGS(&resources.texture));
	Utils::Validate(hr, L"Error: failed to create texture!");
#if NAME_D3D_RESOURCES
	resources.texture->SetName(L"Texture");
#endif

	// Describe the resource
	D3D12_RESOURCE_DESC resourceDesc = {};
	resourceDesc.Width = (texture.width * texture.height * texture.stride);
	resourceDesc.Height = 1;
	resourceDesc.DepthOrArraySize = 1;
	resourceDesc.MipLevels = 1;
	resourceDesc.SampleDesc.Count = 1;
	resourceDesc.Format = DXGI_FORMAT_UNKNOWN;
	resourceDesc.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
	resourceDesc.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER;

	// Create the upload heap
	hr = d3d.device->CreateCommittedResource(&UploadHeapProperties, D3D12_HEAP_FLAG_NONE, &resourceDesc, D3D12_RESOURCE_STATE_GENERIC_READ, nullptr, IID_PPV_ARGS(&resources.textureUploadResource));
	Utils::Validate(hr, L"Error: failed to create texture upload heap!");
#if NAME_D3D_RESOURCES
	resources.textureUploadResource->SetName(L"Texture Upload Buffer");
#endif

	// Upload the texture to the GPU
	Upload_Texture(d3d, resources.texture, resources.textureUploadResource, texture);
}

/**
 * Copy a texture from the CPU to the GPU upload heap, then schedule a copy to the default heap.
 */
void Upload_Texture(D3D12Global &d3d, ID3D12Resource* destResource, ID3D12Resource* srcResource, const TextureInfo &texture)
{
	// Copy the pixel data to the upload heap resource
	UINT8* pData;
	HRESULT hr = srcResource->Map(0, nullptr, reinterpret_cast<void**>(&pData));
	memcpy(pData, texture.pixels.data(), texture.width * texture.height * texture.stride);
	srcResource->Unmap(0, nullptr);

	// Describe the upload heap resource location for the copy
	D3D12_SUBRESOURCE_FOOTPRINT subresource = {};
	subresource.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
	subresource.Width = texture.width;
	subresource.Height = texture.height;
	subresource.RowPitch = (texture.width * texture.stride);
	subresource.Depth = 1;

	D3D12_PLACED_SUBRESOURCE_FOOTPRINT footprint = {};
	footprint.Offset = texture.offset;
	footprint.Footprint = subresource;

	D3D12_TEXTURE_COPY_LOCATION source = {};
	source.pResource = srcResource;
	source.PlacedFootprint = footprint;
	source.Type = D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT;

	// Describe the default heap resource location for the copy
	D3D12_TEXTURE_COPY_LOCATION destination = {};
	destination.pResource = destResource;
	destination.SubresourceIndex = 0;
	destination.Type = D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX;

	// Copy the buffer resource from the upload heap to the texture resource on the default heap
	d3d.cmdList->CopyTextureRegion(&destination, 0, 0, 0, &source, nullptr);

	// Transition the texture to a shader resource
	D3D12_RESOURCE_BARRIER barrier = {};
	barrier.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
	barrier.Transition.pResource = destResource;
	barrier.Transition.StateBefore = D3D12_RESOURCE_STATE_COPY_DEST;
	barrier.Transition.StateAfter = D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE;
	barrier.Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;

	d3d.cmdList->ResourceBarrier(1, &barrier);
}

/*
* Create the vertex buffer.
*/
void Create_Vertex_Buffer(D3D12Global &d3d, D3D12Resources &resources, Model &model) 
{
	// Create the vertex buffer resource
	D3D12BufferCreateInfo info(((UINT)model.vertices.size() * sizeof(Vertex)), D3D12_HEAP_TYPE_UPLOAD, D3D12_RESOURCE_STATE_GENERIC_READ);
	Create_Buffer(d3d, info, &resources.vertexBuffer);
#if NAME_D3D_RESOURCES
	resources.vertexBuffer->SetName(L"Vertex Buffer");
#endif

	// Copy the vertex data to the vertex buffer
	UINT8* pVertexDataBegin;
	D3D12_RANGE readRange = {};
	HRESULT hr = resources.vertexBuffer->Map(0, &readRange, reinterpret_cast<void**>(&pVertexDataBegin));
	Utils::Validate(hr, L"Error: failed to map vertex buffer!");

	memcpy(pVertexDataBegin, model.vertices.data(), info.size);
	resources.vertexBuffer->Unmap(0, nullptr);

	// Initialize the vertex buffer view
	resources.vertexBufferView.BufferLocation = resources.vertexBuffer->GetGPUVirtualAddress();
	resources.vertexBufferView.StrideInBytes = sizeof(Vertex);
	resources.vertexBufferView.SizeInBytes = static_cast<UINT>(info.size);
}

/**
* Create the index buffer.
*/
void Create_Index_Buffer(D3D12Global &d3d, D3D12Resources &resources, Model &model) 
{
	// Create the index buffer resource
	D3D12BufferCreateInfo info((UINT)model.indices.size() * sizeof(UINT), D3D12_HEAP_TYPE_UPLOAD, D3D12_RESOURCE_STATE_GENERIC_READ);
	Create_Buffer(d3d, info, &resources.indexBuffer);
#if NAME_D3D_RESOURCES
	resources.indexBuffer->SetName(L"Index Buffer");
#endif

	// Copy the index data to the index buffer
	UINT8* pIndexDataBegin;
	D3D12_RANGE readRange = {};
	HRESULT hr = resources.indexBuffer->Map(0, &readRange, reinterpret_cast<void**>(&pIndexDataBegin));
	Utils::Validate(hr, L"Error: failed to map index buffer!");

	memcpy(pIndexDataBegin, model.indices.data(), info.size);
	resources.indexBuffer->Unmap(0, nullptr);

	// Initialize the index buffer view
	resources.indexBufferView.BufferLocation = resources.indexBuffer->GetGPUVirtualAddress();
	resources.indexBufferView.SizeInBytes = static_cast<UINT>(info.size);
	resources.indexBufferView.Format = DXGI_FORMAT_R32_UINT;
}

/*
* Create a constant buffer.
*/
void Create_Constant_Buffer(D3D12Global &d3d, ID3D12Resource** buffer, UINT64 size) 
{
	D3D12BufferCreateInfo bufferInfo((size + 255) & ~255, D3D12_HEAP_TYPE_UPLOAD, D3D12_RESOURCE_STATE_GENERIC_READ);
	Create_Buffer(d3d, bufferInfo, buffer);
}

/**
* Create the back buffer's RTV view.
*/
void Create_BackBuffer_RTV(D3D12Global &d3d, D3D12Resources &resources)
{
	HRESULT hr;
	D3D12_CPU_DESCRIPTOR_HANDLE rtvHandle;

	rtvHandle = resources.rtvHeap->GetCPUDescriptorHandleForHeapStart();

	// Create a RTV for each back buffer
	for (UINT n = 0; n < 2; n++)
	{
		hr = d3d.swapChain->GetBuffer(n, IID_PPV_ARGS(&d3d.backBuffer[n]));
		Utils::Validate(hr, L"Error: failed to get swap chain buffer!");

		d3d.device->CreateRenderTargetView(d3d.backBuffer[n], nullptr, rtvHandle);

#if NAME_D3D_RESOURCES
		if (n == 0) d3d.backBuffer[n]->SetName(L"Back Buffer 0");
		else d3d.backBuffer[n]->SetName(L"Back Buffer 1");
#endif

		rtvHandle.ptr += resources.rtvDescSize;
	}
}

/**
* Create and initialize the view constant buffer.
*/
void Create_View_CB(D3D12Global &d3d, D3D12Resources &resources) 
{
	Create_Constant_Buffer(d3d, &resources.viewCB, sizeof(ViewCB));
#if NAME_D3D_RESOURCES
	resources.viewCB->SetName(L"View Constant Buffer");
#endif

	HRESULT hr = resources.viewCB->Map(0, nullptr, reinterpret_cast<void**>(&resources.viewCBStart));
	Utils::Validate(hr, L"Error: failed to map View constant buffer!");

	memcpy(resources.viewCBStart, &resources.viewCBData, sizeof(resources.viewCBData));
}


void Update_Render_CB(D3D12Resources& resources)
{
	// frameIndex is a swap-chain index
	resources.renderCBData.sampleIndex = resources.sampleCount;
	memcpy(resources.renderCBStart, &resources.renderCBData, sizeof(RenderCB));
}

void Create_Render_CB(D3D12Global& d3d, D3D12Resources& resources)
{
	Create_Constant_Buffer(d3d, &resources.renderCB, sizeof(RenderCB));
	HRESULT hr = resources.renderCB->Map(0, nullptr, reinterpret_cast<void**>(&resources.renderCBStart));
	Utils::Validate(hr, L"Error: failed to map Render constant buffer!");
	Update_Render_CB(resources);
}

/**
* Create the RTV descriptor heap.
*/
void Create_Descriptor_Heaps(D3D12Global &d3d, D3D12Resources &resources)
{
	// Describe the RTV descriptor heap
	D3D12_DESCRIPTOR_HEAP_DESC rtvDesc = {};
	rtvDesc.NumDescriptors = 2;
	rtvDesc.Type = D3D12_DESCRIPTOR_HEAP_TYPE_RTV;
	rtvDesc.Flags = D3D12_DESCRIPTOR_HEAP_FLAG_NONE;

	// Create the RTV heap
	HRESULT hr = d3d.device->CreateDescriptorHeap(&rtvDesc, IID_PPV_ARGS(&resources.rtvHeap));
	Utils::Validate(hr, L"Error: failed to create RTV descriptor heap!");
#if NAME_D3D_RESOURCES
	resources.rtvHeap->SetName(L"RTV Descriptor Heap");
#endif

	resources.rtvDescSize = d3d.device->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_RTV);
}

/**
* Update the view constant buffer.
*/

// TODO : ImGUI 혹은 WinAPI를 이용해서 이동 방식 변환
void Update_View_CB(D3D12Global &d3d, D3D12Resources &resources)
{
    const CameraData& camera = resources.camera;
    resources.viewCBData.view = DirectX::XMMatrixSet(
        camera.right.x, camera.up.x, camera.forward.x, 0,
        camera.right.y, camera.up.y, camera.forward.y, 0,
        camera.right.z, camera.up.z, camera.forward.z, 0, 0, 0, 0, 1);
    // CPU matrix storage is the transpose of HLSL's view[row] camera vectors.
    const float aspect = float(d3d.width) / d3d.height;
    resources.viewCBData.viewOriginAndTanHalfFovY = DirectX::XMFLOAT4(
        camera.origin.x, camera.origin.y, camera.origin.z, camera.origin.w / aspect);
    resources.viewCBData.resolution = DirectX::XMFLOAT2(float(d3d.width), float(d3d.height));
    memcpy(resources.viewCBStart, &resources.viewCBData, sizeof(ViewCB));
}

// AI created.
void Create_Surface_Materials(D3D12Global& d3d, D3D12Resources& resources, const Model& model)
{
	D3D12BufferCreateInfo materialInfo(model.materials.size() * sizeof(SurfaceMaterial), D3D12_HEAP_TYPE_UPLOAD, D3D12_RESOURCE_STATE_GENERIC_READ);
	Create_Buffer(d3d, materialInfo, &resources.surfaceMaterials);
	void* mapped = nullptr;
	HRESULT hr = resources.surfaceMaterials->Map(0, nullptr, &mapped);
	Utils::Validate(hr, L"Error: failed to map surface materials!");
	memcpy(mapped, model.materials.data(), materialInfo.size);
	resources.surfaceMaterials->Unmap(0, nullptr);

	D3D12BufferCreateInfo idInfo(model.triangleMaterials.size() * sizeof(uint32_t), D3D12_HEAP_TYPE_UPLOAD, D3D12_RESOURCE_STATE_GENERIC_READ);
	Create_Buffer(d3d, idInfo, &resources.triangleMaterials);
	hr = resources.triangleMaterials->Map(0, nullptr, &mapped);
	Utils::Validate(hr, L"Error: failed to map triangle material IDs!");
	memcpy(mapped, model.triangleMaterials.data(), idInfo.size);
	resources.triangleMaterials->Unmap(0, nullptr);
}


void Create_Light_CB(D3D12Global &d3d, D3D12Resources &resources, const Model &model)
{
    memcpy(&resources.lightCBData, model.rectangleLight, sizeof(LightCB));
    Create_Constant_Buffer(d3d, &resources.lightCB, sizeof(LightCB));
    void* mapped = nullptr;
    Utils::Validate(resources.lightCB->Map(0, nullptr, &mapped), L"Map light failed");
    memcpy(mapped, &resources.lightCBData, sizeof(LightCB));
    resources.lightCB->Unmap(0, nullptr);
}

/**
 * Release the resources.
 */
void Destroy(D3D12Resources& resources)
{
	if (resources.viewCB) resources.viewCB->Unmap(0, nullptr);
	if (resources.viewCBStart) resources.viewCBStart = nullptr;
	if (resources.renderCB) resources.renderCB->Unmap(0, nullptr);
	resources.renderCBStart = nullptr;

	SAFE_RELEASE(resources.DXROutput);
	SAFE_RELEASE(resources.vertexBuffer);
	SAFE_RELEASE(resources.indexBuffer);
	SAFE_RELEASE(resources.viewCB);
	SAFE_RELEASE(resources.renderCB);
	SAFE_RELEASE(resources.lightCB);
	SAFE_RELEASE(resources.surfaceMaterials);
	SAFE_RELEASE(resources.triangleMaterials);
	SAFE_RELEASE(resources.accumulation);
    SAFE_RELEASE(resources.meshData); SAFE_RELEASE(resources.instanceData);
    SAFE_RELEASE(resources.albedoMaps); SAFE_RELEASE(resources.environmentMap);
    SAFE_RELEASE(resources.environmentCdf); SAFE_RELEASE(resources.sceneCB);
    SAFE_RELEASE(resources.mediumCB);
    SAFE_RELEASE(resources.densityGrid);
    for (auto upload : resources.textureUploads) SAFE_RELEASE(upload);
    resources.textureUploads.clear();
	SAFE_RELEASE(resources.accumulationError);
	SAFE_RELEASE(resources.rtvHeap);
	SAFE_RELEASE(resources.descriptorHeap);
	SAFE_RELEASE(resources.texture);
	SAFE_RELEASE(resources.textureUploadResource);
}

}

//--------------------------------------------------------------------------------------
// D3D12 Shader Functions
//--------------------------------------------------------------------------------------

namespace D3DShaders
{

/**
* Compile an HLSL shader using dxcompiler.
*/
void Compile_Shader(D3D12ShaderCompilerInfo &compilerInfo, D3D12ShaderInfo &info, IDxcBlob** blob) 
{
	HRESULT hr;
	UINT32 code(0);
	IDxcBlobEncoding* pShaderText(nullptr);

	// Load and encode the shader file
	hr = compilerInfo.library->CreateBlobFromFile(info.filename, &code, &pShaderText);
	Utils::Validate(hr, L"Error: failed to create blob from shader file!");

	// Create the compiler include handler
	CComPtr<IDxcIncludeHandler> dxcIncludeHandler;
	hr = compilerInfo.library->CreateIncludeHandler(&dxcIncludeHandler);
	Utils::Validate(hr, L"Error: failed to create include handler");

	// Compile the shader
	IDxcOperationResult* result;
	hr = compilerInfo.compiler->Compile(
		pShaderText, 
		info.filename, 
		info.entryPoint, 
		info.targetProfile, 
		info.arguments, 
		info.argCount, 
		info.defines, 
		info.defineCount, 
		dxcIncludeHandler, 
		&result);

	Utils::Validate(hr, L"Error: failed to compile shader!");

	// Verify the result
	result->GetStatus(&hr);
	if (FAILED(hr)) 
	{
		IDxcBlobEncoding* error;
		hr = result->GetErrorBuffer(&error);
		Utils::Validate(hr, L"Error: failed to get shader compiler error buffer!");

		// Convert error blob to a string
		vector<char> infoLog(error->GetBufferSize() + 1);
		memcpy(infoLog.data(), error->GetBufferPointer(), error->GetBufferSize());
		infoLog[error->GetBufferSize()] = 0;

		string errorMsg = "Shader Compiler Error:\n";
		errorMsg.append(infoLog.data());

		std::ofstream("shader-errors.txt") << errorMsg;
        throw std::runtime_error(errorMsg);
	}

	hr = result->GetResult(blob);
	Utils::Validate(hr, L"Error: failed to get shader blob result!");
}

/**
* Compile an HLSL ray tracing shader using dxcompiler.
*/
void Compile_Shader(D3D12ShaderCompilerInfo &compilerInfo, RtProgram &program) 
{
	Compile_Shader(compilerInfo, program.info, &program.blob);	
	program.SetBytecode();
}

/**
* Initialize the shader compiler.
*/
void Init_Shader_Compiler(D3D12ShaderCompilerInfo &shaderCompiler) 
{
	HRESULT hr = shaderCompiler.DxcDllHelper.Initialize();
	Utils::Validate(hr, L"Failed to initialize DxCDllSupport!");

	hr = shaderCompiler.DxcDllHelper.CreateInstance(CLSID_DxcCompiler, &shaderCompiler.compiler);
	Utils::Validate(hr, L"Failed to create DxcCompiler!");

	hr = shaderCompiler.DxcDllHelper.CreateInstance(CLSID_DxcLibrary, &shaderCompiler.library);
	Utils::Validate(hr, L"Failed to create DxcLibrary!");
}

/**
 * Release shader compiler resources.
 */
void Destroy(D3D12ShaderCompilerInfo &shaderCompiler)
{
	SAFE_RELEASE(shaderCompiler.compiler);
	SAFE_RELEASE(shaderCompiler.library);
	shaderCompiler.DxcDllHelper.Cleanup();
}

}

//--------------------------------------------------------------------------------------
// D3D12 Functions
//--------------------------------------------------------------------------------------

namespace D3D12
{

/**
* Create the device.
*/
void Create_Device(D3D12Global &d3d)
{
#if defined(_DEBUG)
	// Enable the D3D12 debug layer.
	{
		ID3D12Debug* debugController;
		if (SUCCEEDED(D3D12GetDebugInterface(IID_PPV_ARGS(&debugController))))
		{
			debugController->EnableDebugLayer();
		}
	}
#endif

	// Create a DXGI Factory
	HRESULT hr = CreateDXGIFactory1(IID_PPV_ARGS(&d3d.factory));
	Utils::Validate(hr, L"Error: failed to create DXGI factory!");

	// Create the device
	d3d.adapter = nullptr;
	for (UINT adapterIndex = 0; DXGI_ERROR_NOT_FOUND != d3d.factory->EnumAdapters1(adapterIndex, &d3d.adapter); ++adapterIndex)
	{
		DXGI_ADAPTER_DESC1 adapterDesc;
		d3d.adapter->GetDesc1(&adapterDesc);

		if (adapterDesc.Flags & DXGI_ADAPTER_FLAG_SOFTWARE)
		{			
			continue;	// Don't select the Basic Render Driver adapter.
		}

		if (SUCCEEDED(D3D12CreateDevice(d3d.adapter, D3D_FEATURE_LEVEL_12_1, _uuidof(ID3D12Device5), (void**)&d3d.device)))
		{
			// Check if the device supports ray tracing.
			D3D12_FEATURE_DATA_D3D12_OPTIONS5 features = {};
			HRESULT hr = d3d.device->CheckFeatureSupport(D3D12_FEATURE_D3D12_OPTIONS5, &features, sizeof(features));
			if (FAILED(hr) || features.RaytracingTier < D3D12_RAYTRACING_TIER_1_0)
			{
				SAFE_RELEASE(d3d.device);
				d3d.device = nullptr;
				continue;
			}

#if NAME_D3D_RESOURCES
			d3d.device->SetName(L"DXR Enabled Device");
			printf("Running on DXGI Adapter %S\n", adapterDesc.Description);
#endif
			break;
		}

		if (d3d.device == nullptr)
		{
			// Didn't find a device that supports ray tracing.
			Utils::Validate(E_FAIL, L"Error: failed to create ray tracing device!");
		}
	}
}

/**
* Create the command queue.
*/
void Create_Command_Queue(D3D12Global &d3d) 
{
	D3D12_COMMAND_QUEUE_DESC desc = {};
	desc.Flags = D3D12_COMMAND_QUEUE_FLAG_NONE;
	desc.Type = D3D12_COMMAND_LIST_TYPE_DIRECT;

	HRESULT hr = d3d.device->CreateCommandQueue(&desc, IID_PPV_ARGS(&d3d.cmdQueue));
	Utils::Validate(hr, L"Error: failed to create command queue!");
#if NAME_D3D_RESOURCES
	d3d.cmdQueue->SetName(L"D3D12 Command Queue");
#endif
}

/**
* Create the command allocator for each frame.
*/
void Create_Command_Allocator(D3D12Global &d3d) 
{
	for (UINT n = 0; n < 2; n++)
	{
		HRESULT hr = d3d.device->CreateCommandAllocator(D3D12_COMMAND_LIST_TYPE_DIRECT, IID_PPV_ARGS(&d3d.cmdAlloc[n]));
		Utils::Validate(hr, L"Error: failed to create the command allocator!");
#if NAME_D3D_RESOURCES
		if(n == 0) d3d.cmdAlloc[n]->SetName(L"D3D12 Command Allocator 0");
		else d3d.cmdAlloc[n]->SetName(L"D3D12 Command Allocator 1");
#endif
	}
}

/**
* Create the command list.
*/
void Create_CommandList(D3D12Global &d3d) 
{
	HRESULT hr = d3d.device->CreateCommandList(0, D3D12_COMMAND_LIST_TYPE_DIRECT, d3d.cmdAlloc[d3d.frameIndex], nullptr, IID_PPV_ARGS(&d3d.cmdList));
	hr = d3d.cmdList->Close();
	Utils::Validate(hr, L"Error: failed to create the command list!");
#if NAME_D3D_RESOURCES
	d3d.cmdList->SetName(L"D3D12 Command List");
#endif
}

/**
* Create a fence.
*/
void Create_Fence(D3D12Global &d3d) 
{
	HRESULT hr = d3d.device->CreateFence(0, D3D12_FENCE_FLAG_NONE, IID_PPV_ARGS(&d3d.fence));
	Utils::Validate(hr, L"Error: failed to create fence!");
#if NAME_D3D_RESOURCES
	d3d.fence->SetName(L"D3D12 Fence");
#endif

	d3d.fenceValues[d3d.frameIndex]++;

	// Create an event handle to use for frame synchronization
	d3d.fenceEvent = CreateEventEx(nullptr, FALSE, FALSE, EVENT_ALL_ACCESS);
	if (d3d.fenceEvent == nullptr) 
	{
		hr = HRESULT_FROM_WIN32(GetLastError());
		Utils::Validate(hr, L"Error: failed to create fence event!");
	}
}

/**
* Create the swap chain.
*/
void Create_SwapChain(D3D12Global &d3d, HWND &window) 
{
	// Describe the swap chain
	DXGI_SWAP_CHAIN_DESC1 desc = {};
	desc.BufferCount = 2;
	desc.Width = d3d.width;
	desc.Height = d3d.height;
	desc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
	desc.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
	desc.SwapEffect = DXGI_SWAP_EFFECT_FLIP_DISCARD;
	desc.SampleDesc.Count = 1;

	// Create the swap chain
	IDXGISwapChain1* swapChain;
	HRESULT hr = d3d.factory->CreateSwapChainForHwnd(d3d.cmdQueue, window, &desc, nullptr, nullptr, &swapChain);
	Utils::Validate(hr, L"Error: failed to create swap chain!");

	// Associate the swap chain with a window
	hr = d3d.factory->MakeWindowAssociation(window, DXGI_MWA_NO_ALT_ENTER);
	Utils::Validate(hr, L"Error: failed to make window association!");

	// Get the swap chain interface
	hr = swapChain->QueryInterface(__uuidof(IDXGISwapChain3), reinterpret_cast<void**>(&d3d.swapChain));
	Utils::Validate(hr, L"Error: failed to cast swap chain!");

	SAFE_RELEASE(swapChain);
	d3d.frameIndex = d3d.swapChain->GetCurrentBackBufferIndex();
}

/**
* Create a root signature.
*/
ID3D12RootSignature* Create_Root_Signature(D3D12Global &d3d, const D3D12_ROOT_SIGNATURE_DESC &desc)
{
	ID3DBlob* sig;
	ID3DBlob* error;
	HRESULT hr = D3D12SerializeRootSignature(&desc, D3D_ROOT_SIGNATURE_VERSION_1, &sig, &error);
	Utils::Validate(hr, L"Error: failed to serialize root signature!");

	ID3D12RootSignature* pRootSig;
	hr = d3d.device->CreateRootSignature(0, sig->GetBufferPointer(), sig->GetBufferSize(), IID_PPV_ARGS(&pRootSig));
	Utils::Validate(hr, L"Error: failed to create root signature!");

	SAFE_RELEASE(sig);
	SAFE_RELEASE(error);
	return pRootSig;
}

/**
* Reset the command list.
*/
void Reset_CommandList(D3D12Global &d3d) 
{
	// Reset the command allocator for the current frame
	HRESULT hr = d3d.cmdAlloc[d3d.frameIndex]->Reset();
	Utils::Validate(hr, L"Error: failed to reset command allocator!");

	// Reset the command list for the current frame
	hr = d3d.cmdList->Reset(d3d.cmdAlloc[d3d.frameIndex], nullptr);
	Utils::Validate(hr, L"Error: failed to reset command list!");
}

/*
* Submit the command list.
*/
void Submit_CmdList(D3D12Global &d3d) 
{
	d3d.cmdList->Close();

	ID3D12CommandList* pGraphicsList = { d3d.cmdList };
	d3d.cmdQueue->ExecuteCommandLists(1, &pGraphicsList);
	d3d.fenceValues[d3d.frameIndex]++;
	d3d.cmdQueue->Signal(d3d.fence, d3d.fenceValues[d3d.frameIndex]);
}

/**
 * Swap the buffers.
 */
void Present(D3D12Global &d3d) 
{
	HRESULT hr = d3d.swapChain->Present(d3d.vsync, 0);
	if (FAILED(hr))
	{
		hr = d3d.device->GetDeviceRemovedReason();
		Utils::Validate(hr, L"Error: failed to present!");
	}
}

/*
* Wait for pending GPU work to complete.
*/
void WaitForGPU(D3D12Global &d3d) 
{
	// Schedule a signal command in the queue
	HRESULT hr = d3d.cmdQueue->Signal(d3d.fence, d3d.fenceValues[d3d.frameIndex]);
	Utils::Validate(hr, L"Error: failed to signal fence!");

	// Wait until the fence has been processed
	hr = d3d.fence->SetEventOnCompletion(d3d.fenceValues[d3d.frameIndex], d3d.fenceEvent);
	Utils::Validate(hr, L"Error: failed to set fence event!");

	WaitForSingleObjectEx(d3d.fenceEvent, INFINITE, FALSE);

	// Increment the fence value for the current frame
	d3d.fenceValues[d3d.frameIndex]++;
}

/**
* Prepare to render the next frame.
*/
void MoveToNextFrame(D3D12Global &d3d) 
{
	// Schedule a Signal command in the queue
	const UINT64 currentFenceValue = d3d.fenceValues[d3d.frameIndex];
	HRESULT hr = d3d.cmdQueue->Signal(d3d.fence, currentFenceValue);
	Utils::Validate(hr, L"Error: failed to signal command queue!");

	// Update the frame index
	d3d.frameIndex = d3d.swapChain->GetCurrentBackBufferIndex();

	// If the next frame is not ready to be rendered yet, wait until it is
	if (d3d.fence->GetCompletedValue() < d3d.fenceValues[d3d.frameIndex])
	{
		hr = d3d.fence->SetEventOnCompletion(d3d.fenceValues[d3d.frameIndex], d3d.fenceEvent);
		Utils::Validate(hr, L"Error: failed to set fence value!");

		WaitForSingleObjectEx(d3d.fenceEvent, INFINITE, FALSE);
	}

	// Set the fence value for the next frame
	d3d.fenceValues[d3d.frameIndex] = currentFenceValue + 1;
}

/**
 * Release D3D12 resources.
 */
void Destroy(D3D12Global &d3d)
{
	SAFE_RELEASE(d3d.fence);
	SAFE_RELEASE(d3d.backBuffer[1]);
	SAFE_RELEASE(d3d.backBuffer[0]);
	SAFE_RELEASE(d3d.swapChain);
	SAFE_RELEASE(d3d.cmdAlloc[0]);
	SAFE_RELEASE(d3d.cmdAlloc[1]);
	SAFE_RELEASE(d3d.cmdQueue);
	SAFE_RELEASE(d3d.cmdList);
	SAFE_RELEASE(d3d.device);
	SAFE_RELEASE(d3d.adapter);
	SAFE_RELEASE(d3d.factory);
}

}

//--------------------------------------------------------------------------------------
// DXR Functions
//--------------------------------------------------------------------------------------

namespace DXR
{

/**
* Create the bottom level acceleration structure.
*/
void Create_Bottom_Level_AS(D3D12Global &d3d, DXRGlobal &dxr, D3D12Resources &resources, Model &model) 
{
	dxr.bottomLevels.resize(model.meshes.size());
    for (size_t meshIndex = 0; meshIndex < model.meshes.size(); ++meshIndex)
    {
    const auto& mesh = model.meshes[meshIndex];
    auto& blas = dxr.bottomLevels[meshIndex];
    // Describe the geometry that goes in the bottom acceleration structure(s)
	D3D12_RAYTRACING_GEOMETRY_DESC geometryDesc = {};
	geometryDesc.Type = D3D12_RAYTRACING_GEOMETRY_TYPE_TRIANGLES;
	geometryDesc.Triangles.VertexBuffer.StartAddress = resources.vertexBuffer->GetGPUVirtualAddress() + uint64_t(mesh.vertexOffset) * sizeof(Vertex);
	geometryDesc.Triangles.VertexBuffer.StrideInBytes = resources.vertexBufferView.StrideInBytes;
	geometryDesc.Triangles.VertexCount = mesh.vertexCount;
	geometryDesc.Triangles.VertexFormat = DXGI_FORMAT_R32G32B32_FLOAT;
	geometryDesc.Triangles.IndexBuffer = resources.indexBuffer->GetGPUVirtualAddress() + uint64_t(mesh.indexOffset) * sizeof(uint32_t);
	geometryDesc.Triangles.IndexFormat = resources.indexBufferView.Format;
	geometryDesc.Triangles.IndexCount = mesh.indexCount;
	geometryDesc.Triangles.Transform3x4 = 0;
	bool alphaTest = false;
    for (uint32_t t = 0; t < mesh.indexCount / 3; ++t)
        alphaTest |= model.materials[model.triangleMaterials[mesh.triangleOffset + t]].parameters.y > 0;
    geometryDesc.Flags = alphaTest ? D3D12_RAYTRACING_GEOMETRY_FLAG_NONE : D3D12_RAYTRACING_GEOMETRY_FLAG_OPAQUE;
	
	D3D12_RAYTRACING_ACCELERATION_STRUCTURE_BUILD_FLAGS buildFlags = D3D12_RAYTRACING_ACCELERATION_STRUCTURE_BUILD_FLAG_PREFER_FAST_TRACE;

	// Get the size requirements for the BLAS buffers
	D3D12_BUILD_RAYTRACING_ACCELERATION_STRUCTURE_INPUTS ASInputs = {};
	ASInputs.Type = D3D12_RAYTRACING_ACCELERATION_STRUCTURE_TYPE_BOTTOM_LEVEL;
	ASInputs.DescsLayout = D3D12_ELEMENTS_LAYOUT_ARRAY;	
	ASInputs.pGeometryDescs = &geometryDesc;
	ASInputs.NumDescs = 1;
	ASInputs.Flags = buildFlags;

	D3D12_RAYTRACING_ACCELERATION_STRUCTURE_PREBUILD_INFO ASPreBuildInfo = {};
	d3d.device->GetRaytracingAccelerationStructurePrebuildInfo(&ASInputs, &ASPreBuildInfo);

	ASPreBuildInfo.ScratchDataSizeInBytes = ALIGN(D3D12_RAYTRACING_ACCELERATION_STRUCTURE_BYTE_ALIGNMENT, ASPreBuildInfo.ScratchDataSizeInBytes);
	ASPreBuildInfo.ResultDataMaxSizeInBytes = ALIGN(D3D12_RAYTRACING_ACCELERATION_STRUCTURE_BYTE_ALIGNMENT, ASPreBuildInfo.ResultDataMaxSizeInBytes);

	// Create the BLAS scratch buffer
	D3D12BufferCreateInfo bufferInfo(ASPreBuildInfo.ScratchDataSizeInBytes, D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS, D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
	bufferInfo.alignment = max(D3D12_RAYTRACING_ACCELERATION_STRUCTURE_BYTE_ALIGNMENT, D3D12_DEFAULT_RESOURCE_PLACEMENT_ALIGNMENT);
	D3DResources::Create_Buffer(d3d, bufferInfo, &blas.pScratch);
#if NAME_D3D_RESOURCES
	blas.pScratch->SetName(L"DXR BLAS Scratch");
#endif

	// Create the BLAS buffer
	bufferInfo.size = ASPreBuildInfo.ResultDataMaxSizeInBytes;
	bufferInfo.state = D3D12_RESOURCE_STATE_RAYTRACING_ACCELERATION_STRUCTURE;
	D3DResources::Create_Buffer(d3d, bufferInfo, &blas.pResult);
#if NAME_D3D_RESOURCES
	blas.pResult->SetName(L"DXR BLAS");
#endif

	// Describe and build the bottom level acceleration structure
	D3D12_BUILD_RAYTRACING_ACCELERATION_STRUCTURE_DESC buildDesc = {};
	buildDesc.Inputs = ASInputs;	
	buildDesc.ScratchAccelerationStructureData = blas.pScratch->GetGPUVirtualAddress();
	buildDesc.DestAccelerationStructureData = blas.pResult->GetGPUVirtualAddress();

	d3d.cmdList->BuildRaytracingAccelerationStructure(&buildDesc, 0, nullptr);

	// Wait for the BLAS build to complete
	D3D12_RESOURCE_BARRIER uavBarrier;
	uavBarrier.Type = D3D12_RESOURCE_BARRIER_TYPE_UAV;
	uavBarrier.UAV.pResource = blas.pResult;
	uavBarrier.Flags = D3D12_RESOURCE_BARRIER_FLAG_NONE;
	d3d.cmdList->ResourceBarrier(1, &uavBarrier);
    }
}

/**
* Create the top level acceleration structure and its associated buffers.
*/
void Create_Top_Level_AS(D3D12Global &d3d, DXRGlobal &dxr, D3D12Resources &resources) 
{
    std::vector<D3D12_RAYTRACING_INSTANCE_DESC> descriptors;
    for (size_t i = 0; i < dxr.instances.size(); ++i)
    {
        const auto& source = dxr.instances[i];
        D3D12_RAYTRACING_INSTANCE_DESC instance = {};
        memcpy(instance.Transform, source.transform, sizeof(instance.Transform));
        instance.InstanceID = static_cast<UINT>(i);
        instance.InstanceMask = 0xFF;
        instance.InstanceContributionToHitGroupIndex = 0;
        instance.AccelerationStructure = dxr.bottomLevels[source.meshIndex].pResult->GetGPUVirtualAddress();
        descriptors.push_back(instance);
    }
    D3D12BufferCreateInfo info(descriptors.size() * sizeof(D3D12_RAYTRACING_INSTANCE_DESC),
        D3D12_HEAP_TYPE_UPLOAD, D3D12_RESOURCE_STATE_GENERIC_READ);
    D3DResources::Create_Buffer(d3d, info, &dxr.TLAS.pInstanceDesc);
    void* mapped = nullptr;
    Utils::Validate(dxr.TLAS.pInstanceDesc->Map(0, nullptr, &mapped), L"Map instances failed");
    memcpy(mapped, descriptors.data(), info.size); dxr.TLAS.pInstanceDesc->Unmap(0, nullptr);

	// Get the size requirements for the TLAS buffers
	D3D12_BUILD_RAYTRACING_ACCELERATION_STRUCTURE_INPUTS ASInputs = {};
	ASInputs.Type = D3D12_RAYTRACING_ACCELERATION_STRUCTURE_TYPE_TOP_LEVEL;
	ASInputs.DescsLayout = D3D12_ELEMENTS_LAYOUT_ARRAY;
	ASInputs.InstanceDescs = dxr.TLAS.pInstanceDesc->GetGPUVirtualAddress();
	ASInputs.NumDescs = static_cast<UINT>(descriptors.size());
	ASInputs.Flags = D3D12_RAYTRACING_ACCELERATION_STRUCTURE_BUILD_FLAG_PREFER_FAST_TRACE;

	D3D12_RAYTRACING_ACCELERATION_STRUCTURE_PREBUILD_INFO ASPreBuildInfo = {};
	d3d.device->GetRaytracingAccelerationStructurePrebuildInfo(&ASInputs, &ASPreBuildInfo);

	ASPreBuildInfo.ResultDataMaxSizeInBytes = ALIGN(D3D12_RAYTRACING_ACCELERATION_STRUCTURE_BYTE_ALIGNMENT, ASPreBuildInfo.ResultDataMaxSizeInBytes);
	ASPreBuildInfo.ScratchDataSizeInBytes = ALIGN(D3D12_RAYTRACING_ACCELERATION_STRUCTURE_BYTE_ALIGNMENT, ASPreBuildInfo.ScratchDataSizeInBytes);

	// Set TLAS size
	dxr.tlasSize = ASPreBuildInfo.ResultDataMaxSizeInBytes;

	// Create TLAS scratch buffer
	D3D12BufferCreateInfo bufferInfo(ASPreBuildInfo.ScratchDataSizeInBytes, D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS, D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
	bufferInfo.alignment = max(D3D12_RAYTRACING_ACCELERATION_STRUCTURE_BYTE_ALIGNMENT, D3D12_DEFAULT_RESOURCE_PLACEMENT_ALIGNMENT);
	D3DResources::Create_Buffer(d3d, bufferInfo, &dxr.TLAS.pScratch);
#if NAME_D3D_RESOURCES
	dxr.TLAS.pScratch->SetName(L"DXR TLAS Scratch");
#endif

	// Create the TLAS buffer
	bufferInfo.size = ASPreBuildInfo.ResultDataMaxSizeInBytes;
	bufferInfo.state = D3D12_RESOURCE_STATE_RAYTRACING_ACCELERATION_STRUCTURE;
	D3DResources::Create_Buffer(d3d, bufferInfo, &dxr.TLAS.pResult);
#if NAME_D3D_RESOURCES
	dxr.TLAS.pResult->SetName(L"DXR TLAS");
#endif

	// Describe and build the TLAS
	D3D12_BUILD_RAYTRACING_ACCELERATION_STRUCTURE_DESC buildDesc = {};
	buildDesc.Inputs = ASInputs;
	buildDesc.ScratchAccelerationStructureData = dxr.TLAS.pScratch->GetGPUVirtualAddress();
	buildDesc.DestAccelerationStructureData = dxr.TLAS.pResult->GetGPUVirtualAddress();

	d3d.cmdList->BuildRaytracingAccelerationStructure(&buildDesc, 0, nullptr);

	// Wait for the TLAS build to complete
	D3D12_RESOURCE_BARRIER uavBarrier;
	uavBarrier.Type = D3D12_RESOURCE_BARRIER_TYPE_UAV;
	uavBarrier.UAV.pResource = dxr.TLAS.pResult;
	uavBarrier.Flags = D3D12_RESOURCE_BARRIER_FLAG_NONE;
	d3d.cmdList->ResourceBarrier(1, &uavBarrier);
}

/**
* Load and create the DXR Ray Generation program and root signature.
*/
void Create_RayGen_Program(D3D12Global &d3d, DXRGlobal &dxr, D3D12ShaderCompilerInfo &shaderCompiler)
{
	// Load and compile the ray generation shader
	dxr.rgs = RtProgram(D3D12ShaderInfo(L"shaders\\RayGen.hlsl", L"", L"lib_6_3"));
	D3DShaders::Compile_Shader(shaderCompiler, dxr.rgs);

	// Describe the ray generation root signature
	D3D12_DESCRIPTOR_RANGE ranges[3];

	ranges[0].BaseShaderRegister = 0;
	ranges[0].NumDescriptors = 5;
	ranges[0].RegisterSpace = 0;
	ranges[0].RangeType = D3D12_DESCRIPTOR_RANGE_TYPE_CBV;
	ranges[0].OffsetInDescriptorsFromTableStart = 0;

	ranges[1].BaseShaderRegister = 0;
	ranges[1].NumDescriptors = 3;
	ranges[1].RegisterSpace = 0;
	ranges[1].RangeType = D3D12_DESCRIPTOR_RANGE_TYPE_UAV;
	ranges[1].OffsetInDescriptorsFromTableStart = 5;

	ranges[2].BaseShaderRegister = 0;
	ranges[2].NumDescriptors = 11;
	ranges[2].RegisterSpace = 0;
	ranges[2].RangeType = D3D12_DESCRIPTOR_RANGE_TYPE_SRV;
	ranges[2].OffsetInDescriptorsFromTableStart = 8;

	D3D12_ROOT_PARAMETER param0 = {};
	param0.ParameterType = D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE;
	param0.ShaderVisibility = D3D12_SHADER_VISIBILITY_ALL;
	param0.DescriptorTable.NumDescriptorRanges = _countof(ranges);
	param0.DescriptorTable.pDescriptorRanges = ranges;

	D3D12_ROOT_PARAMETER rootParams[1] = { param0 };

	D3D12_ROOT_SIGNATURE_DESC rootDesc = {};
	rootDesc.NumParameters = _countof(rootParams);
	rootDesc.pParameters = rootParams;
	rootDesc.Flags = D3D12_ROOT_SIGNATURE_FLAG_LOCAL_ROOT_SIGNATURE;

	D3D12_STATIC_SAMPLER_DESC samplers[3] = {};
    for (UINT i = 0; i < _countof(samplers); ++i)
    {
        samplers[i].Filter = D3D12_FILTER_MIN_MAG_MIP_LINEAR;
        samplers[i].AddressU = samplers[i].AddressW = D3D12_TEXTURE_ADDRESS_MODE_WRAP;
        samplers[i].AddressV = i == 0 ? D3D12_TEXTURE_ADDRESS_MODE_WRAP : D3D12_TEXTURE_ADDRESS_MODE_CLAMP;
        if (i == 2) samplers[i].AddressU = samplers[i].AddressW = D3D12_TEXTURE_ADDRESS_MODE_CLAMP;
        samplers[i].ShaderRegister = i; samplers[i].ShaderVisibility = D3D12_SHADER_VISIBILITY_ALL;
        samplers[i].ComparisonFunc = D3D12_COMPARISON_FUNC_ALWAYS;
        samplers[i].MaxLOD = D3D12_FLOAT32_MAX;
    }
    rootDesc.NumStaticSamplers = _countof(samplers); rootDesc.pStaticSamplers = samplers;
    // Create the root signature
    dxr.rgs.pRootSignature = D3D12::Create_Root_Signature(d3d, rootDesc);
#if NAME_D3D_RESOURCES
	dxr.rgs.pRootSignature->SetName(L"DXR RGS Root Signature");
#endif
}

/**
* Load and create the DXR Miss program and root signature.
*/
void Create_Miss_Program(D3D12Global &d3d, DXRGlobal &dxr, D3D12ShaderCompilerInfo &shaderCompiler)
{
	// Load and compile the miss shader
	dxr.miss = RtProgram(D3D12ShaderInfo(L"shaders\\Miss.hlsl", L"", L"lib_6_3"));
	D3DShaders::Compile_Shader(shaderCompiler, dxr.miss);
}

/**
* Load and create the DXR Closest Hit program and root signature.
*/
void Create_Closest_Hit_Program(D3D12Global &d3d, DXRGlobal &dxr, D3D12ShaderCompilerInfo &shaderCompiler)
{
	// Load and compile the Closest Hit shader
	dxr.hit = HitProgram(L"Hit");
	dxr.hit.chs = RtProgram(D3D12ShaderInfo(L"shaders\\ClosestHit.hlsl", L"", L"lib_6_3"));
	D3DShaders::Compile_Shader(shaderCompiler, dxr.hit.chs);
}

/**
* Create the DXR pipeline state object.
*/
void Create_Pipeline_State_Object(D3D12Global &d3d, DXRGlobal &dxr)
{
	// Need 10 subobjects:
	// 1 for RGS program
	// 1 for Miss program
	// 1 for CHS program
	// 1 for Hit Group
	// 2 for RayGen Root Signature (root-signature and association)
	// 2 for Shader Config (config and association)
	// 1 for Global Root Signature
	// 1 for Pipeline Config	
	UINT index = 0;
	vector<D3D12_STATE_SUBOBJECT> subobjects;
	subobjects.resize(11);
	
	// Add state subobject for the RGS
	D3D12_EXPORT_DESC rgsExportDesc = {};
	rgsExportDesc.Name = L"RayGen_12";
	rgsExportDesc.ExportToRename = L"RayGen";
	rgsExportDesc.Flags = D3D12_EXPORT_FLAG_NONE;

	D3D12_DXIL_LIBRARY_DESC	rgsLibDesc = {};
	rgsLibDesc.DXILLibrary.BytecodeLength = dxr.rgs.blob->GetBufferSize();
	rgsLibDesc.DXILLibrary.pShaderBytecode = dxr.rgs.blob->GetBufferPointer();
	rgsLibDesc.NumExports = 1;
	rgsLibDesc.pExports = &rgsExportDesc;

	D3D12_STATE_SUBOBJECT rgs = {};
	rgs.Type = D3D12_STATE_SUBOBJECT_TYPE_DXIL_LIBRARY;
	rgs.pDesc = &rgsLibDesc;

	subobjects[index++] = rgs;

	// Add state subobject for the Miss shader
	D3D12_EXPORT_DESC msExportDesc[2] = {};
	msExportDesc[0].Name = L"Miss_5";
	msExportDesc[0].ExportToRename = L"Miss";
	msExportDesc[1].Name = L"ShadowMiss";
	msExportDesc[1].ExportToRename = L"ShadowMiss";

	D3D12_DXIL_LIBRARY_DESC	msLibDesc = {};
	msLibDesc.DXILLibrary.BytecodeLength = dxr.miss.blob->GetBufferSize();
	msLibDesc.DXILLibrary.pShaderBytecode = dxr.miss.blob->GetBufferPointer();
	msLibDesc.NumExports = _countof(msExportDesc);
	msLibDesc.pExports = msExportDesc;

	D3D12_STATE_SUBOBJECT ms = {};
	ms.Type = D3D12_STATE_SUBOBJECT_TYPE_DXIL_LIBRARY;
	ms.pDesc = &msLibDesc;

	subobjects[index++] = ms;

	// Add state subobject for the Closest Hit shader
	D3D12_EXPORT_DESC chsExportDesc[3] = {};
	chsExportDesc[0].Name = L"ClosestHit_76";
    chsExportDesc[1].Name = L"AlphaTest"; chsExportDesc[2].Name = L"ShadowAlphaTest";
	chsExportDesc[0].ExportToRename = L"ClosestHit";
	

	D3D12_DXIL_LIBRARY_DESC	chsLibDesc = {};
	chsLibDesc.DXILLibrary.BytecodeLength = dxr.hit.chs.blob->GetBufferSize();
	chsLibDesc.DXILLibrary.pShaderBytecode = dxr.hit.chs.blob->GetBufferPointer();
	chsLibDesc.NumExports = 3;
	chsLibDesc.pExports = chsExportDesc;

	D3D12_STATE_SUBOBJECT chs = {};
	chs.Type = D3D12_STATE_SUBOBJECT_TYPE_DXIL_LIBRARY;
	chs.pDesc = &chsLibDesc;

	subobjects[index++] = chs;

	// Add a state subobject for the hit group
	D3D12_HIT_GROUP_DESC hitGroupDesc = {};
	hitGroupDesc.ClosestHitShaderImport = L"ClosestHit_76";
	hitGroupDesc.HitGroupExport = L"HitGroup";
    hitGroupDesc.AnyHitShaderImport = L"AlphaTest";

	D3D12_STATE_SUBOBJECT hitGroup = {};
	hitGroup.Type = D3D12_STATE_SUBOBJECT_TYPE_HIT_GROUP;
	hitGroup.pDesc = &hitGroupDesc;

	subobjects[index++] = hitGroup;
    D3D12_HIT_GROUP_DESC shadowGroup = {};
    shadowGroup.HitGroupExport = L"ShadowHitGroup";
    shadowGroup.AnyHitShaderImport = L"ShadowAlphaTest";
    subobjects[index].Type = D3D12_STATE_SUBOBJECT_TYPE_HIT_GROUP;
    subobjects[index++].pDesc = &shadowGroup;

	// Add a state subobject for the shader payload configuration
	D3D12_RAYTRACING_SHADER_CONFIG shaderDesc = {};
	shaderDesc.MaxPayloadSizeInBytes = 3 * sizeof(XMFLOAT4);	// Albedo/HitT + Emission/light ID + Normal/material ID
	shaderDesc.MaxAttributeSizeInBytes = D3D12_RAYTRACING_MAX_ATTRIBUTE_SIZE_IN_BYTES;

	D3D12_STATE_SUBOBJECT shaderConfigObject = {};
	shaderConfigObject.Type = D3D12_STATE_SUBOBJECT_TYPE_RAYTRACING_SHADER_CONFIG;
	shaderConfigObject.pDesc = &shaderDesc;

	subobjects[index++] = shaderConfigObject;

	// Create a list of the shader export names that use the payload
	const WCHAR* shaderExports[] = { L"RayGen_12", L"Miss_5", L"ShadowMiss", L"HitGroup", L"ShadowHitGroup" };

	// Add a state subobject for the association between shaders and the payload
	D3D12_SUBOBJECT_TO_EXPORTS_ASSOCIATION shaderPayloadAssociation = {};
	shaderPayloadAssociation.NumExports = _countof(shaderExports);
	shaderPayloadAssociation.pExports = shaderExports;
	shaderPayloadAssociation.pSubobjectToAssociate = &subobjects[(index - 1)];

	D3D12_STATE_SUBOBJECT shaderPayloadAssociationObject = {};
	shaderPayloadAssociationObject.Type = D3D12_STATE_SUBOBJECT_TYPE_SUBOBJECT_TO_EXPORTS_ASSOCIATION;
	shaderPayloadAssociationObject.pDesc = &shaderPayloadAssociation;

	subobjects[index++] = shaderPayloadAssociationObject;

	// Add a state subobject for the shared root signature 
	D3D12_STATE_SUBOBJECT rayGenRootSigObject = {};
	rayGenRootSigObject.Type = D3D12_STATE_SUBOBJECT_TYPE_LOCAL_ROOT_SIGNATURE;
	rayGenRootSigObject.pDesc = &dxr.rgs.pRootSignature;

	subobjects[index++] = rayGenRootSigObject;

	// Create a list of the shader export names that use the root signature
	const WCHAR* rootSigExports[] = { L"RayGen_12", L"HitGroup", L"ShadowHitGroup", L"Miss_5", L"ShadowMiss" };

	// Add a state subobject for the association between the RayGen shader and the local root signature
	D3D12_SUBOBJECT_TO_EXPORTS_ASSOCIATION rayGenShaderRootSigAssociation = {};
	rayGenShaderRootSigAssociation.NumExports = _countof(rootSigExports);
	rayGenShaderRootSigAssociation.pExports = rootSigExports;
	rayGenShaderRootSigAssociation.pSubobjectToAssociate = &subobjects[(index - 1)];

	D3D12_STATE_SUBOBJECT rayGenShaderRootSigAssociationObject = {};
	rayGenShaderRootSigAssociationObject.Type = D3D12_STATE_SUBOBJECT_TYPE_SUBOBJECT_TO_EXPORTS_ASSOCIATION;
	rayGenShaderRootSigAssociationObject.pDesc = &rayGenShaderRootSigAssociation;

	subobjects[index++] = rayGenShaderRootSigAssociationObject;

	D3D12_STATE_SUBOBJECT globalRootSig;
	globalRootSig.Type = D3D12_STATE_SUBOBJECT_TYPE_GLOBAL_ROOT_SIGNATURE;
	globalRootSig.pDesc = &dxr.miss.pRootSignature;

	subobjects[index++] = globalRootSig;

	// Add a state subobject for the ray tracing pipeline config
	D3D12_RAYTRACING_PIPELINE_CONFIG pipelineConfig = {};
	pipelineConfig.MaxTraceRecursionDepth = 1;

	D3D12_STATE_SUBOBJECT pipelineConfigObject = {};
	pipelineConfigObject.Type = D3D12_STATE_SUBOBJECT_TYPE_RAYTRACING_PIPELINE_CONFIG;
	pipelineConfigObject.pDesc = &pipelineConfig;

	subobjects[index++] = pipelineConfigObject;

	// Describe the Ray Tracing Pipeline State Object
	D3D12_STATE_OBJECT_DESC pipelineDesc = {};
	pipelineDesc.Type = D3D12_STATE_OBJECT_TYPE_RAYTRACING_PIPELINE;
	pipelineDesc.NumSubobjects = static_cast<UINT>(subobjects.size());
	pipelineDesc.pSubobjects = subobjects.data();

	// Create the RT Pipeline State Object (RTPSO)
	HRESULT hr = d3d.device->CreateStateObject(&pipelineDesc, IID_PPV_ARGS(&dxr.rtpso));
	Utils::Validate(hr, L"Error: failed to create state object!");
#if NAME_D3D_RESOURCES
	dxr.rtpso->SetName(L"DXR Pipeline State Object");
#endif

	// Get the RTPSO properties
	hr = dxr.rtpso->QueryInterface(IID_PPV_ARGS(&dxr.rtpsoInfo));
	Utils::Validate(hr, L"Error: failed to get RTPSO info object!");
}

/**
* Create the DXR shader table.
*/
void Create_Shader_Table(D3D12Global &d3d, DXRGlobal &dxr, D3D12Resources &resources) 
{
	/*
	The Shader Table layout is as follows:
		Entry 0 - Ray Generation shader
		Entry 1 - Miss shader
		Entry 2 - Shadow Miss shader
		Entry 3 - Hit Group
	This project uses one fixed 64-byte stride for all four records.
	The ray generation program requires the largest entry: 
		32 bytes - D3D12_SHADER_IDENTIFIER_SIZE_IN_BYTES 
	  +  8 bytes - a CBV/SRV/UAV descriptor table pointer (64-bits)
	  = 40 bytes ->> aligns to 64 bytes
	The entry size must be aligned up to D3D12_RAYTRACING_SHADER_BINDING_TABLE_RECORD_BYTE_ALIGNMENT
	*/

	uint32_t shaderIdSize = D3D12_SHADER_IDENTIFIER_SIZE_IN_BYTES;
	uint32_t shaderTableSize = 0;

	dxr.shaderTableRecordSize = shaderIdSize;
	dxr.shaderTableRecordSize += 8;							// CBV/SRV/UAV descriptor table
	dxr.shaderTableRecordSize = ALIGN(D3D12_RAYTRACING_SHADER_RECORD_BYTE_ALIGNMENT, dxr.shaderTableRecordSize);

	shaderTableSize = (dxr.shaderTableRecordSize * 5);		// RayGen, radiance Miss, ShadowMiss, HitGroup
	shaderTableSize = ALIGN(D3D12_RAYTRACING_SHADER_TABLE_BYTE_ALIGNMENT, shaderTableSize);

	// Create the shader table buffer
	D3D12BufferCreateInfo bufferInfo(shaderTableSize, D3D12_HEAP_TYPE_UPLOAD, D3D12_RESOURCE_STATE_GENERIC_READ);
	D3DResources::Create_Buffer(d3d, bufferInfo, &dxr.shaderTable);
#if NAME_D3D_RESOURCES
	dxr.shaderTable->SetName(L"DXR Shader Table");
#endif

	// Map the buffer
	uint8_t* pData;
	HRESULT hr = dxr.shaderTable->Map(0, nullptr, (void**)&pData);
	Utils::Validate(hr, L"Error: failed to map shader table!");

	memset(pData, 0, shaderTableSize);

	// Shader Record 0 - Ray Generation program and local root parameter data (descriptor table with constant buffer and IB/VB pointers)
	memcpy(pData, dxr.rtpsoInfo->GetShaderIdentifier(L"RayGen_12"), shaderIdSize);

	// Set the root parameter data. Point to start of descriptor heap.
	*reinterpret_cast<D3D12_GPU_DESCRIPTOR_HANDLE*>(pData + shaderIdSize) = resources.descriptorHeap->GetGPUDescriptorHandleForHeapStart();

	// Shader Record 1 - Miss program (no local root arguments to set)
	pData += dxr.shaderTableRecordSize;
	memcpy(pData, dxr.rtpsoInfo->GetShaderIdentifier(L"Miss_5"), shaderIdSize);

	// MissShaderIndex=1: visibility query Miss.
	pData += dxr.shaderTableRecordSize;
	memcpy(pData, dxr.rtpsoInfo->GetShaderIdentifier(L"ShadowMiss"), shaderIdSize);

	// Shader Record 3 - Closest Hit program and local root parameter data (descriptor table with constant buffer and IB/VB pointers)
	pData += dxr.shaderTableRecordSize;
	memcpy(pData, dxr.rtpsoInfo->GetShaderIdentifier(L"HitGroup"), shaderIdSize);

	// Set the root parameter data. Point to start of descriptor heap.
	*reinterpret_cast<D3D12_GPU_DESCRIPTOR_HANDLE*>(pData + shaderIdSize) = resources.descriptorHeap->GetGPUDescriptorHandleForHeapStart();

	pData += dxr.shaderTableRecordSize;
    memcpy(pData, dxr.rtpsoInfo->GetShaderIdentifier(L"ShadowHitGroup"), shaderIdSize);
    *reinterpret_cast<D3D12_GPU_DESCRIPTOR_HANDLE*>(pData + shaderIdSize) = resources.descriptorHeap->GetGPUDescriptorHandleForHeapStart();
    // Unmap
    dxr.shaderTable->Unmap(0, nullptr);
}

/**
* Create the DXR descriptor heap for CBVs, SRVs, and the output UAV.
* Notice : Namespace 바깓에 동일한 함수가 존재함 (D3DResources)
*/
void Create_Descriptor_Heaps(D3D12Global &d3d, DXRGlobal &dxr, D3D12Resources &resources, const Model &model)
{
	// Descriptor order matches the local root table: b0-b4, u0-u2, t0-t10.
	D3D12_DESCRIPTOR_HEAP_DESC desc = {};
	desc.NumDescriptors = 19;
	desc.Type = D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV;
	desc.Flags = D3D12_DESCRIPTOR_HEAP_FLAG_SHADER_VISIBLE;

	// Create the descriptor heap
	HRESULT hr = d3d.device->CreateDescriptorHeap(&desc, IID_PPV_ARGS(&resources.descriptorHeap));
	Utils::Validate(hr, L"Error: failed to create DXR CBV/SRV/UAV descriptor heap!");

	// Get the descriptor heap handle and increment size
	D3D12_CPU_DESCRIPTOR_HANDLE handle = resources.descriptorHeap->GetCPUDescriptorHandleForHeapStart();
	UINT handleIncrement = d3d.device->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV);
#if NAME_D3D_RESOURCES
	resources.descriptorHeap->SetName(L"DXR Descriptor Heap");
#endif

	// Create the ViewCB CBV
	D3D12_CONSTANT_BUFFER_VIEW_DESC cbvDesc = {};
	cbvDesc.SizeInBytes = ALIGN(D3D12_CONSTANT_BUFFER_DATA_PLACEMENT_ALIGNMENT, sizeof(resources.viewCBData));
	cbvDesc.BufferLocation = resources.viewCB->GetGPUVirtualAddress();

	d3d.device->CreateConstantBufferView(&cbvDesc, handle);

	// b1: per-sample inputs, not the old texture-size constant buffer.
	cbvDesc.SizeInBytes = ALIGN(D3D12_CONSTANT_BUFFER_DATA_PLACEMENT_ALIGNMENT, sizeof(RenderCB));
	cbvDesc.BufferLocation = resources.renderCB->GetGPUVirtualAddress();

	handle.ptr += handleIncrement;
	d3d.device->CreateConstantBufferView(&cbvDesc, handle);

    // b2: fixed rectangular emitter data.
    cbvDesc.SizeInBytes = ALIGN(D3D12_CONSTANT_BUFFER_DATA_PLACEMENT_ALIGNMENT, sizeof(LightCB));
    cbvDesc.BufferLocation = resources.lightCB->GetGPUVirtualAddress();
    handle.ptr += handleIncrement;
    d3d.device->CreateConstantBufferView(&cbvDesc, handle);

	// b3: environment and spotlight parameters.
    cbvDesc.SizeInBytes = ALIGN(D3D12_CONSTANT_BUFFER_DATA_PLACEMENT_ALIGNMENT, sizeof(SceneConstants));
    cbvDesc.BufferLocation = resources.sceneCB->GetGPUVirtualAddress();
    handle.ptr += handleIncrement;
    d3d.device->CreateConstantBufferView(&cbvDesc, handle);
    // b4: bounded medium parameters.
    cbvDesc.SizeInBytes = ALIGN(D3D12_CONSTANT_BUFFER_DATA_PLACEMENT_ALIGNMENT, sizeof(MediumConstants));
    cbvDesc.BufferLocation = resources.mediumCB->GetGPUVirtualAddress();
    handle.ptr += handleIncrement;
    d3d.device->CreateConstantBufferView(&cbvDesc, handle);
    // Create the DXR output buffer UAV
	D3D12_UNORDERED_ACCESS_VIEW_DESC uavDesc = {};
	uavDesc.ViewDimension = D3D12_UAV_DIMENSION_TEXTURE2D;

	handle.ptr += handleIncrement;
	d3d.device->CreateUnorderedAccessView(resources.DXROutput, nullptr, &uavDesc, handle);

	handle.ptr += handleIncrement;
	d3d.device->CreateUnorderedAccessView(resources.accumulation, nullptr, &uavDesc, handle);

	handle.ptr += handleIncrement;
	d3d.device->CreateUnorderedAccessView(resources.accumulationError, nullptr, &uavDesc, handle);

	// Create the DXR Top Level Acceleration Structure SRV
	D3D12_SHADER_RESOURCE_VIEW_DESC srvDesc;
	srvDesc.Format = DXGI_FORMAT_UNKNOWN;
	srvDesc.ViewDimension = D3D12_SRV_DIMENSION_RAYTRACING_ACCELERATION_STRUCTURE;
	srvDesc.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
	srvDesc.RaytracingAccelerationStructure.Location = dxr.TLAS.pResult->GetGPUVirtualAddress();

	handle.ptr += handleIncrement;
	d3d.device->CreateShaderResourceView(nullptr, &srvDesc, handle);

	// Create the index buffer SRV
	D3D12_SHADER_RESOURCE_VIEW_DESC indexSRVDesc;
	indexSRVDesc.ViewDimension = D3D12_SRV_DIMENSION_BUFFER;
	indexSRVDesc.Format = DXGI_FORMAT_R32_TYPELESS;
	indexSRVDesc.Buffer.Flags = D3D12_BUFFER_SRV_FLAG_RAW;
	indexSRVDesc.Buffer.StructureByteStride = 0;
	indexSRVDesc.Buffer.FirstElement = 0;
	indexSRVDesc.Buffer.NumElements = (static_cast<UINT>(model.indices.size()) * sizeof(UINT)) / sizeof(float);
	indexSRVDesc.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;

	handle.ptr += handleIncrement;
	d3d.device->CreateShaderResourceView(resources.indexBuffer, &indexSRVDesc, handle);

	// Create the vertex buffer SRV
	D3D12_SHADER_RESOURCE_VIEW_DESC vertexSRVDesc;
	vertexSRVDesc.ViewDimension = D3D12_SRV_DIMENSION_BUFFER;
	vertexSRVDesc.Format = DXGI_FORMAT_R32_TYPELESS;
	vertexSRVDesc.Buffer.Flags = D3D12_BUFFER_SRV_FLAG_RAW;
	vertexSRVDesc.Buffer.StructureByteStride = 0;
	vertexSRVDesc.Buffer.FirstElement = 0;
	vertexSRVDesc.Buffer.NumElements = (static_cast<UINT>(model.vertices.size()) * sizeof(Vertex)) / sizeof(float);
	vertexSRVDesc.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;

	handle.ptr += handleIncrement;
	d3d.device->CreateShaderResourceView(resources.vertexBuffer, &vertexSRVDesc, handle);

	// AI created.
	// t3: material records. t4: one material index for each triangle.
	D3D12_SHADER_RESOURCE_VIEW_DESC materialDesc = {};
	materialDesc.ViewDimension = D3D12_SRV_DIMENSION_BUFFER;
	materialDesc.Format = DXGI_FORMAT_UNKNOWN;
	materialDesc.Buffer.NumElements = static_cast<UINT>(model.materials.size());
	materialDesc.Buffer.StructureByteStride = sizeof(SurfaceMaterial);
	materialDesc.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
	handle.ptr += handleIncrement;
	d3d.device->CreateShaderResourceView(resources.surfaceMaterials, &materialDesc, handle);

	materialDesc.Buffer.NumElements = static_cast<UINT>(model.triangleMaterials.size());
	materialDesc.Buffer.StructureByteStride = sizeof(uint32_t);
	handle.ptr += handleIncrement;
	d3d.device->CreateShaderResourceView(resources.triangleMaterials, &materialDesc, handle);
    materialDesc.Buffer.NumElements = static_cast<UINT>(model.meshes.size());
    materialDesc.Buffer.StructureByteStride = sizeof(MeshData); handle.ptr += handleIncrement;
    d3d.device->CreateShaderResourceView(resources.meshData, &materialDesc, handle);
    materialDesc.Buffer.NumElements = static_cast<UINT>(model.instances.size());
    materialDesc.Buffer.StructureByteStride = sizeof(InstanceData); handle.ptr += handleIncrement;
    d3d.device->CreateShaderResourceView(resources.instanceData, &materialDesc, handle);
    D3D12_SHADER_RESOURCE_VIEW_DESC image = {};
    image.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
    image.Format = DXGI_FORMAT_R8G8B8A8_UNORM_SRGB;
    image.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE2DARRAY;
    image.Texture2DArray.MipLevels = 1; image.Texture2DArray.ArraySize = model.textureLayers;
    handle.ptr += handleIncrement; d3d.device->CreateShaderResourceView(resources.albedoMaps, &image, handle);
    image = {}; image.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
    image.Format = DXGI_FORMAT_R32G32B32A32_FLOAT; image.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE2D;
    image.Texture2D.MipLevels = 1;
    handle.ptr += handleIncrement; d3d.device->CreateShaderResourceView(resources.environmentMap, &image, handle);
    materialDesc.Buffer.NumElements = static_cast<UINT>(model.environmentCdf.size());
    materialDesc.Buffer.StructureByteStride = sizeof(float); handle.ptr += handleIncrement;
    d3d.device->CreateShaderResourceView(resources.environmentCdf, &materialDesc, handle);
    D3D12_SHADER_RESOURCE_VIEW_DESC density = {};
    density.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
    density.Format = DXGI_FORMAT_R32_FLOAT; density.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE3D;
    density.Texture3D.MipLevels = 1;
    handle.ptr += handleIncrement; d3d.device->CreateShaderResourceView(resources.densityGrid, &density, handle);
}

/**
* Create the DXR output buffer.
*/
void Create_DXR_Output(D3D12Global &d3d, D3D12Resources &resources)
{
	// Describe the DXR output resource (texture)
	// Dimensions and format should match the swapchain
	// Initialize as a copy source, since we will copy this buffer's contents to the swapchain
	D3D12_RESOURCE_DESC desc = {};
	desc.DepthOrArraySize = 1;
	desc.Dimension = D3D12_RESOURCE_DIMENSION_TEXTURE2D;
	desc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
	desc.Flags = D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS;
	desc.Width = d3d.width;
	desc.Height = d3d.height;
	desc.Layout = D3D12_TEXTURE_LAYOUT_UNKNOWN;
	desc.MipLevels = 1;
	desc.SampleDesc.Count = 1;
	desc.SampleDesc.Quality = 0;

	// Create the buffer resource
	HRESULT hr = d3d.device->CreateCommittedResource(&DefaultHeapProperties, D3D12_HEAP_FLAG_NONE, &desc, D3D12_RESOURCE_STATE_COPY_SOURCE, nullptr, IID_PPV_ARGS(&resources.DXROutput));
	Utils::Validate(hr, L"Error: failed to create DXR output buffer!");
	// Float accumulation is independent from the RGBA8 display/back buffer.
	desc.Format = DXGI_FORMAT_R32G32B32A32_FLOAT;
	hr = d3d.device->CreateCommittedResource(&DefaultHeapProperties, D3D12_HEAP_FLAG_NONE, &desc, D3D12_RESOURCE_STATE_UNORDERED_ACCESS, nullptr, IID_PPV_ARGS(&resources.accumulation));
	Utils::Validate(hr, L"Error: failed to create float accumulation!");
	hr = d3d.device->CreateCommittedResource(&DefaultHeapProperties, D3D12_HEAP_FLAG_NONE, &desc, D3D12_RESOURCE_STATE_UNORDERED_ACCESS, nullptr, IID_PPV_ARGS(&resources.accumulationError));
	Utils::Validate(hr, L"Error: failed to create accumulation error texture!");
#if NAME_D3D_RESOURCES
	resources.DXROutput->SetName(L"DXR Output Buffer");
#endif
}

/**
* Builds the frame's DXR command list.
*/
void Build_Command_List(D3D12Global &d3d, DXRGlobal &dxr, D3D12Resources &resources) 
{
	D3D12_RESOURCE_BARRIER OutputBarriers[2] = {};
	D3D12_RESOURCE_BARRIER CounterBarriers[2] = {};
	D3D12_RESOURCE_BARRIER UAVBarriers[3] = {};

	// Transition the back buffer to a copy destination
	OutputBarriers[0].Transition.pResource = d3d.backBuffer[d3d.frameIndex];
	OutputBarriers[0].Transition.StateBefore = D3D12_RESOURCE_STATE_PRESENT;
	OutputBarriers[0].Transition.StateAfter = D3D12_RESOURCE_STATE_COPY_DEST;
	OutputBarriers[0].Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;

	// Transition the DXR output buffer to a copy source
	OutputBarriers[1].Transition.pResource = resources.DXROutput;
	OutputBarriers[1].Transition.StateBefore = D3D12_RESOURCE_STATE_COPY_SOURCE;
	OutputBarriers[1].Transition.StateAfter = D3D12_RESOURCE_STATE_UNORDERED_ACCESS;
	OutputBarriers[1].Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;

	// Wait for the transitions to complete
	d3d.cmdList->ResourceBarrier(2, OutputBarriers);

	// Set the UAV/SRV/CBV and sampler heaps
	D3D12_RESOURCE_BARRIER accumulationBarriers[2] = {};
	accumulationBarriers[0].Type = D3D12_RESOURCE_BARRIER_TYPE_UAV;
	accumulationBarriers[0].UAV.pResource = resources.accumulation;
	accumulationBarriers[1].Type = D3D12_RESOURCE_BARRIER_TYPE_UAV;
	accumulationBarriers[1].UAV.pResource = resources.accumulationError;
	d3d.cmdList->ResourceBarrier(_countof(accumulationBarriers), accumulationBarriers);
	ID3D12DescriptorHeap* ppHeaps[] = { resources.descriptorHeap };
	d3d.cmdList->SetDescriptorHeaps(_countof(ppHeaps), ppHeaps);

	// Dispatch rays
	D3D12_DISPATCH_RAYS_DESC desc = {};
	desc.RayGenerationShaderRecord.StartAddress = dxr.shaderTable->GetGPUVirtualAddress();
	desc.RayGenerationShaderRecord.SizeInBytes = dxr.shaderTableRecordSize;

	desc.MissShaderTable.StartAddress = dxr.shaderTable->GetGPUVirtualAddress() + dxr.shaderTableRecordSize;
	desc.MissShaderTable.SizeInBytes = dxr.shaderTableRecordSize * 2;		// Radiance Miss + ShadowMiss
	desc.MissShaderTable.StrideInBytes = dxr.shaderTableRecordSize;

	desc.HitGroupTable.StartAddress = dxr.shaderTable->GetGPUVirtualAddress() + (dxr.shaderTableRecordSize * 3);
	desc.HitGroupTable.SizeInBytes = dxr.shaderTableRecordSize * 2;			// Only a single Hit program entry
	desc.HitGroupTable.StrideInBytes = dxr.shaderTableRecordSize;

	desc.Width = d3d.width;
	desc.Height = d3d.height;
	desc.Depth = 1;

	d3d.cmdList->SetPipelineState1(dxr.rtpso);
	d3d.cmdList->DispatchRays(&desc);

	// Transition DXR output to a copy source
	OutputBarriers[1].Transition.StateBefore = D3D12_RESOURCE_STATE_UNORDERED_ACCESS;
	OutputBarriers[1].Transition.StateAfter = D3D12_RESOURCE_STATE_COPY_SOURCE;
	
	// Wait for the transitions to complete
	d3d.cmdList->ResourceBarrier(1, &OutputBarriers[1]);

	// Copy the DXR output to the back buffer
	d3d.cmdList->CopyResource(d3d.backBuffer[d3d.frameIndex], resources.DXROutput);

	// Transition back buffer to present
	OutputBarriers[0].Transition.StateBefore = D3D12_RESOURCE_STATE_COPY_DEST;
	OutputBarriers[0].Transition.StateAfter = D3D12_RESOURCE_STATE_PRESENT;
	
	// Wait for the transitions to complete
	d3d.cmdList->ResourceBarrier(1, &OutputBarriers[0]);

	// Submit the command list and wait for the GPU to idle
	// 
	// 문제점 : GPU, CPU 동기화 처리가 따로 되어 있지 않음
	// 해결방안 : 추가적인 카메라 데이터, CBV, Allocator, Fence 값 등이 필요함
	// 의문점 : 성능 개선에 도움이 될지는 미지수 (이 프로젝트에서는 미미하다고 생각됨)
	D3D12::Submit_CmdList(d3d);
	D3D12::WaitForGPU(d3d);
}

/**
 * Release DXR resources.
 */
void Destroy(DXRGlobal &dxr)
{
	SAFE_RELEASE(dxr.TLAS.pScratch);
	SAFE_RELEASE(dxr.TLAS.pResult);
	SAFE_RELEASE(dxr.TLAS.pInstanceDesc);
	for (auto& blas : dxr.bottomLevels) { SAFE_RELEASE(blas.pScratch); SAFE_RELEASE(blas.pResult); }
    SAFE_RELEASE(dxr.BLAS.pScratch);
	SAFE_RELEASE(dxr.BLAS.pResult);
	SAFE_RELEASE(dxr.BLAS.pInstanceDesc);
	SAFE_RELEASE(dxr.shaderTable);
	SAFE_RELEASE(dxr.rgs.blob);
	SAFE_RELEASE(dxr.rgs.pRootSignature);
	SAFE_RELEASE(dxr.miss.blob);
	SAFE_RELEASE(dxr.hit.chs.blob);
	SAFE_RELEASE(dxr.rtpso);
	SAFE_RELEASE(dxr.rtpsoInfo);
}

// Whole AI Created
// 1. GPU가 계산한 색을 CPU로 복사
// 2. 누적한 색의 합을 Sample 수로 나눈다
// 3. 2.를 이미지 파일로 저장한다.
void Save_Accumulation(D3D12Global& d3d, D3D12Resources& resources, const std::string& filename)
{
	D3D12_RESOURCE_DESC textureDesc = resources.accumulation->GetDesc();
	D3D12_PLACED_SUBRESOURCE_FOOTPRINT footprint = {};
	UINT64 bytes = 0;
	d3d.device->GetCopyableFootprints(&textureDesc, 0, 1, 0, &footprint, nullptr, nullptr, &bytes);
	D3D12BufferCreateInfo info(bytes, D3D12_HEAP_TYPE_READBACK, D3D12_RESOURCE_STATE_COPY_DEST);
	ID3D12Resource* readback = nullptr;
	D3DResources::Create_Buffer(d3d, info, &readback);

	D3D12_RESOURCE_BARRIER barrier = {};
	barrier.Transition.pResource = resources.accumulation;
	barrier.Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
	barrier.Transition.StateBefore = D3D12_RESOURCE_STATE_UNORDERED_ACCESS;
	barrier.Transition.StateAfter = D3D12_RESOURCE_STATE_COPY_SOURCE;
	d3d.cmdList->ResourceBarrier(1, &barrier);
	D3D12_TEXTURE_COPY_LOCATION source = {};
	source.pResource = resources.accumulation;
	source.Type = D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX;
	D3D12_TEXTURE_COPY_LOCATION destination = {};
	destination.pResource = readback;
	destination.Type = D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT;
	destination.PlacedFootprint = footprint;
	d3d.cmdList->CopyTextureRegion(&destination, 0, 0, 0, &source, nullptr);
	std::swap(barrier.Transition.StateBefore, barrier.Transition.StateAfter);
	d3d.cmdList->ResourceBarrier(1, &barrier);
	D3D12::Submit_CmdList(d3d);
	D3D12::WaitForGPU(d3d);

	const auto output = std::filesystem::path(filename);
	if (output.has_parent_path()) std::filesystem::create_directories(output.parent_path());
	std::ofstream file(output, std::ios::binary);
	if (!file) throw std::runtime_error("Cannot create float image output");
	file << "PF\n" << d3d.width << " " << d3d.height << "\n-1.0\n";
	void* mapped = nullptr;
	D3D12_RANGE range = { 0, static_cast<SIZE_T>(bytes) };
	HRESULT hr = readback->Map(0, &range, &mapped);
	Utils::Validate(hr, L"Error: failed to map readback!");
	// PFM stores bottom row first. The source sum remains unclamped Linear RGB.
	for (int y = d3d.height - 1; y >= 0; --y)
	{
		const auto row = reinterpret_cast<const float*>(static_cast<const uint8_t*>(mapped)
			+ footprint.Offset + static_cast<size_t>(y) * footprint.Footprint.RowPitch);
		for (int x = 0; x < d3d.width; ++x)
		{
			float rgb[3];
			for (int c = 0; c < 3; ++c) 
				rgb[c] = row[4 * x + c] / resources.sampleCount;
			file.write(reinterpret_cast<const char*>(rgb), sizeof(rgb));
		}
	}
	D3D12_RANGE noWrite = { 0, 0 };
	readback->Unmap(0, &noWrite);
	readback->Release();
	D3D12::Reset_CommandList(d3d);
}

}
