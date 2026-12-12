#pragma once
#include "planet/scale_morph.hpp"
#include <memory>
namespace planet::scale {
struct MorphContinuityFieldBuild;
struct MorphContinuityQuery {
    MorphContinuity bound;
    std::uint32_t visited_nodes{},tested_triangles{};
};
// Separate from displacement-only fields: owns validated endpoint/color evidence
// and immutable precision limits. Copies share private const storage.
class MorphContinuityField {
public:
    struct Data;
    bool valid() const {return bool(data_);}
    std::uint64_t storage_bytes() const;
    std::uint32_t node_count() const;
private:
    std::shared_ptr<const Data> data_;
    friend MorphContinuityFieldBuild prepare_start_field(const MorphCorrespondence&,const MorphUpload&,const MorphColorUpload&,const MorphSnapshot&,const std::vector<MorphColorPatch>&,Vec,MorphUploadLimits,std::stop_token);
    friend MorphContinuityFieldBuild prepare_retirement_field(const MorphCorrespondence&,const MorphUpload&,const MorphColorUpload&,const Mesh&,const std::vector<MorphColorPatch>&,Vec,MorphUploadLimits,std::stop_token);
    friend MorphContinuityQuery query_continuity_field(const MorphContinuityField&,Vec);
};
struct MorphContinuityFieldBuild {
    MorphStatus status=MorphStatus::invalid_input;
    std::string message;
    MorphContinuity initial;
    MorphContinuityField field;
};
// Full assessment must pass at the actual preparation view. Failure/cancellation
// returns no usable field; initial measurements remain available for diagnostics.
MorphContinuityFieldBuild prepare_start_field(const MorphCorrespondence&,const MorphUpload&,const MorphColorUpload&,const MorphSnapshot&,const std::vector<MorphColorPatch>&,Vec,MorphUploadLimits={},std::stop_token={});
MorphContinuityFieldBuild prepare_retirement_field(const MorphCorrespondence&,const MorphUpload&,const MorphColorUpload&,const Mesh&,const std::vector<MorphColorPatch>&,Vec,MorphUploadLimits={},std::stop_token={});
// Query exact per-triangle AABB bounds/counts at a new view using stored limits.
// Does not establish source/request freshness, pixel error or visual acceptance.
MorphContinuityQuery query_continuity_field(const MorphContinuityField&,Vec);
}
