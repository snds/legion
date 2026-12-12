#!/usr/bin/env python3
"""Read-only live smoke check for Unreal 5.8's local MCP server."""
import argparse
import datetime
import json
from pathlib import Path
import sys
import urllib.error
import urllib.request

URL = "http://127.0.0.1:8765/mcp"

class UnrealMCP:
    def __init__(self):
        self.session = None
        self.version = "2025-11-25"
        self.sequence = 0
        self.opener = urllib.request.build_opener(urllib.request.ProxyHandler({}))

    def request(self, method, params=None, notification=False):
        payload = {"jsonrpc": "2.0", "method": method}
        if params is not None:
            payload["params"] = params
        if not notification:
            self.sequence += 1
            payload["id"] = self.sequence
        headers = {"Content-Type": "application/json", "Accept": "application/json, text/event-stream"}
        if self.session:
            headers["Mcp-Session-Id"] = self.session
            headers["Mcp-Protocol-Version"] = self.version
        request = urllib.request.Request(URL, json.dumps(payload).encode(), headers)
        with self.opener.open(request, timeout=30) as response:
            self.session = response.headers.get("Mcp-Session-Id", self.session)
            raw = response.read()
        if notification:
            return None
        result = json.loads(raw)
        if result.get("id") != self.sequence or "error" in result:
            raise RuntimeError(f"{method} failed: {result}")
        return result["result"]

    def close(self):
        if self.session:
            request = urllib.request.Request(URL, method="DELETE", headers={
                "Mcp-Session-Id": self.session, "Mcp-Protocol-Version": self.version})
            with self.opener.open(request, timeout=10) as response:
                response.read()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--output", type=Path, help="Save the verified response report")
    args = parser.parse_args()
    client = UnrealMCP()
    try:
        initialized = client.request("initialize", {
            "protocolVersion": client.version, "capabilities": {},
            "clientInfo": {"name": "planet-compiler-smoke", "version": "0.1.0"}})
        server_name = initialized.get("serverInfo", {}).get("name", "")
        if server_name not in ("", "unreal-mcp"):
            raise RuntimeError("Port 8765 is not the expected Unreal MCP server")
        warnings = []
        if not server_name:
            warnings.append("UE 5.8.2 returned blank serverInfo metadata; identity also requires the local listener and loaded-host checks.")
        client.version = initialized["protocolVersion"]
        client.request("notifications/initialized", notification=True)
        advertised = client.request("tools/list")
        names = {tool["name"] for tool in advertised.get("tools", [])}
        required = {"list_toolsets", "describe_toolset", "call_tool"}
        if not required.issubset(names):
            raise RuntimeError(f"Missing discovery tools: {sorted(required - names)}")
        toolsets = client.request("tools/call", {"name": "list_toolsets", "arguments": {}})
        if toolsets.get("isError"):
            raise RuntimeError(f"Tool discovery failed: {toolsets}")
        report = {"checked_at": datetime.datetime.now(datetime.timezone.utc).isoformat(),
                  "status": "pass", "warnings": warnings, "url": URL, "initialize": initialized,
                  "tools": advertised, "toolsets": toolsets}
        rendered = json.dumps(report, indent=2) + "\n"
        if args.output:
            args.output.parent.mkdir(parents=True, exist_ok=True)
            args.output.write_text(rendered)
        print(rendered, end="")
    except (OSError, ValueError, KeyError, RuntimeError) as error:
        print(f"MCP check failed: {error}", file=sys.stderr)
        return 1
    finally:
        try:
            client.close()
        except (OSError, ValueError) as error:
            print(f"MCP session cleanup: {error}", file=sys.stderr)
    return 0

if __name__ == "__main__":
    sys.exit(main())
