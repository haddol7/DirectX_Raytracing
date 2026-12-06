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

#include "Window.h"
#include "Graphics.h"
#include "Utils.h"
#include "SceneData.h"
#include "MediumData.h"
#include <filesystem>
#include <fstream>

#ifdef _DEBUG
#define _CRTDBG_MAP_ALLOC
#include <stdlib.h>
#include <crtdbg.h>
#endif

/**
 * Your ray tracing application!
 * TODO (10/28) : 디버거 설치 - 현재 에러 찾기가 매우 힘듦
 * TODO : repo에 올리기
 */
class DXRApplication
{
public:
	
	void Init(ConfigInfo& config)
	{
		if (config.medium.empty())
            config.medium = config.scene == "assets/house-refined/scene.arp"
                ? "assets/media/house-cloud-refined.bin" : "assets/media/vacuum.bin";
        renderConfig = config;
		resources.renderCBData.seed = config.seed;
		resources.renderCBData.maxDepth = config.maxDepth;
		const bool veachMis = config.scene == "veach-mis";
		// Create a new window
		HRESULT hr = Window::Create(config.width, config.height, config.instance, window,
			L"Step05 - Volumetric Path Tracing");
		Utils::Validate(hr, L"Error: failed to create window!");

		d3d.width = config.width;
		d3d.height = config.height;
		d3d.vsync = config.vsync;

		// Load a model
		if (veachMis)
			BuildVeachScene(model);
		else
			LoadScenePackage(config.scene, model);
        LoadMedium(config.medium, medium);
        resources.camera = model.camera;
        resources.sceneCBData = model.scene;
        dxr.instances = model.instances;

		// Initialize the shader compiler
		D3DShaders::Init_Shader_Compiler(shaderCompiler);

		// Initialize D3D12
		D3D12::Create_Device(d3d);
		D3D12::Create_Command_Queue(d3d);
		D3D12::Create_Command_Allocator(d3d);
		D3D12::Create_Fence(d3d);
		D3D12::Create_SwapChain(d3d, window);
		D3D12::Create_CommandList(d3d);
		D3D12::Reset_CommandList(d3d);

		// Create common resources
		D3DResources::Create_Descriptor_Heaps(d3d, resources);
		D3DResources::Create_BackBuffer_RTV(d3d, resources);
		D3DResources::Create_Vertex_Buffer(d3d, resources, model);
		D3DResources::Create_Index_Buffer(d3d, resources, model);
		D3DResources::Create_View_CB(d3d, resources);
		D3DResources::Create_Render_CB(d3d, resources);
		D3DResources::Create_Surface_Materials(d3d, resources, model);
		D3DResources::Create_Light_CB(d3d, resources, model);
        CreateSceneResources(d3d, resources, model);
        CreateMediumResources(d3d, resources, medium);
		
		// Create DXR specific resources
		DXR::Create_Bottom_Level_AS(d3d, dxr, resources, model);
		DXR::Create_Top_Level_AS(d3d, dxr, resources);
		DXR::Create_DXR_Output(d3d, resources);
		DXR::Create_Descriptor_Heaps(d3d, dxr, resources, model);
		DXR::Create_RayGen_Program(d3d, dxr, shaderCompiler);
		DXR::Create_Miss_Program(d3d, dxr, shaderCompiler);
		DXR::Create_Closest_Hit_Program(d3d, dxr, shaderCompiler);
		DXR::Create_Pipeline_State_Object(d3d, dxr);
		DXR::Create_Shader_Table(d3d, dxr, resources);

		d3d.cmdList->Close();
		ID3D12CommandList* pGraphicsList = { d3d.cmdList };
		d3d.cmdQueue->ExecuteCommandLists(1, &pGraphicsList);

		D3D12::WaitForGPU(d3d);
		D3D12::Reset_CommandList(d3d);
	}
	
	void Update() 
	{
		D3DResources::Update_View_CB(d3d, resources);
		D3DResources::Update_Render_CB(resources);
	}

