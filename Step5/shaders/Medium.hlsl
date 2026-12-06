// One finite, axis-aligned participating medium in World space.
// Null collisions are sampling events, not new path vertices.
struct Medium
{
    bool interval(RayDesc ray, float maxDistance, out float begin, out float end)
    {
        begin = max(0, ray.TMin);
        end = maxDistance;
        if (mediumExtinction <= 0 || mediumMajorant <= 0) return false;
        for (uint axis = 0; axis < 3; ++axis)
        {
            float direction = ray.Direction[axis];
            if (direction == 0)
            {
                if (ray.Origin[axis] < mediumMin[axis] || ray.Origin[axis] > mediumMax[axis]) return false;
            }
            else
            {
                float a = (mediumMin[axis] - ray.Origin[axis]) / direction;
                float b = (mediumMax[axis] - ray.Origin[axis]) / direction;
                begin = max(begin, min(a, b));
                end = min(end, max(a, b));
            }
        }
        return end > begin;
    }

    float density(float3 p)
    {
        float3 uvw = (p - mediumMin) / (mediumMax - mediumMin);
        return DensityGrid.SampleLevel(VolumeSampler, uvw, 0);
    }

    float transmittance(RayDesc ray, float maxDistance, inout Sampler sampler)
    {
        float begin, end;
        if (!interval(ray, maxDistance, begin, end)) return 1;
        float majorant = mediumExtinction * mediumMajorant;
        float distance = begin;
        float value = 1;
        // Ratio tracking: Poisson samples estimate extinction along a shadow connection.
        while (true)
        {
            distance += -log(1 - sampler.next_1d()) / majorant;
            if (distance >= end) return value;
            value *= max(0, 1 - density(ray.Origin + distance * ray.Direction) / mediumMajorant);
            if (value == 0) return 0;
        }
    }

    MediumInteraction sample_interaction(RayDesc ray, float maxDistance, inout Sampler sampler)
    {
        MediumInteraction result = (MediumInteraction)0;
        result.t = -1;
        float begin, end;
        if (!interval(ray, maxDistance, begin, end)) return result;
        float majorant = mediumExtinction * mediumMajorant;
        float distance = begin;
        // Delta tracking: retain real collisions, reject fictitious ones.
        while (true)
        {
            distance += -log(1 - sampler.next_1d()) / majorant;
            if (distance >= end) return result;
            float3 position = ray.Origin + distance * ray.Direction;
            if (sampler.next_1d() < density(position) / mediumMajorant)
            {
                result.t = distance;
                result.p = position;
                result.wi = -ray.Direction;
                return result;
            }
        }
    }
};
