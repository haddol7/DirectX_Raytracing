#pragma once
#include "Graphics.h"

void LoadMedium(const std::string& filename, MediumData& medium);
void CreateMediumResources(D3D12Global& d3d, D3D12Resources& resources, const MediumData& medium);
