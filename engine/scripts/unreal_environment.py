#!/usr/bin/env python3
"""Read-only preflight plus explicit build/launch environment for the Unreal host."""
from __future__ import annotations

import argparse
import json
import os
from pathlib import Path
import platform
import re
import shlex
import shutil
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[1]
PROJECT = ROOT / "unreal/PlanetCompilerHost/PlanetCompilerHost.uproject"
# Xcode versions verified with UE 5.8 for this host. 26.1.1 is the original setup; 27.2 was
# verified on Voyager-2 on 2026-12-12 (host build, Metal shaders, PlanetCompiler.DetailGpuCheck);
# 27.3 on 2026-12-28 (host build, Metal shaders, PlanetCompiler.GasVolumeSpike).
# Xcode 26 and later ship the Metal compiler separately: xcodebuild -downloadComponent MetalToolchain.
VERIFIED_XCODE = ("26.1.1", "27.2", "27.3")
EXPECTED_XCODE = VERIFIED_XCODE[0]
MCP_PORT = 8765
PLUGINS = (
    "Experimental/ModelContextProtocol/ModelContextProtocol.uplugin",
    "Experimental/Toolsets/AllToolsets/AllToolsets.uplugin",
    "Experimental/ToolsetRegistry/ToolsetRegistry.uplugin",
)


def run_capture(args: list[str], env: dict[str, str] | None = None) -> tuple[bool, str, str]:
    """Keep machine-readable stdout separate from diagnostic stderr."""
    try:
        result = subprocess.run(args, env=env, capture_output=True, text=True, timeout=25)
        return result.returncode == 0, result.stdout.strip(), result.stderr.strip()
    except (OSError, subprocess.TimeoutExpired) as error:
        return False, "", str(error)


def run(args: list[str], env: dict[str, str] | None = None) -> tuple[bool, str]:
    ok, stdout, stderr = run_capture(args, env)
    return ok, "\n".join(part for part in (stdout, stderr) if part)


def is_reported_file(stdout: str) -> bool:
    """A path command must return exactly one absolute path, without diagnostics."""
    if not stdout or any(character in stdout for character in ("\n", "\r", "\0")):
        return False
    try:
        path = Path(stdout)
        return path.is_absolute() and path.is_file()
    except (OSError, ValueError):
        return False


def developer_directory(value: str | Path) -> Path:
    path = Path(value).expanduser()
    return path / "Contents/Developer" if path.suffix == ".app" else path


def resolve_xcode() -> tuple[Path | None, str]:
    explicit = os.environ.get("PLANET_XCODE_APP") or os.environ.get("PLANET_DEVELOPER_DIR")
    if explicit:
        candidates = [developer_directory(explicit)]
    else:
        candidates = [developer_directory("/Applications/Xcode_26.1.1.app")]
        if os.environ.get("DEVELOPER_DIR"):
            candidates.append(developer_directory(os.environ["DEVELOPER_DIR"]))
        candidates += [developer_directory(path) for path in sorted(Path("/Applications").glob("Xcode*.app"))]
        candidates += [developer_directory(path) for path in sorted((Path.home() / "Applications").glob("Xcode*.app"))]
    failures = []
    for directory in dict.fromkeys(candidates):
        binary = directory / "usr/bin/xcodebuild"
        if not binary.is_file():
            if explicit:
                failures.append(f"{directory}: full Xcode xcodebuild is missing")
            continue
        env = os.environ.copy()
        env["DEVELOPER_DIR"] = str(directory)
        ok, output = run([str(binary), "-version"], env)
        match = re.search(r"^Xcode (\S+)", output, flags=re.MULTILINE)
        if ok and match and match.group(1) in VERIFIED_XCODE:
            return directory, output.replace("\n", "; ")
        failures.append(f"{directory}: {output or 'could not read Xcode version'}")
    guidance = (f"Full Xcode {' or '.join(VERIFIED_XCODE)} is required. Install it in /Applications, or set "
                "PLANET_XCODE_APP to its .app path. This does not change global xcode-select.")
    return None, guidance + (" " + " | ".join(failures) if failures else "")


