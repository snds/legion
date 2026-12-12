#!/usr/bin/env python3
"""Capture the actual full-size synthetic globe; run with no competing viewport driver."""
import base64
import argparse
import datetime
import hashlib
import importlib.util
import json
import math
from pathlib import Path
import time

ROOT = Path(__file__).resolve().parents[1]
spec = importlib.util.spec_from_file_location("bridge", ROOT / "scripts/verify-global-mcp.py")
bridge = importlib.util.module_from_spec(spec)
spec.loader.exec_module(bridge)

def main():
    parser=argparse.ArgumentParser();parser.add_argument("--output",type=Path,default=ROOT/"evidence/phase-6");parser.add_argument("--collision",action="store_true");args=parser.parse_args()
    folder = args.output
    if (folder/"native-scale.json").exists():raise FileExistsError("Preserve prior evidence; choose a fresh --output directory")
    folder.mkdir(parents=True, exist_ok=True)
    client = bridge.module.UnrealMCP()
    report = {"at": datetime.datetime.now(datetime.timezone.utc).isoformat(),
              "status": "fail", "cases": [], "checks": [], "scope": "Discrete native poses; no sustained motion or collision acceptance."}
    def call(name, args=None, toolset="PlanetCompilerHost.PlanetScaleTools"):
        result = bridge.unpack(client.request("tools/call", {"name": "call_tool", "arguments": {
            "toolset_name": toolset, "tool_name": name, "arguments": args or {}}}))
        if isinstance(result, dict) and "error" in result:
            raise RuntimeError(result)
        return result
    def check(label, condition):
        report["checks"].append({"label": label, "passed": bool(condition)})
        if not condition:
            raise AssertionError(label)
    try:
        client.request("initialize", {"protocolVersion": client.version, "capabilities": {},
            "clientInfo": {"name": "planet-scale-proof", "version": "0.1"}})
        client.request("notifications/initialized", notification=True)
        report["initial_state"]=call("GetScaleGlobeStatus")
        call("StopScaleGlobe") # Each lifecycle run owns its saved initial camera.
        original_camera=call("GetCameraTransform",toolset=bridge.EDITOR)
        call("StartScaleGlobe")
        for name, lat, lon, altitude in [
            ("orbit",55,15,20000000), ("crater-approach",89.85,0,40000),
            ("crater-low",89.85,0,500), ("face-edge",0,45,5000),
            ("cube-corner",35.264389682754654,45,5000),
            ("south-pole",-90,0,5000), ("opposite",-55,-165,100000)]:
            before = call("GetScaleGlobeStatus")
            call("TravelScaleGlobe", {"latitude":lat,"longitude":lon,"altitudeM":altitude})
            deadline=time.monotonic()+60
            while True:
                status=call("GetScaleGlobeStatus")
                if status.get("publications",0)>before.get("publications",0) and not status.get("pending"):
                    break
                if time.monotonic()>deadline:
                    raise TimeoutError(status)
                time.sleep(.2)
            check(name+": bounded complete publication", 6<=status["tiles"]<=384)
            check(name+": physical radius",status["radius_m"]==6371000)
            check(name+": linked core matches tested archive",status["core_archive_sha256"].lower()==hashlib.sha256((ROOT/"build/core-release/libplanet_core.a").read_bytes()).hexdigest())
            check(name+": collision readiness agrees with requested mode",status["collision_available"] is args.collision)
            camera=call("GetCameraTransform",toolset=bridge.EDITOR)
            xyz=camera["location"]
            world=[xyz["x"]/100,xyz["y"]/100,xyz["z"]/100+6371000]
            distance=math.sqrt(sum(v*v for v in world))
            expected=[math.cos(math.radians(lat))*math.cos(math.radians(lon)),
                      math.cos(math.radians(lat))*math.sin(math.radians(lon)),math.sin(math.radians(lat))]
            check(name+": requested planetary direction",max(abs(world[i]/distance-expected[i]) for i in range(3))<1e-10)
            check(name+": actual camera radius agrees with telemetry",abs(distance-6371000-status["altitude_above_reference_m"])<1e-5)
            capture=call("CaptureViewport",{"captureTransform":camera,"annotations":None,"bShowUI":False},bridge.EDITOR)
            raw=base64.b64decode(capture["image"]["data"],validate=True)
            check(name+": native PNG",raw.startswith(b"\x89PNG\r\n\x1a\n"))
            (folder/(name+".png")).write_bytes(raw)
            report["cases"].append({"name":name,"latitude":lat,"longitude":lon,"above_surface_m":altitude,
                "status":status,"camera":camera,"file":name+".png","sha256":hashlib.sha256(raw).hexdigest()})
            print(name, json.dumps(status),flush=True)
        call("StopScaleGlobe")
        check("stop removes owned globe",call("GetScaleGlobeStatus")["state"]=="absent")
        restored=call("GetCameraTransform",toolset=bridge.EDITOR)
        check("stop restores original camera",all(abs(restored[group][axis]-original_camera[group][axis])<1e-5
            for group in ("location","rotation") for axis in restored[group]))
        call("StartScaleGlobe")
        call("TravelScaleGlobe",{"latitude":0,"longitude":45,"altitudeM":500})
        pending_status=call("GetScaleGlobeStatus")
        check("preparation or upload observed before stop",pending_status.get("pending"))
        report["stop_pending_status"]=pending_status
        call("StopScaleGlobe")
        check("stop during preparation removes globe",call("GetScaleGlobeStatus")["state"]=="absent")
        call("StartScaleGlobe")
        report["status"]="pass"
    finally:
        (folder/"native-scale.json").write_text(json.dumps(report,indent=2)+"\n")
        client.close()

if __name__=="__main__":
    main()
