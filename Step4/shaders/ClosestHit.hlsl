#include "Common.hlsl"
#include "Material.hlsl"

[shader("closesthit")]
void ClosestHit(inout HitInfo payload, Attributes attrib)
{
    MeshData mesh = CurrentMesh();
    uint3 ids = TriangleIndices(mesh, PrimitiveIndex());
    float3 barycentrics = float3(1 - attrib.uv.x - attrib.uv.y, attrib.uv);
    uint materialIndex = TriangleMaterialIndex(mesh, PrimitiveIndex());
    SurfaceMaterial material = materials[materialIndex];
    float2 uv = TriangleUV(ids, barycentrics);
    float3 p0 = VertexPosition(ids.x), p1 = VertexPosition(ids.y), p2 = VertexPosition(ids.z);
    float3 objectNormal = cross(p1 - p0, p2 - p0);
    // Row-vector * inverse performs the inverse-transpose normal transform.
    // determinant sign preserves triangle winding under mirrored instances.
    float3 normal = mul(objectNormal, (float3x3)WorldToObject3x4())
        * instanceData[InstanceID()].orientation;
    float lengthSquared = dot(normal, normal);
    normal = lengthSquared > 0 ? normal * rsqrt(lengthSquared) : float3(0, 0, 0);
    uint lightIndex = (uint)material.emission.w;
    if (lightIndex > 0 && lightIndex <= sphereLightCount)
    {
        float3 position = WorldRayOrigin() + RayTCurrent() * WorldRayDirection();
        normal = normalize(position - sphereLights[lightIndex - 1].center);
    }
    if (material.parameters.z > 0 && dot(normal, WorldRayDirection()) > 0) normal = -normal;
    payload.AlbedoAndHitT = float4(MaterialColor(material, uv).rgb, RayTCurrent());
    payload.Normal = normal;
    payload.MaterialIndex = materialIndex;
    payload.Emission = material.emission.rgb;
    payload.SphereLightIndex = lightIndex;
}

[shader("anyhit")]
void AlphaTest(inout HitInfo payload, Attributes attrib)
{
    if (AlphaRejected(attrib)) IgnoreHit();
}

[shader("anyhit")]
void ShadowAlphaTest(inout ShadowPayload payload, Attributes attrib)
{
    if (AlphaRejected(attrib)) IgnoreHit();
}
