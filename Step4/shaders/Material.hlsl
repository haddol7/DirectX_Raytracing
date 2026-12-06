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

SurfaceMaterial TriangleMaterial(MeshData mesh, uint triangleIndex)
{
    return materials[triangleMaterials[mesh.triangleOffset + triangleIndex]];
}

float4 MaterialColor(SurfaceMaterial material, float2 uv)
{
    // Base reflectance only. Texture loading is added at the next checkpoint.
    return float4(material.albedo.rgb, 1);
}

