#include "Common.hlsl"
#include "Material.hlsl"

[shader("closesthit")]
void ClosestHit(inout HitInfo payload, Attributes attrib)
{
    MeshData mesh = CurrentMesh();
    uint3 ids = TriangleIndices(mesh, PrimitiveIndex());
    float3 barycentrics = float3(1 - attrib.uv.x - attrib.uv.y, attrib.uv);
    SurfaceMaterial material = TriangleMaterial(mesh, PrimitiveIndex());
    float2 uv = TriangleUV(ids, barycentrics);
    float3 p0 = VertexPosition(ids.x), p1 = VertexPosition(ids.y), p2 = VertexPosition(ids.z);
    float3 objectNormal = cross(p1 - p0, p2 - p0);
    // Row-vector * inverse performs the inverse-transpose normal transform.
    // determinant sign preserves triangle winding under mirrored instances.
    float3 normal = mul(objectNormal, (float3x3)WorldToObject3x4())
        * instanceData[InstanceID()].orientation;
    float lengthSquared = dot(normal, normal);
    normal = lengthSquared > 0 ? normal * rsqrt(lengthSquared) : float3(0, 0, 0);
    if (material.parameters.z > 0 && dot(normal, WorldRayDirection()) > 0) normal = -normal;
    payload.AlbedoAndHitT = float4(MaterialColor(material, uv).rgb, RayTCurrent());
    payload.NormalAndHit = float4(normal, 1);
    payload.Emission = material.emission;
}

