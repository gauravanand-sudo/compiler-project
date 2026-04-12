#!/usr/bin/env python3

import json
import mimetypes
import os
import subprocess
import tempfile
from http import HTTPStatus
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path


ROOT = Path(__file__).resolve().parent.parent
WEB_ROOT = ROOT / "web"
COMPILER_BIN = ROOT / "build" / "mdlc"
HOST = os.environ.get("HOST", "0.0.0.0")
PORT = int(os.environ.get("PORT", "8000"))
ALLOW_ORIGIN = os.environ.get("ALLOW_ORIGIN", "*")
ALLOW_METHODS = "GET, POST, OPTIONS"
ALLOW_HEADERS = "Content-Type"


class DemoHandler(BaseHTTPRequestHandler):
    server_version = "MDLDemo/1.0"

    def _set_cors_headers(self):
        self.send_header("Access-Control-Allow-Origin", ALLOW_ORIGIN)
        self.send_header("Access-Control-Allow-Methods", ALLOW_METHODS)
        self.send_header("Access-Control-Allow-Headers", ALLOW_HEADERS)

    def _send_json(self, status, payload):
        body = json.dumps(payload).encode("utf-8")
        self.send_response(status)
        self._set_cors_headers()
        self.send_header("Content-Type", "application/json")
        self.send_header("Content-Length", str(len(body)))
        self.end_headers()
        self.wfile.write(body)

    def do_OPTIONS(self):
        self.send_response(HTTPStatus.NO_CONTENT)
        self._set_cors_headers()
        self.end_headers()

    def do_GET(self):
        path = self.path.split("?", 1)[0]
        if path == "/health":
            self._send_json(
                HTTPStatus.OK,
                {
                    "ok": True,
                    "service": "mdl-demo",
                },
            )
            return
        if path == "/":
            path = "/index.html"
        file_path = (WEB_ROOT / path.lstrip("/")).resolve()

        if WEB_ROOT not in file_path.parents and file_path != WEB_ROOT:
            self.send_error(HTTPStatus.FORBIDDEN, "Forbidden")
            return

        if not file_path.is_file():
            self.send_error(HTTPStatus.NOT_FOUND, "Not found")
            return

        content_type, _ = mimetypes.guess_type(str(file_path))
        self.send_response(HTTPStatus.OK)
        self._set_cors_headers()
        self.send_header("Content-Type", content_type or "application/octet-stream")
        self.end_headers()
        self.wfile.write(file_path.read_bytes())

    def do_POST(self):
        if self.path != "/api/analyze":
            self.send_error(HTTPStatus.NOT_FOUND, "Not found")
            return

        try:
            length = int(self.headers.get("Content-Length", "0"))
            payload = json.loads(self.rfile.read(length).decode("utf-8"))
            source_code = payload.get("source", "")
        except (ValueError, json.JSONDecodeError):
            self._send_json(HTTPStatus.BAD_REQUEST, {"error": "Invalid JSON payload"})
            return

        if not source_code.strip():
            self._send_json(HTTPStatus.BAD_REQUEST, {"error": "Source code is required"})
            return

        with tempfile.NamedTemporaryFile(
            mode="w",
            suffix=".mdl",
            prefix="mdl_demo_",
            delete=False,
            dir=ROOT,
        ) as tmp:
            tmp.write(source_code)
            tmp_path = Path(tmp.name)

        try:
            completed = subprocess.run(
                [str(COMPILER_BIN), "--json-stages", str(tmp_path)],
                cwd=ROOT,
                capture_output=True,
                text=True,
            )
        finally:
            tmp_path.unlink(missing_ok=True)

        if not completed.stdout.strip():
            self._send_json(
                HTTPStatus.INTERNAL_SERVER_ERROR,
                {
                    "error": "Compiler did not return stage data",
                    "stderr": completed.stderr,
                },
            )
            return

        try:
            report = json.loads(completed.stdout)
        except json.JSONDecodeError:
            self._send_json(
                HTTPStatus.INTERNAL_SERVER_ERROR,
                {
                    "error": "Compiler returned invalid JSON",
                    "stdout": completed.stdout,
                    "stderr": completed.stderr,
                },
            )
            return

        report["sourceName"] = payload.get("name", "snippet.mdl")
        report["exitCode"] = completed.returncode
        if completed.stderr.strip():
            report["stderr"] = completed.stderr

        self._send_json(HTTPStatus.OK, report)


def main():
    if not COMPILER_BIN.exists():
        raise SystemExit("build/mdlc is missing. Run `make` first.")

    server = ThreadingHTTPServer((HOST, PORT), DemoHandler)
    print(f"MDL demo running at http://{HOST}:{PORT}")
    server.serve_forever()


if __name__ == "__main__":
    main()
