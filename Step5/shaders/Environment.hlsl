static const float PI = 3.14159265358979323846f;

float2 EnvironmentUV(float3 direction)
{
    float u = atan2(direction.z, direction.x) / (2 * PI);
    return float2(u - floor(u), acos(clamp(direction.y, -1, 1)) / PI);
}

float3 EnvironmentDirection(float u, float cosTheta)
{
    float sinTheta = sqrt(max(0, 1 - cosTheta * cosTheta));
    float phi = 2 * PI * u;
    return float3(cos(phi) * sinTheta, cosTheta, sin(phi) * sinTheta);
}

float3 EnvironmentEval(float3 direction)
{
    return EnvironmentMap.SampleLevel(EnvironmentSampler, EnvironmentUV(direction), 0).rgb * environmentScale;
}

float EnvironmentCellArea(uint row)
{
    return (2 * PI / environmentWidth)
        * (cos(PI * row / environmentHeight) - cos(PI * (row + 1) / environmentHeight));
}

float EnvironmentPdf(float3 direction)
{
    if (environmentIntegral <= 0) return 0;
    uint2 cell = min(uint2(EnvironmentUV(direction) * uint2(environmentWidth, environmentHeight)),
        uint2(environmentWidth - 1, environmentHeight - 1));
    uint index = cell.y * environmentWidth + cell.x;
    return (EnvironmentCDF[index + 1] - EnvironmentCDF[index]) / EnvironmentCellArea(cell.y);
}

float3 EnvironmentSample(float choose, float2 jitter, out float pdf)
{
    pdf = 0;
    if (environmentIntegral <= 0) return float3(0, 1, 0);
    // Find a texel by its discrete CDF. Sample uniformly in its solid angle.
    uint lo = 0, hi = environmentWidth * environmentHeight;
    while (lo + 1 < hi)
    {
        uint middle = (lo + hi) / 2;
        if (EnvironmentCDF[middle] <= choose) lo = middle; else hi = middle;
    }
    uint row = lo / environmentWidth, column = lo % environmentWidth;
    float cosTheta = lerp(cos(PI * row / environmentHeight),
        cos(PI * (row + 1) / environmentHeight), jitter.y);
    pdf = (EnvironmentCDF[lo + 1] - EnvironmentCDF[lo]) / EnvironmentCellArea(row);
    return EnvironmentDirection((column + jitter.x) / environmentWidth, cosTheta);
}
