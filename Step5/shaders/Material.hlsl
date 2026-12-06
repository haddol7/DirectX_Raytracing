// Mesh-relative indices stay local in the shared Index Buffer.
MeshData CurrentMesh()
{
    return meshData[instanceData[InstanceID()].meshIndex];
}

uint3 TriangleIndices(MeshData mesh, uint triangleIndex)
{
    return indices.Load3((mesh.indexOffset + 3 * triangleIndex) * 4) + mesh.vertexOffset;
}

float3 VertexPosition(uint vertex)
{
    return asfloat(vertices.Load3(vertex * 32));
}

float2 TriangleUV(uint3 ids, float3 barycentrics)
{
    return asfloat(vertices.Load2(ids.x * 32 + 12)) * barycentrics.x
        + asfloat(vertices.Load2(ids.y * 32 + 12)) * barycentrics.y
        + asfloat(vertices.Load2(ids.z * 32 + 12)) * barycentrics.z;
}

uint TriangleMaterialIndex(MeshData mesh, uint triangleIndex)
{
    return triangleMaterials[mesh.triangleOffset + triangleIndex];
}

float4 MaterialColor(SurfaceMaterial material, float2 uv)
{
    if (material.parameters.x < 0) return float4(material.albedo.rgb, 1);
    // SRGB resource view decodes RGB to Linear automatically; Alpha remains linear.
    return AlbedoMaps.SampleLevel(MaterialSampler, float3(uv, material.parameters.x), 0)
        * float4(material.albedo.rgb, 1);
}

bool AlphaRejected(Attributes attrib)
{
    MeshData mesh = CurrentMesh();
    SurfaceMaterial material = materials[TriangleMaterialIndex(mesh, PrimitiveIndex())];
    if (material.parameters.y <= 0) return false;
    float3 b = float3(1 - attrib.uv.x - attrib.uv.y, attrib.uv);
    float2 uv = TriangleUV(TriangleIndices(mesh, PrimitiveIndex()), b);
    return MaterialColor(material, uv).a < material.parameters.y;
}