def inspect_environment(include_core: bool = True) -> dict:
    checks = []

    def add(name: str, ok: bool, detail: str) -> None:
        checks.append({"name": name, "ok": ok, "detail": detail})

    add("platform", platform.system() == "Darwin" and platform.machine() == "arm64",
        f"{platform.system()} {platform.mac_ver()[0]} / {platform.machine()} (Mac arm64 setup)")
    if include_core:
        for tool in ("cmake", "ninja", "clang++"):
            binary = shutil.which(tool)
            ok, output = run([binary, "--version"]) if binary else (False, "not found on PATH")
            add(tool, ok, f"{binary or tool}: {output.splitlines()[0] if output else 'no version output'}")

    ue_root = Path(os.environ.get("PLANET_UE_ROOT", "/Users/Shared/Epic Games/UE_5.8")).expanduser().resolve()
    engine = ue_root / "Engine"
    try:
        version = json.loads((engine / "Build/Build.version").read_text())
        version_text = ".".join(str(version[key]) for key in ("MajorVersion", "MinorVersion", "PatchVersion"))
        add("unreal_version", (version["MajorVersion"], version["MinorVersion"]) == (5, 8),
            f"UE {version_text} at {ue_root}; file presence does not verify Launcher installation completion")
    except (OSError, ValueError, KeyError) as error:
        add("unreal_version", False, f"Cannot read UE 5.8 Build.version at {ue_root}: {error}")
    for name, relative in (
        ("unreal_build_script", "Build/BatchFiles/Mac/Build.sh"),
        ("unreal_build_tool", "Binaries/DotNET/UnrealBuildTool/UnrealBuildTool.dll"),
        ("unreal_editor", "Binaries/Mac/UnrealEditor.app/Contents/MacOS/UnrealEditor"),
    ):
        path = engine / relative
        add(name, path.is_file(), str(path))
    for relative in PLUGINS:
        path = engine / "Plugins" / relative
        try:
            json.loads(path.read_text())
            add(path.stem, True, str(path))
        except (OSError, ValueError) as error:
            add(path.stem, False, f"Missing or invalid plugin descriptor: {path}: {error}")

    directory, xcode_detail = resolve_xcode()
    add("xcode", directory is not None, xcode_detail)
    selected_env = os.environ.copy()
    if directory:
        selected_env["DEVELOPER_DIR"] = str(directory)
        for sdk in ("macosx", "iphoneos"):
            ok, stdout, stderr = run_capture(["/usr/bin/xcrun", "--sdk", sdk, "--find", "metal"], selected_env)
            detail = "\n".join(part for part in (stdout, stderr) if part)
            add(f"metal_{sdk}", ok and is_reported_file(stdout), detail or "Metal tool not found")
        ok, output = run(["/usr/bin/xcrun", "--sdk", "macosx", "metal", "-v"], selected_env)
        add("metal_version", ok, output or "Metal compiler did not report its version")
        ok, output = run([str(directory / "usr/bin/xcodebuild"), "-checkFirstLaunchStatus"], selected_env)
        add("xcode_first_launch", ok, output or ("First-launch requirements complete" if ok else "Open Xcode to complete first launch"))
    else:
        add("metal", False, f"Cannot verify Metal until full Xcode {' or '.join(VERIFIED_XCODE)} is available. "
            "The Metal Toolchain component is required (xcodebuild -downloadComponent MetalToolchain).")
    add("host_project", PROJECT.is_file(), str(PROJECT))
    return {"ok": all(check["ok"] for check in checks), "checks": checks,
            "project_root": str(ROOT), "ue_root": str(ue_root),
            "developer_dir": str(directory) if directory else None,
            "mcp_url": f"http://127.0.0.1:{MCP_PORT}/mcp"}


