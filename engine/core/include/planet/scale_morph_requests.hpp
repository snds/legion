#pragma once
#include "planet/scale_globe.hpp"
#include <cstdint>
#include <optional>

namespace planet::scale {
struct MorphRequest {
    std::uint64_t id{};
    Vec camera_m{};
};
struct MorphAdmission {
    MorphRequest request;
    std::uint64_t attempt{};
    std::uint64_t source_publication{};
};
enum class MorphCompletion { unmatched, discarded, publishable };
// Single host-thread controller, no workers/geometry owned here. New requests
// coalesce only the waiting slot; they do not starve an admitted job. The host
// pins the actual displayed snapshot at admit(), retains it until completion,
// and supplies the live publication version immediately before atomic publish.
// Source versions must be nonzero, monotonic and never reused by the host.
// Tickets belong only to this controller lifetime; the host also checks its
// session identity when delivering asynchronous results.
// Cancellation does not free the worker slot: complete() acknowledges its drain.
class MorphRequests {
public:
    MorphRequests() = default;
    MorphRequests(const MorphRequests&) = delete;
    MorphRequests& operator=(const MorphRequests&) = delete;
    std::optional<MorphRequest> submit(Vec camera_m);
    std::optional<MorphAdmission> admit(std::uint64_t source_publication);
    MorphCompletion complete(const MorphAdmission&, std::uint64_t live_publication,
                             bool prepared_successfully);
    void retry_pending(); // Explicit recovery after a rejected candidate.
    bool retry_required() const { return retry_required_; }
    void interrupt(); // Keep latest waiting request, invalidate admitted result.
    void close();     // Terminal shutdown, also discard waiting request.
    const std::optional<MorphRequest>& pending() const { return pending_; }
    const std::optional<MorphAdmission>& active() const { return active_; }
    bool closed() const { return closed_; }
private:
    std::uint64_t next_id_=1, next_attempt_=1;
    std::optional<MorphRequest> pending_;
    std::optional<MorphAdmission> active_;
    bool invalidated_=false, closed_=false, retry_required_=false;
};
}
