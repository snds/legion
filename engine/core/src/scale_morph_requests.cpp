#include "planet/scale_morph_requests.hpp"
#include <algorithm>
#include <cmath>
#include <limits>

namespace planet::scale {
std::optional<MorphRequest> MorphRequests::submit(Vec camera) {
    if(closed_ || next_id_==std::numeric_limits<std::uint64_t>::max() ||
       !std::isfinite(camera.x) || !std::isfinite(camera.y) || !std::isfinite(camera.z) ||
       std::max({std::abs(camera.x),std::abs(camera.y),std::abs(camera.z)})>2e8)
        return {};
    retry_required_=false;
    pending_=MorphRequest{next_id_++,camera};
    return pending_;
}
std::optional<MorphAdmission> MorphRequests::admit(std::uint64_t source) {
    if(closed_ || active_ || retry_required_ || !pending_ || source==0 ||
       next_attempt_==std::numeric_limits<std::uint64_t>::max()) return {};
    active_=MorphAdmission{*pending_,next_attempt_++,source};
    pending_.reset();
    invalidated_=false;
    return active_;
}
MorphCompletion MorphRequests::complete(const MorphAdmission& ticket,
                                        std::uint64_t live, bool success) {
    if(!active_ || ticket.attempt!=active_->attempt || ticket.request.id!=active_->request.id ||
       ticket.source_publication!=active_->source_publication ||
       ticket.request.camera_m.x!=active_->request.camera_m.x ||
       ticket.request.camera_m.y!=active_->request.camera_m.y ||
       ticket.request.camera_m.z!=active_->request.camera_m.z)
        return MorphCompletion::unmatched;
    const bool publish=success && !closed_ && !invalidated_ &&
        live==active_->source_publication;
    // Keep rejected demand for explicit recovery, without an automatic retry
    // loop. A newer waiting request already supersedes it and remains eligible.
    if(!publish && !closed_ && !invalidated_ && !pending_) {
        pending_=active_->request;
        retry_required_=true;
    }
    active_.reset();
    invalidated_=false;
    return publish ? MorphCompletion::publishable : MorphCompletion::discarded;
}
void MorphRequests::retry_pending() { if(!closed_ && !active_) retry_required_=false; }
void MorphRequests::interrupt() { if(active_) invalidated_=true; }
void MorphRequests::close() { closed_=true; pending_.reset(); retry_required_=false; interrupt(); }
}
