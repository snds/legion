# Publication-matched surface queries

Six locations and 17 native checks pass. Read [the report](proofboard.html), [native records](native-query.json), [findings](findings.json), and [contract](../../../docs/INTENT-PHASE6-SURFACE-QUERY.md).

A single worker queries the captured committed mesh. Its result carries a unique request identity and publication; later retrieval explicitly marks it stale when a newer mesh is displayed. This is a radial geometry query, not physics collision, character clearance or accepted traversal.

Both core configurations pass 13 suites; eight returned witnesses independently replay and fifteen corruptions are rejected. Native tests observed a query during pending geometry, a stale retained result and a running query before stop. Busy-request rejection was not forced. The Mac was locked: request/worker times are not foreground flight measurements.

Next: bounded asynchronous cooking and matching render/collision publication. The normal procedural-mesh async flag is insufficient in an editor world; see the [collision contract](../../../docs/INTENT-PHASE6-COLLISION.md). Unlock is needed for foreground viewport review and timed flights. The previous seam and transition evidence is preserved separately.
