#include "planet/scale_morph_requests.hpp"
#include "planet/scale_morph.hpp"
#include <cstdlib>
#include <iostream>
#include <limits>
using namespace planet::scale;
void require(bool value,const char* message) {
    if(!value) {std::cerr<<message<<'\n';std::exit(1);}
}
void planetary() {
    auto camera=[](double lat,double lon) {const auto d=unit(position(lat,lon,0));return d*(radius_m+sample(d).height_m+500);};
    const auto a=build(camera(89.85,0)),b=build(camera(89.80,20));
    const auto common=correspond(a,b);
    require(common.status==MorphStatus::ready,"planetary source correspondence");
    const auto plan=prepare_upload(common);
    auto displayed=sample_correspondence(plan,.5);
    require(displayed.status==MorphStatus::ready,"planetary displayed midpoint");
    std::uint64_t version=40;
    MorphRequests queue;
    queue.submit(a.camera_m);
    const auto admitted=*queue.admit(version);
    const auto snapshot=capture_snapshot(common,displayed);
    require(snapshot.status==MorphStatus::ready,"capture displayed planetary snapshot");
    queue.submit(camera(89.83,10));queue.submit(b.camera_m);
    const auto candidate=correspond(snapshot,build(admitted.request.camera_m));
    require(candidate.status==MorphStatus::ready,"admitted planetary retarget");
    const auto start=sample_correspondence(candidate,0);
    require(start.status==MorphStatus::ready,"retarget initial float sample");
    // Simulate another complete publication during preparation: the valid but
    // obsolete result cannot commit. This is portable host simulation, not UE.
    displayed=sample_correspondence(plan,.6);++version;
    require(displayed.status==MorphStatus::ready,"newer displayed surface");
    const auto witness=displayed.patches.front().local_cm;
    require(queue.complete(admitted,version,true)==MorphCompletion::discarded,"planetary stale source committed");
    require(displayed.patches.front().local_cm==witness,"rejection changed displayed geometry");
    const auto latest=*queue.admit(version);
    require(latest.request.camera_m.x==b.camera_m.x && latest.request.camera_m.y==b.camera_m.y && latest.request.camera_m.z==b.camera_m.z,"wrong planetary pending target");
    const auto fresh=capture_snapshot(common,displayed);
    const auto replacement=correspond(fresh,build(latest.request.camera_m));
    require(replacement.status==MorphStatus::ready,"latest snapshot correspondence");
    const auto replacement_plan=prepare_upload(replacement);
    for(double alpha:{0.,.5,1.})require(sample_correspondence(replacement_plan,alpha).status==MorphStatus::ready,"latest planetary sample");
    require(queue.complete(admitted,version,true)==MorphCompletion::unmatched && queue.active(),"late planetary result stole slot");
    require(queue.complete(latest,version,true)==MorphCompletion::publishable,"fresh planetary result rejected");
    std::cout<<"actual planetary midpoint snapshots, prepared stale-result rejection and newest-target sampling passed\n";
}
int main() {
    MorphRequests q;
    require(!q.admit(1),"empty admission");
    auto first=q.submit({1,2,3});
    require(first && !q.admit(0),"zero source accepted");
    const auto a=*q.admit(17);
    // A continuously moving camera cannot cancel or replace admitted work.
    for(int i=0;i<10000;++i) {
        const auto r=q.submit({double(i),2,3});
        require(r && r->id==std::uint64_t(i+2),"request ordering");
        require(!q.admit(17) && q.active()->request.id==first->id,"worker slot stolen");
        require(q.pending()->id==r->id,"latest demand lost");
    }
    auto forged=a; forged.source_publication=18;
    require(q.complete(forged,17,true)==MorphCompletion::unmatched && q.active(),"wrong source drained slot");
    forged=a; forged.request.camera_m.x=5;
    require(q.complete(forged,17,true)==MorphCompletion::unmatched && q.active(),"wrong camera drained slot");
    require(q.complete(a,17,true)==MorphCompletion::publishable,"admitted work starved by newer demand");
    require(q.complete(a,17,true)==MorphCompletion::unmatched,"duplicate published");
    const auto b=*q.admit(18);
    require(b.request.id==10001 && b.request.camera_m.x==9999,"coalescing failed");
    require(q.complete(b,19,true)==MorphCompletion::discarded,"obsolete source published");
    require(q.pending()->id==b.request.id && q.retry_required() && !q.admit(19),"stale demand lost or retried automatically");
    q.submit({4,5,6}); const auto c=*q.admit(19);
    q.submit({7,8,9}); q.interrupt();
    require(!q.admit(19),"interrupt freed undrained worker");
    require(q.complete(c,19,true)==MorphCompletion::discarded,"interrupted work published");
    const auto d=*q.admit(19);
    require(d.request.camera_m.x==7,"interruption lost newest request");
    q.submit({10,11,12});
    require(q.complete(d,19,false)==MorphCompletion::discarded,"failed candidate published");
    require(q.pending()->camera_m.x==10,"failure lost pending request");
    const auto pending=q.pending()->id;
    require(!q.submit({std::numeric_limits<double>::quiet_NaN(),0,0}) &&
            !q.submit({0,std::numeric_limits<double>::infinity(),0}) &&
            !q.submit({0,0,2e8+1}) && q.pending()->id==pending,"invalid input erased demand");
    const auto e=*q.admit(20); q.submit({20,21,22}); q.close();
    require(q.closed() && !q.pending() && q.active() && !q.submit({1,2,3}) && !q.admit(21),"close lifecycle");
    require(q.complete(e,20,true)==MorphCompletion::discarded && !q.active(),"close failed to drain");
    require(!q.submit({1,2,3}),"closed controller reopened");
    // Failed preparation must not spin retrying the same over-capacity request.
    MorphRequests capacity; capacity.submit({1,0,0}); const auto f=*capacity.admit(5);
    require(capacity.complete(f,5,false)==MorphCompletion::discarded && !capacity.admit(5),"failure retry loop");
    require(capacity.pending()->id==f.request.id && capacity.retry_required(),"capacity failure lost demand");
    capacity.retry_pending(); const auto retry=capacity.admit(5);
    require(retry && retry->request.id==f.request.id && retry->source_publication==5 && retry->attempt!=f.attempt,"explicit recovery lost demand or used old source");
    require(capacity.complete(f,5,true)==MorphCompletion::unmatched && capacity.active(),"old retry ticket matched");
    require(capacity.complete(*retry,5,true)==MorphCompletion::publishable,"recovered request rejected");
    planetary();
    std::cout<<"request admission, 10000 coalesced requests, stale identity/source, failure and drain checks passed\n";
}