	void Render()
	{
		if (resources.sampleCount >= renderConfig.samples)
		{
			// Keep the completed image visible while processing normal window messages.
			Sleep(16);
			return;
		}
		DXR::Build_Command_List(d3d, dxr, resources);
		D3D12::Present(d3d);
		D3D12::MoveToNextFrame(d3d);
		D3D12::Reset_CommandList(d3d);
		++resources.sampleCount;
		if (resources.sampleCount == renderConfig.samples)
		{
			DXR::Save_Accumulation(d3d, resources, renderConfig.output);
			// PFM에는 실행 조건이 없으므로 같은 이름의 JSON에 함께 남긴다.
			std::filesystem::path metadataPath(renderConfig.output);
			metadataPath.replace_extension(".json");
			std::ofstream metadata(metadataPath);
			metadata << "{\n  \"width\": " << renderConfig.width
                << ",\n  \"height\": " << renderConfig.height
                << ",\n  \"spp\": " << renderConfig.samples
                << ",\n  \"seed\": " << renderConfig.seed
                << ",\n  \"max_depth\": " << renderConfig.maxDepth
                << ",\n  \"extinction\": " << medium.constants.extinction
                << ",\n  \"albedo\": " << medium.constants.albedo
                << ",\n  \"anisotropy\": " << medium.constants.anisotropy
                << ",\n  \"max_scattering_events\": " << medium.constants.maxScatteringEvents
                << ",\n  \"russian_roulette\": false\n}\n";
            metadata.close();
			Utils::Validate(metadata.fail() ? E_FAIL : S_OK, L"Failed to save render metadata");
			OutputDebugStringA("Linear float image saved. Rendering complete.\n");
            if (renderConfig.exitWhenDone) PostQuitMessage(0);
		}
		else if (resources.sampleCount == 1 || resources.sampleCount == 4
			|| resources.sampleCount == 16 || resources.sampleCount == 64)
		{
			const size_t dot = renderConfig.output.find_last_of('.');
			const std::string prefix = renderConfig.output.substr(0, dot);
			DXR::Save_Accumulation(d3d, resources,
				prefix + "_spp" + std::to_string(resources.sampleCount) + ".pfm");
		}
	}

	void Cleanup() 
	{
		D3D12::WaitForGPU(d3d);
		CloseHandle(d3d.fenceEvent);

		DXR::Destroy(dxr);
		D3DResources::Destroy(resources);		
		D3DShaders::Destroy(shaderCompiler);
		D3D12::Destroy(d3d);

		DestroyWindow(window);
	}
	
private:
	ConfigInfo renderConfig;
	HWND window;
	Model model;
    MediumData medium;
	Material material;

	DXRGlobal dxr = {};
	D3D12Global d3d = {};
	D3D12Resources resources = {};
	D3D12ShaderCompilerInfo shaderCompiler;
};

/**
 * Program entry point.
 */
int WINAPI wWinMain(HINSTANCE hInstance, HINSTANCE hPrevInstance, LPWSTR lpCmdLine, int nCmdShow) 
{	
	UNREFERENCED_PARAMETER(hPrevInstance);
	UNREFERENCED_PARAMETER(lpCmdLine);

	HRESULT hr = EXIT_SUCCESS;
	{
		MSG msg = { 0 };

		// Get the application configuration
		ConfigInfo config;
		hr = Utils::ParseCommandLine(lpCmdLine, config);
		if (hr != EXIT_SUCCESS) return hr;

		// Initialize
		DXRApplication app;
		try { app.Init(config); }
        catch (const std::exception& error) { OutputDebugStringA(error.what()); MessageBoxA(nullptr, error.what(), "Step05 initialization", MB_OK); return 1; }

		// Main loop
		while (WM_QUIT != msg.message) 
		{
			if (PeekMessage(&msg, NULL, 0, 0, PM_REMOVE)) 
			{
				TranslateMessage(&msg);
				DispatchMessage(&msg);
			}

			app.Update();
			try { app.Render(); }
            catch (const std::exception& error) { OutputDebugStringA(error.what()); return 1; }
		}

		app.Cleanup();
	}

#if defined _CRTDBG_MAP_ALLOC
	_CrtDumpMemoryLeaks();
#endif

	return hr;
}
