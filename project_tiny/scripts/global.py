#!/usr/bin/env python3
"""
Python HTTP server — 生成 XOR 对称密钥并写入 Redis。
零外部依赖（仅 stdlib + socket 直接发 Redis RESP 协议）。

用法: global.py --config <ini>

端点:
  GET /generate        生成新密钥 → 写 Redis → 返回 JSON
  GET /key             从 Redis 读取当前密钥 → 返回 JSON
  GET /health          健康检查

密钥格式: 32 字节随机 → base64 → 写入 Redis key
"""

import argparse
import base64
import configparser
import json
import os
import socket
import sys
from http.server import BaseHTTPRequestHandler, HTTPServer

KEY_BYTES = 32


def _redis_send(host: str, port: int, *args: bytes) -> bytes:
    sock = socket.create_connection((host, port), timeout=2)
    try:
        parts = [f"*{len(args)}\r\n".encode()]
        for a in args:
            parts.append(f"${len(a)}\r\n".encode())
            parts.append(a)
            parts.append(b"\r\n")
        sock.sendall(b"".join(parts))

        buf = b""
        while True:
            chunk = sock.recv(4096)
            if not chunk:
                break
            buf += chunk
            while b"\r\n" in buf:
                line, buf = buf.split(b"\r\n", 1)
                if not line:
                    continue
                prefix = line[:1]
                if prefix in (b"+", b"-"):
                    return line
                if prefix == b"$":
                    n = int(line[1:])
                    if n == -1:
                        return b"$-1"
                    while len(buf) < n + 2:
                        more = sock.recv(4096)
                        if not more:
                            break
                        buf += more
                    data = buf[:n]
                    buf = buf[n + 2 :]
                    return b"$" + str(n).encode() + b"\r\n" + data + b"\r\n"
                if prefix == b":":
                    return line
    finally:
        sock.close()


def redis_set(host: str, port: int, key: str, value: str) -> bool:
    resp = _redis_send(host, port, b"SET", key.encode(), value.encode())
    return resp.startswith(b"+OK")


def redis_get(host: str, port: int, key: str) -> str | None:
    resp = _redis_send(host, port, b"GET", key.encode())
    if resp == b"$-1":
        return None
    if resp.startswith(b"$") and b"\r\n" in resp:
        _, rest = resp.split(b"\r\n", 1)
        data, _ = rest.rsplit(b"\r\n", 1)
        return data.decode(errors="replace")
    return None


def generate_key() -> str:
    raw = os.urandom(KEY_BYTES)
    return base64.b64encode(raw).decode()


class Handler(BaseHTTPRequestHandler):
    redis_host: str
    redis_port: int
    redis_key: str

    def log_message(self, fmt, *args):
        sys.stderr.write("[global] " + (fmt % args) + "\n")

    def _send_json(self, code: int, obj):
        body = json.dumps(obj, ensure_ascii=False).encode()
        self.send_response(code)
        self.send_header("Content-Type", "application/json")
        self.send_header("Content-Length", str(len(body)))
        self.send_header("Access-Control-Allow-Origin", "*")
        self.end_headers()
        self.wfile.write(body)

    def do_GET(self):
        path = self.path.split("?", 1)[0]

        if path == "/health":
            self._send_json(200, {"status": "ok"})
            return

        if path == "/generate":
            try:
                key_b64 = generate_key()
                if redis_set(self.redis_host, self.redis_port, self.redis_key, key_b64):
                    self._send_json(
                        200,
                        {
                            "status": "ok",
                            "redis_key": self.redis_key,
                            "key_base64": key_b64,
                            "key_bytes": KEY_BYTES,
                        },
                    )
                else:
                    self._send_json(500, {"status": "error", "msg": "redis SET failed"})
            except Exception as e:
                self._send_json(500, {"status": "error", "msg": str(e)})
            return

        if path == "/key":
            try:
                val = redis_get(self.redis_host, self.redis_port, self.redis_key)
                if val is None:
                    self._send_json(
                        404, {"status": "not_found", "redis_key": self.redis_key}
                    )
                else:
                    self._send_json(
                        200,
                        {
                            "status": "ok",
                            "redis_key": self.redis_key,
                            "key_base64": val,
                        },
                    )
            except Exception as e:
                self._send_json(500, {"status": "error", "msg": str(e)})
            return

        self._send_json(404, {"status": "not_found", "path": path})


def main():
    parser = argparse.ArgumentParser(description="XOR symmetric key HTTP server")
    parser.add_argument("--config", required=True, help="ini config path")
    args = parser.parse_args()

    cfg_path = args.config
    if not os.path.isfile(cfg_path):
        print(f"[global] config not found: {cfg_path}", file=sys.stderr)
        sys.exit(1)
    cfg_path = os.path.abspath(cfg_path)
    print(f"[global] config: {cfg_path}")

    cfg = configparser.ConfigParser()
    cfg.read(cfg_path)

    http_host = cfg.get("http", "host")
    http_port = cfg.getint("http", "port")
    Handler.redis_host = cfg.get("redis", "host")
    Handler.redis_port = cfg.getint("redis", "port")
    Handler.redis_key = cfg.get("redis", "key")

    server = HTTPServer((http_host, http_port), Handler)
    print(
        f"[global] HTTP server on {http_host}:{http_port}"
        f"  redis={Handler.redis_host}:{Handler.redis_port}/{Handler.redis_key}"
    )
    print(f"[global] endpoints: GET /generate | GET /key | GET /health")
    try:
        server.serve_forever()
    except KeyboardInterrupt:
        print("[global] stopped")
        server.server_close()


if __name__ == "__main__":
    main()
