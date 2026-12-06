#pragma once
#include "Graphics.h"

void LoadScenePackage(const std::string& filename, Model& model);
void CreateSceneResources(D3D12Global& d3d, D3D12Resources& resources, const Model& model);
