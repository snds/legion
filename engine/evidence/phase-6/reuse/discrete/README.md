# Preserved lifecycle-harness failure

The initial discrete run passed all seven pose checks, then failed camera restoration. It began with the existing flight globe still active: StartScaleGlobe is idempotent and does not replace its original saved camera. The harness compared restoration with the final flight camera instead. The corrected harness stops any owned diagnostic before recording its initial camera; its separate rerun is in ../discrete-final. No native restoration code was changed to pass this check. The exact failing harness and originals remain here.