def print_report(report: dict, *, as_json: bool = False, stream=None) -> None:
    stream = stream or sys.stdout
    if as_json:
        print(json.dumps(report, indent=2), file=stream)
    else:
        for check in report["checks"]:
            print(f"{'OK' if check['ok'] else 'MISSING'} {check['name']}: {check['detail']}", file=stream)
        print("Prerequisite checks passed." if report["ok"] else "Environment is not ready; resolve the missing checks above.", file=stream)


def command_for(action: str, report: dict, extra: list[str]) -> list[str]:
    engine = Path(report["ue_root"]) / "Engine"
    if action == "build":
        return [str(engine / "Build/BatchFiles/Mac/Build.sh"), "PlanetCompilerHostEditor", "Mac", "Development",
                f"-Project={PROJECT}", "-WaitMutex", "-NoUBA", *extra]
    return [str(engine / "Binaries/Mac/UnrealEditor.app/Contents/MacOS/UnrealEditor"), str(PROJECT),
            "-ModelContextProtocolStartServer", f"-ModelContextProtocolPort={MCP_PORT}",
            "-ini:Engine:[HTTPServer.Listeners]:DefaultBindAddress=127.0.0.1",
            "-ini:EditorPerProjectUserSettings:[/Script/ModelContextProtocolEngine.ModelContextProtocolSettings]:ServerUrlPath=/mcp",
            *extra]


def main() -> int:
    parser = argparse.ArgumentParser(description="Build or launch the isolated Unreal host after prerequisite checks.")
    parser.add_argument("action", choices=("build", "launch"))
    parser.add_argument("--dry-run", action="store_true", help="Print the command; never build or launch. Missing checks still return nonzero.")
    args, extra = parser.parse_known_args()
    if extra and extra[0] == "--":
        extra = extra[1:]
    report = inspect_environment(include_core=args.action == "build")
    core_root = Path(os.environ.get("PLANET_CORE_ROOT", str(ROOT))).expanduser().resolve()
    core_commands = [["cmake", "--preset", "release"],
                     ["cmake", "--build", "--preset", "release", "--target", "planet_core", "planet-core"]]
    command = command_for(args.action, report, extra)
    if args.dry_run:
        print_report(report)
        if args.action == "build":
            for core_command in core_commands:
                print("Core command (" + str(core_root) + "): " + shlex.join(core_command))
        print("Command: " + shlex.join(command))
        print("DEVELOPER_DIR: " + str(report["developer_dir"]))
        return 0 if report["ok"] else 1
    if not report["ok"]:
        print_report(report, stream=sys.stderr)
        return 1
    if args.action == "launch":
        module = PROJECT.parent / "Binaries/Mac/libUnrealEditor-PlanetCompilerHost.dylib"
        if not module.is_file():
            print("Host module has not been built. Run scripts/build-unreal.sh first.", file=sys.stderr)
            return 1
    env = os.environ.copy()
    env["DEVELOPER_DIR"] = report["developer_dir"]
    print(f"Using Xcode at {env['DEVELOPER_DIR']}", flush=True)
    if args.action == "launch":
        print(f"Starting local MCP at {report['mcp_url']}; verify the live listener after editor startup.", flush=True)
    if args.action == "build":
        if not (core_root / "CMakePresets.json").is_file():
            print("The selected core root has no CMakePresets.json: " + str(core_root), file=sys.stderr)
            return 1
        # The native view controller links the same Release core used by its
        # external worker. Rebuild both before UBT so a fresh checkout cannot
        # silently link a stale planner or omit the fixed compiler executable.
        for core_command in core_commands:
            result = subprocess.run(core_command, cwd=core_root, env=env)
            if result.returncode:
                return result.returncode
    os.chdir(ROOT)
    os.execve(command[0], command, env)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
