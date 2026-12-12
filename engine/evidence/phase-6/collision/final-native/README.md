# Retained cold-start failure

This candidate removed all explicit physics-state recreation while attempting to preserve reused bodies. New components already had an initial empty physics state, so merely enabling query collision did not initialize the newly cooked body. The new actual-body readiness gate rejected the candidate: zero publications, collision unavailable, following paused. No incomplete surface was displayed.

The harness then reached its 90-second publication deadline. Its raw report and log are retained here. The correction recreates physics state only for newly activated components; reused components keep their existing state. The harness now reports an explicit replacement failure immediately. Corrected evidence belongs in a separate folder (`../verified-native/`), never over this run.
