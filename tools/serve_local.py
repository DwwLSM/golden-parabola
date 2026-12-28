#!/usr/bin/env python3
"""
Golden Parabola — Zero-Cache Local WebAssembly & Character Studio Dev Server.

Serves `build-web/` (or any directory via `--dir`) on localhost with strict
no-cache HTTP headers and proper `application/wasm` MIME type so edits to
`web/character.html`, `web/index.html`, or rebuilt `.wasm`/`.data` bundles
take effect immediately on browser refresh.

Usage:
    python3 tools/serve_local.py
    python3 tools/serve_local.py --dir build-web --port 8080
"""

from __future__ import annotations

import argparse
import functools
import http.server
import mimetypes
import os
import posixpath
import sys
import urllib.parse
from pathlib import Path


# Ensure modern WebAssembly & web asset MIME types are always registered
EXTRA_MIME_TYPES = {
    ".wasm": "application/wasm",
    ".js": "application/javascript; charset=utf-8",
    ".mjs": "application/javascript; charset=utf-8",
    ".html": "text/html; charset=utf-8",
    ".css": "text/css; charset=utf-8",
    ".json": "application/json; charset=utf-8",
    ".data": "application/octet-stream",
    ".ttf": "font/ttf",
    ".woff2": "font/woff2",
    ".svg": "image/svg+xml",
    ".png": "image/png",
    ".txt": "text/plain; charset=utf-8",
}

for _ext, _mime in EXTRA_MIME_TYPES.items():
    mimetypes.add_type(_mime, _ext)


class NoCacheStaticHandler(http.server.SimpleHTTPRequestHandler):
    """Static file handler that disables browser caching on every response."""

    extensions_map = {
        **http.server.SimpleHTTPRequestHandler.extensions_map,
        **EXTRA_MIME_TYPES,
    }

    def end_headers(self) -> None:
        self.send_header("Cache-Control", "no-store, no-cache, must-revalidate")
        self.send_header("Pragma", "no-cache")
        self.send_header("Expires", "0")
        super().end_headers()

    def guess_type(self, path: str | os.PathLike[str]) -> str:
        ext = Path(path).suffix.lower()
        if ext in EXTRA_MIME_TYPES:
            return EXTRA_MIME_TYPES[ext]
        return super().guess_type(str(path))

    def translate_path(self, path: str) -> str:
        # Strip query string / fragment and normalize cleanly
        parsed = urllib.parse.urlsplit(path)
        clean_path = posixpath.normpath(urllib.parse.unquote(parsed.path))
        if clean_path == "/character":
            clean_path = "/character/index.html"
        return super().translate_path(clean_path)

    def log_message(self, fmt: str, *args: object) -> None:
        sys.stdout.write(f"[serve_local] {self.address_string()} - {fmt % args}\n")
        sys.stdout.flush()


class ReusableThreadingHTTPServer(http.server.ThreadingHTTPServer):
    allow_reuse_address = True
    daemon_threads = True


def parse_args(argv: list[str] | None = None) -> argparse.Namespace:
    parser = argparse.ArgumentParser(
        description="Serve Golden Parabola WebAssembly & Character Studio locally with no-cache headers."
    )
    parser.add_argument(
        "--dir",
        default="build-web",
        help="Directory to serve (default: build-web)",
    )
    parser.add_argument(
        "--port",
        type=int,
        default=8080,
        help="TCP port to listen on (default: 8080)",
    )
    parser.add_argument(
        "--host",
        default="127.0.0.1",
        help="Host interface to bind (default: 127.0.0.1)",
    )
    return parser.parse_args(argv)


def main(argv: list[str] | None = None) -> int:
    args = parse_args(argv)
    root_dir = Path(args.dir).resolve()
    if not root_dir.exists() or not root_dir.is_dir():
        sys.stderr.write(
            f"[serve_local] Directory not found: {root_dir}\n"
            f"Build WebAssembly first (e.g., emcmake cmake -B build-web && cmake --build build-web)\n"
            f"or pass --dir <path>.\n"
        )
        return 1

    handler_cls = functools.partial(NoCacheStaticHandler, directory=str(root_dir))
    server = ReusableThreadingHTTPServer((args.host, args.port), handler_cls)
    actual_port = server.server_address[1]
    display_host = "localhost" if args.host in ("127.0.0.1", "0.0.0.0", "") else args.host

    print("Golden Parabola — Local No-Cache Preview Server")
    print(f"  Serving : {root_dir}")
    print(f"  Studio  : http://{display_host}:{actual_port}/character/")
    print(f"  Game    : http://{display_host}:{actual_port}/")
    print("  Headers : Cache-Control: no-store, no-cache, must-revalidate | Pragma: no-cache")
    print("  Press Ctrl+C to stop.")
    sys.stdout.flush()

    try:
        server.serve_forever()
    except KeyboardInterrupt:
        print("\n[serve_local] Shutting down.")
    finally:
        server.server_close()
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
