# Cornell scene source

https://github.com/mitsuba-renderer/mitsuba-data/tree/d6c3d3db89f271bb5388f82c3c5e7c86642d2e7c/scenes/cbox

Source: Mitsuba official RGB cbox, not the spectral cbox.xml and not the earlier custom scene.
Original RGB material/radiance values and geometry are retained. Unit scale: 0.001.
The official luminaire translation is baked, meshes are merged and polygons triangulated.
Placeholder UVs keep the existing loader format. Both renderers use Geometric Normals.
DXR Camera X basis matches the official Mitsuba view. Square FOV: 39.3077 degrees.
The original official files are retained in mitsuba-practice/official-cbox outside this DXR repository.
Only comparison settings (resolution, SPP, path depth and RR depth) are overridden.
