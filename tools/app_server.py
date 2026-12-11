#!/usr/bin/env python3
import argparse
import os
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer


def store_signature(name, version, payload, path="", allow=""):
    digest = 2166136261
    def feed(data):
        nonlocal digest
        for byte in data:
            digest ^= byte
            digest = (digest * 16777619) & 0xFFFFFFFF
    feed(b"store-key")
    feed(name.encode())
    feed(str(version).encode())
    feed(payload if isinstance(payload, bytes) else payload.encode())
    if path:
        feed(path.encode())
    if allow:
        feed(allow.encode())
    return f"{digest:08x}"


PACKAGES = {
    "hello": {"version": 1, "signed": 0, "payload": "Hello from the store\n"},
    "clock": {"version": 1, "signed": 1, "payload": "clock app v1\n"},
    "notes": {"version": 2, "signed": 1, "payload": "notes app v2\n"},
    "guard": {"version": 1, "signed": 0, "payload": "archive\nfile /SYS/../aliases.cfg bad\n"},
    "vault": {"version": 1, "signed": 1, "path": "/etc/config", "payload": "vault data\n"},
    "keeper": {"version": 1, "signed": 1, "path": "/etc/keeper", "allow": "/etc/keeper", "payload": "keeper data\n"},
    "system": {"version": 1, "signed": 1, "payload": b""},
    "store": {"version": 1, "signed": 1, "payload": "store app v1\n"},
}


def system_elf(version):
    header = bytearray(64)
    header[0:4] = b"\x7fELF"
    header[4] = 2
    header[5] = 1
    header[6] = 1
    header[16:18] = (2).to_bytes(2, "little")
    header[18:20] = (62).to_bytes(2, "little")
    header[20:24] = (1).to_bytes(4, "little")
    return bytes(header) + f"system image v{version}\n".encode()


class AppHandler(BaseHTTPRequestHandler):
    def log_message(self, fmt, *args):
        return

    def send_body(self, status, body):
        data = body.encode() if isinstance(body, str) else body
        self.send_response(status)
        self.send_header("Content-Type", "text/plain")
        self.send_header("Content-Length", str(len(data)))
        self.send_header("Connection", "close")
        self.end_headers()
        self.wfile.write(data)

    def do_GET(self):
        hello_version = PACKAGES["hello"]["version"]
        hello_payload = PACKAGES["hello"]["payload"]
        version_file = "/tmp/store-hello-version"
        if os.path.exists(version_file):
            with open(version_file, "r", encoding="utf-8") as handle:
                text = handle.read().strip()
            if text.isdigit():
                hello_version = int(text)
                if hello_version > 1:
                    hello_payload = f"Hello from the store v{hello_version}\n"
        system_version = PACKAGES["system"]["version"]
        system_file = "/tmp/store-system-version"
        if os.path.exists(system_file):
            with open(system_file, "r", encoding="utf-8") as handle:
                text = handle.read().strip()
            if text.isdigit():
                system_version = int(text)
        system_payload = system_elf(system_version)
        store_version = PACKAGES["store"]["version"]
        store_payload = PACKAGES["store"]["payload"]
        store_file = "/tmp/store-app-version"
        if os.path.exists(store_file):
            with open(store_file, "r", encoding="utf-8") as handle:
                text = handle.read().strip()
            if text.isdigit():
                store_version = int(text)
                if store_version > 1:
                    store_payload = f"store app v{store_version}\n"
        if self.path == "/catalog":
            lines = []
            for name, info in PACKAGES.items():
                version = hello_version if name == "hello" else info["version"]
                if name == "system":
                    version = system_version
                if name == "store":
                    version = store_version
                lines.append(f"{name} {version} {info['signed']}")
            self.send_body(200, "\n".join(lines) + "\n")
            return
        if self.path.startswith("/package/"):
            name = self.path[len("/package/"):]
            info = PACKAGES.get(name)
            if info is None:
                self.send_body(404, "missing\n")
                return
            payload = hello_payload if name == "hello" else info["payload"]
            version = hello_version if name == "hello" else info["version"]
            if name == "system":
                payload = system_payload
                version = system_version
            if name == "store":
                payload = store_payload
                version = store_version
            lines = [
                f"name={name}",
                f"version={version}",
                f"signed={info['signed']}",
            ]
            package_path = info.get("path", "")
            package_allow = info.get("allow", "")
            package_files = info.get("files", "")
            if package_path:
                lines.append("path=" + package_path)
            if package_allow:
                lines.append("allow=" + package_allow)
            if package_files:
                lines.append("files=" + package_files)
            if info["signed"]:
                lines.append("signature=" + store_signature(name, version, payload, package_path, package_allow))
            else:
                lines.append("signature=")
            if isinstance(payload, bytes):
                body = ("\n".join(lines) + "\npayload:\n").encode() + payload
            else:
                body = "\n".join(lines) + "\npayload:\n" + payload
            self.send_body(200, body)
            return
        self.send_body(404, "missing\n")


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--host", default="0.0.0.0")
    parser.add_argument("--port", type=int, default=8080)
    parser.add_argument("--hello-version", type=int, default=1)
    args = parser.parse_args()
    PACKAGES["hello"]["version"] = args.hello_version
    if args.hello_version > 1:
        PACKAGES["hello"]["payload"] = f"Hello from the store v{args.hello_version}\n"
    server = ThreadingHTTPServer((args.host, args.port), AppHandler)
    server.serve_forever()


if __name__ == "__main__":
    main()
