# Independent view oracle freeze

This receipt freezes the contract-driven projection, partition, upload-rounding, and hysteresis oracle before the V5 reviewer read any phase-5 implementation. The retained files are exact bytes. The self-test uses synthetic independently constructed meshes; no compiler or editor was executed.

The 14 synthetic checks include 400 directly projected correspondences, binary32 half-ULP ties, arbitrary-width horizontal upload error, the off-axis failure of a scalar error/depth bound, near-plane equality, finest-resolution reporting, complete previous partitions, and rechecking a child whose projected bound increases after balancing. Compiler runs will separately require at least 10,000 direct projected correspondences and retained planted-defect responses.

Later public-header harness work is limited to exposing production API inputs and outputs. Any oracle correction must preserve this original freeze and disclose its reason.
