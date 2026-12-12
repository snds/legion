#pragma once
#include <array>
#include <cstdint>
#include <vector>

namespace planet::scale {
struct Vec { double x{}, y{}, z{}; };
Vec operator+(Vec a, Vec b);
Vec operator-(Vec a, Vec b);
Vec operator*(Vec a, double s);
double dot(Vec a, Vec b);
double length(Vec a);
Vec unit(Vec a);
constexpr double radius_m = 6371000.0;
struct Sample { double height_m; std::array<float,3> color; };
Sample sample(Vec direction);
Vec position(double latitude_deg, double longitude_deg, double altitude_m);
struct Tile { int face{}, level{}, x{}, y{}; auto operator<=>(const Tile&) const = default; };
struct Vertex { Vec local_m; Vec normal; std::array<float,3> color; std::array<int,3> cube_key; };
struct Patch { Tile tile; Vec origin_m; std::vector<Vertex> vertices; std::vector<std::uint32_t> indices; };
struct Mesh {
    Vec camera_m;
    std::vector<Patch> patches;
    std::uint64_t vertices{}, triangles{};
    double build_ms{}, max_upload_error_m{};
    bool saturated{};
};
// Return a prior patch index only when all geometry inputs match exactly.
// Neighbour-dependent stitching is included; tile identity alone is not enough.
std::vector<int> reusable_patches(const Mesh& previous, const Mesh& next);
struct SurfaceHit {
    bool hit{};
    double distance_m{};
    std::array<Vec,3> triangle_m{};
};
struct TransitionRay { SurfaceHit before,after; };
// Query one immutable uploaded mesh with the same bounded ray contract below.
// A host must retain its publication identity; this does not enable physics.
std::vector<SurfaceHit> query_surface(const Mesh& mesh,Vec origin,
    const std::vector<Vec>& directions,double max_distance_m);
// Sparse diagnostic of validated build-output meshes. Two-sided nearest triangle
// hits in uploaded-precision geometry; not a pixel-error or collision certificate.
// 1..45 finite nonzero ray directions, origin components within 1e9 m,
// finite max_distance_m in (0,1e9]. Directions are normalized internally.
std::vector<TransitionRay> probe_transition(const Mesh& previous,const Mesh& next,
    Vec origin,const std::vector<Vec>& directions,double max_distance_m);
// Complete six-face surface; at most max_tiles leaves, max_level <= 18.
// Refinement is a distance heuristic, NOT a certified projected-error bound.
Mesh build(Vec camera_m, int max_level=16, int max_tiles=384);
}
