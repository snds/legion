#pragma once
#include "planet/scale_globe.hpp"
#include <stop_token>
#include <string>

namespace planet::scale {
// An exact rational cube coordinate, serialized as an integer or reduced fraction.
// The endpoint positions are reconstructed from uploaded input triangles in metres.
struct MorphVertex {
    std::array<std::string,3> cube;
    Vec before_m,after_m;
};
struct MorphTriangle {
    std::array<std::uint32_t,3> vertices;
    std::uint32_t before_patch{},before_triangle{},after_patch{},after_triangle{};
    std::uint32_t region{};
    std::array<std::array<double,3>,3> before_weights{},after_weights{};
};
struct MorphRegion { Vec origin_m; std::uint32_t before_patch{},after_patch{}; int face{},level{}; };
struct MorphLimits {
    std::uint32_t vertices=200000,triangles=400000;
    std::uint64_t pair_tests=64000000,intersections=1000000;
};
enum class MorphStatus { ready,invalid_input,capacity,arithmetic_capacity,coverage,endpoint_mismatch,cancelled,upload_precision,invalid_geometry,attribute_mismatch };
struct MorphCorrespondence {
    MorphStatus status=MorphStatus::invalid_input;
    std::string message;
    std::vector<MorphVertex> vertices;
    std::vector<MorphTriangle> triangles;
    std::vector<MorphRegion> regions;
    Vec target_camera_m;
    std::uint64_t pair_tests{},intersections{};
    double build_ms{},maximum_shared_endpoint_difference_m{};
};
// Bounded exact parameter overlay for build-output meshes (<=384 patches each).
// No authored-height sampling, native float upload, collision or motion acceptance.
// Failure returns no partial vertices/triangles. Exact arithmetic has 512-bit
// checked storage; overflow is explicit. Cancellation is checked within pair loops.
MorphCorrespondence correspond(const Mesh& before,const Mesh& after,
    MorphLimits limits={},std::stop_token stop={});
struct MorphUploadPatch {
    Vec origin_m;
    std::vector<std::array<float,3>> local_cm;
    std::vector<std::uint32_t> canonical_vertices,indices;
};
struct MorphUploadLimits {
    double global_error_m=.15,near_error_m=.005,near_radius_m=1000;
};
struct MorphUpload {
    MorphStatus status=MorphStatus::invalid_input;
    std::string message;
    std::vector<MorphUploadPatch> patches;
    double alpha{},maximum_error_m{},maximum_near_error_m{},build_ms{};
    std::uint32_t near_vertices{};
};
// Upload-shaped intermediate geometry, not native publication. At most 768
// regions; each canonical vertex has one shared rounding quantum. Coordinates
// are actual float centimetres relative to metre origins on a 256 m lattice.
MorphUpload sample_correspondence(const MorphCorrespondence&,double alpha,
    MorphUploadLimits limits={},std::stop_token stop={});
struct MorphUploadPlanVertex { Vec before_m,after_m; };
struct MorphUploadPlanPatch {
    Vec origin_m;
    std::vector<std::uint32_t> canonical_vertices,indices;
};
struct MorphUploadPlan {
    MorphStatus status=MorphStatus::invalid_input;
    std::string message;
    Vec target_camera_m;
    std::vector<MorphUploadPlanVertex> vertices;
    std::vector<MorphUploadPlanPatch> patches;
    std::uint64_t storage_bytes{};
};
// Compile fixed topology once; per-frame rounding remains dynamic and shared.
// <=200k canonical/local vertices, 768 regions, 1.2m indices. The host owns
// transition identity and publication freshness separately from this plan.
MorphUploadPlan prepare_upload(const MorphCorrespondence&,MorphUploadLimits limits={},
    std::stop_token stop={});
MorphUpload sample_correspondence(const MorphUploadPlan&,double alpha,
    MorphUploadLimits limits={},std::stop_token stop={});
struct MorphSnapshotVertex { std::array<std::string,3> cube; Vec local_m; };
struct MorphSnapshotPatch {
    int face{},level{};
    Vec origin_m;
    std::vector<MorphSnapshotVertex> vertices;
    std::vector<std::uint32_t> indices;
};
struct MorphSnapshot {
    MorphStatus status=MorphStatus::invalid_input;
    std::string message;
    std::vector<MorphSnapshotPatch> patches;
    std::uint64_t vertices{},triangles{};
};
// Capture the actual float upload and rational identities, never an obsolete
// endpoint. One snapshot, <=768 regions / 200k local vertices / 400k triangles.
MorphSnapshot capture_snapshot(const MorphCorrespondence&,const MorphUpload&,
    std::stop_token stop={});
struct MorphCompactEndpoint {
    MorphStatus status=MorphStatus::invalid_input;
    std::string message;
    MorphCorrespondence common;
    MorphUpload upload;
};
// Exact original float-centimetre buffers and oriented triangles, with identity
// correspondence for later capture/retargeting. Build-output mesh limits apply;
// no rounding through sample_correspondence. Failure returns no partial geometry.
// Does not assess retirement continuity, publish, or assign a session version.
MorphCompactEndpoint compact_endpoint(const Mesh&,MorphLimits limits={},
    std::stop_token stop={});
MorphCorrespondence correspond(const MorphSnapshot& displayed,const Mesh& target,
    MorphLimits limits={},std::stop_token stop={});
struct MorphColorPatch {
    std::vector<std::array<std::uint8_t,4>> colors;
    std::vector<std::uint32_t> indices;
};
struct MorphColorUpload {
    MorphStatus status=MorphStatus::invalid_input;
    std::string message;
    std::vector<std::vector<std::array<std::uint8_t,4>>> patches;
    double maximum_channel_error{};
};
// Endpoint colors are the actual displayed bytes, including any host lighting.
// Preserve their piecewise-linear field within half a byte per channel. Keep
// region-local attributes separate from canonical geometric vertex sharing.
MorphColorUpload sample_colors(const std::vector<MorphColorPatch>& before,
    const std::vector<MorphColorPatch>& after,const MorphCorrespondence&,
    const MorphUpload&,std::stop_token stop={});
struct MorphColorPlanPatch {
    std::vector<std::array<double,4>> before,after;
    std::vector<std::uint32_t> canonical_vertices,indices;
};
struct MorphColorPlan {
    MorphStatus status=MorphStatus::invalid_input;
    std::string message;
    std::vector<MorphColorPlanPatch> patches;
    std::uint64_t storage_bytes{};
};
// Compile immutable endpoint color fields once, bound to the upload topology.
// <=768 regions, 200k local vertices and 1.2m indices; one worker-owned plan.
// The host must retain transition identity; topology equality is not freshness.
MorphColorPlan prepare_colors(const std::vector<MorphColorPatch>& before,
    const std::vector<MorphColorPatch>& after,const MorphCorrespondence&,
    const MorphUpload& reference,std::stop_token stop={});
MorphColorUpload sample_colors(const MorphColorPlan&,const MorphUpload&,
    std::stop_token stop={});
struct MorphStep {
    MorphStatus status=MorphStatus::invalid_input;
    std::string message;
    double maximum_displacement_m{},maximum_near_displacement_m{};
    std::uint64_t checked_triangles{},near_triangles{};
};
// Measure the affine displacement field between two intact uploads from the same
// immutable transition layout. Topology equality is not request freshness.
// Near bound includes whole triangles whose swept vertex AABB meets the captured
// camera's 1 km ball; zero near triangles proves no nearby bound. No visual limit
// is imposed. <=768 regions, 200k local vertices, 400k triangles; failure is empty.
MorphStep measure_step(const MorphUpload& before,const MorphUpload& after,
    Vec camera_m,std::stop_token stop={});
struct MorphContinuity {
    MorphStatus status=MorphStatus::invalid_input;
    std::string message;
    double maximum_displacement_m{},maximum_near_displacement_m{},maximum_channel_error{};
    std::uint64_t checked_triangles{},near_triangles{};
};
using MorphRetirement = MorphContinuity;
// Compare an alpha-zero candidate with the actual captured source over complete
// affine triangle fields, using the captured current camera. Intact source and
// correspondence are required; native session/request freshness is separate.
// Rejections retain measured bounds; status must be ready before publication.
MorphContinuity assess_start(const MorphCorrespondence&,const MorphUpload&,
    const MorphColorUpload&,const MorphSnapshot& source,
    const std::vector<MorphColorPatch>& source_colors,Vec camera_m,
    MorphUploadLimits limits={},std::stop_token stop={});
// Assess dropping a completed common subdivision into its compact target mesh.
// Bounds apply to complete affine triangle fields, at this captured camera.
// Nearby triangle boxes conservatively include the whole 1 km neighborhood.
// Consumes an intact correspondence made by this core; does not publish anything.
MorphRetirement assess_retirement(const MorphCorrespondence&,const MorphUpload&,
    const MorphColorUpload&,const Mesh& target,const std::vector<MorphColorPatch>& target_colors,
    Vec camera_m,MorphUploadLimits limits={},std::stop_token stop={});

}
