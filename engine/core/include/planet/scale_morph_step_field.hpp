#pragma once
#include "planet/scale_morph.hpp"
#include <memory>

namespace planet::scale {
struct MorphStepFieldBuild;
struct MorphStepQuery { MorphStep bound;std::uint32_t visited_nodes{},tested_triangles{}; };
// Immutable worker-prepared swept triangle bounds. An empty/moved-from handle
// is invalid. Copies share const storage; caller arrays are never retained.
class MorphStepField {
public:
    struct Data;
    MorphStepField()=default;
    bool valid() const { return bool(data_); }
    // Owned array capacity plus data object; excludes allocator/control blocks.
    std::uint64_t storage_bytes() const;
    std::uint32_t node_count() const;
private:
    std::shared_ptr<const Data> data_;
    friend MorphStepFieldBuild prepare_step_field(const MorphUpload&,const MorphUpload&,std::stop_token);
    friend MorphStepQuery query_step_field(const MorphStepField&,Vec);
};
struct MorphStepFieldBuild {
    MorphStatus status=MorphStatus::invalid_input;
    std::string message;
    MorphStepField field;
};
// Existing matching-upload limits, <=400k triangles grouped within patches by at most 32,
// <=26535 balanced tree nodes. Cancellation/failure returns an invalid handle.
MorphStepFieldBuild prepare_step_field(const MorphUpload&,const MorphUpload&,std::stop_token stop={});
// No geometry allocation/reconstruction. Includes every complete triangle field
// whose swept AABB meets the camera's 1km ball. Intersecting groups are refined
// per triangle, matching the full measure_step bound; no visual threshold.
MorphStepQuery query_step_field(const MorphStepField&,Vec camera_m);
}
