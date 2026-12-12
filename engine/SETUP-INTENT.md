# Planet Compiler development setup

User authorized an isolated Unreal development environment on 2026-09-09. Project root: ~/Projects/PlanetCompiler, separate from Legion and planet-lab. Do not modify existing Legion files.

Target: UE 5.8 with official ModelContextProtocol and AllToolsets plugins; macOS arm64; Xcode 26.1.1. Portable compiler core builds separately with CMake, Ninja and C++20. This task establishes the toolchain and a smoke-test project, not a physical planet implementation.

Ownership: root owns installers, Unreal host, setup scripts, MCP verification and overall README. Geology agent owns only core/, CMakeLists.txt, CMakePresets.json and tests/ for a small portable compiler smoke test. Research agent verifies official compatibility and API contracts. Never accept new license agreements or enter credentials on the user's behalf without required approval. Report unverified Unreal pieces explicitly if installation is blocked.

## Verified state — 2026-09-10

UE5.8.2, Xcode26.1.1 and Metal17B54 installed. Debug/Release core tests, native host build/load and local MCP discovery/scene query pass. See `evidence/setup-report.json`. This setup phase is complete; native planetary algorithms, rendering and the core adapter remain future implementation.
