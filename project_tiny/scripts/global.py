#!/usr/bin/env python3
"""
Python HTTP server — 生成 XOR 对称密钥并写入 Redis，支持每客户端唯一 ID。
同时提供 server 监听地址注册端点。零外部依赖（仅 stdlib + socket 直接发 Redis RESP 协议）。

用法: global.py --config <ini>

端点:
  POST /generate   body: {"client_id": "xxx"}    生成密钥 → 写 Redis → 直接返回密钥
  POST /register   body: {"ip": "...", "port": 9000}   server 上报监听地址 (token required)
  GET  /key?client_id=xxx&token=xxx    带认证，按 client_id 从 Redis 读密钥 (server 用)
  GET  /server                        返回已注册的 server 地址 (客户端用)
  GET  /health                        健康检查

Redis 键:
  tiny:key:{client_id}     string — 该客户端的对称密钥 (base64)
  tiny:server:addr         hash   — 监听地址 {ip, port}
"""

import argparse
import base64
import configparser
import hmac
import json
import os
import socket
import sys
import time
from http.server import BaseHTTPRequestHandler, HTTPServer
from urllib.parse import parse_qs, urlparse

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


def redis_hset(host: str, port: int, key: str, field: str, value: str) -> bool:
    resp = _redis_send(
        host, port, b"HSET", key.encode(), field.encode(), value.encode()
    )
    return resp.startswith(b":")


def redis_hget(host: str, port: int, key: str, field: str) -> str | None:
    resp = _redis_send(host, port, b"HGET", key.encode(), field.encode())
    if resp == b"$-1":
        return None
    if resp.startswith(b"$") and b"\r\n" in resp:
        _, rest = resp.split(b"\r\n", 1)
        data, _ = rest.rsplit(b"\r\n", 1)
        return data.decode(errors="replace")
    return None


def redis_hgetall(host: str, port: int, key: str) -> dict | None:
    resp = _redis_send(host, port, b"HGETALL", key.encode())
    if not resp.startswith(b"*"):
        return None
    line_end = resp.find(b"\r\n")
    count = int(resp[1:line_end])
    if count == 0:
        return {}
    buf = resp[line_end + 2 :]
    result: dict = {}
    current_field: str | None = None
    for i in range(count):
        if not buf.startswith(b"$"):
            break
        nl = buf.find(b"\r\n")
        n = int(buf[1:nl])
        buf = buf[nl + 2 :]
        val = buf[:n].decode(errors="replace")
        buf = buf[n + 2 :]
        if i % 2 == 0:
            current_field = val
        elif current_field is not None:
            result[current_field] = val
    return result


def generate_key() -> str:
    raw = os.urandom(KEY_BYTES)
    return base64.b64encode(raw).decode()


def generate_client_id() -> str:
    raw = os.urandom(8)
    ts = str(int(time.time() * 1000))
    return f"{ts}_{base64.urlsafe_b64encode(raw).decode().rstrip('=')}"


class Handler(BaseHTTPRequestHandler):
    redis_host: str
    redis_port: int
    key_prefix: str
    server_addr_key: str
    api_token: str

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

    def _read_json_body(self) -> dict | None:
        length = int(self.headers.get("Content-Length", 0))
        if length == 0:
            return {}
        raw = self.rfile.read(length)
        try:
            return json.loads(raw)
        except (json.JSONDecodeError, ValueError):
            return None

    def _check_token(self) -> bool:
        if not self.api_token:
            return True
        auth = self.headers.get("Authorization", "")
        if auth.startswith("Bearer "):
            return hmac.compare_digest(auth[7:], self.api_token)
        qs = parse_qs(urlparse(self.path).query)
        token_list = qs.get("token", [])
        if token_list:
            return hmac.compare_digest(token_list[0], self.api_token)
        return False

    def do_GET(self):
        parsed = urlparse(self.path)
        path = parsed.path

        if path == "/health":
            self._send_json(200, {"status": "ok"})
            return

        if path == "/server":
            data = redis_hgetall(self.redis_host, self.redis_port, self.server_addr_key)
            if data is None or not data:
                self._send_json(
                    404, {"status": "not_found", "msg": "server not registered"}
                )
            else:
                self._send_json(200, {"status": "ok", "server": data})
            return

        if path == "/key":
            if not self._check_token():
                self._send_json(
                    401, {"status": "unauthorized", "msg": "token required"}
                )
                return
            qs = parse_qs(parsed.query)
            client_id_list = qs.get("client_id", [])
            if not client_id_list:
                self._send_json(400, {"status": "error", "msg": "client_id required"})
                return
            client_id = client_id_list[0]
            redis_key = f"{self.key_prefix}:{client_id}"
            val = redis_get(self.redis_host, self.redis_port, redis_key)
            if val is None:
                self._send_json(404, {"status": "not_found", "redis_key": redis_key})
            else:
                self._send_json(
                    200,
                    {
                        "status": "ok",
                        "client_id": client_id,
                        "redis_key": redis_key,
                        "key_base64": val,
                        "key_bytes": KEY_BYTES,
                    },
                )
            return

        self._send_json(404, {"status": "not_found", "path": path})

    def do_POST(self):
        parsed = urlparse(self.path)
        path = parsed.path

        if path == "/generate":
            body = self._read_json_body()
            if body is None:
                self._send_json(400, {"status": "error", "msg": "invalid json"})
                return
            client_id = str(body.get("client_id", "")).strip()
            if not client_id:
                client_id = generate_client_id()

            key_b64 = generate_key()
            redis_key = f"{self.key_prefix}:{client_id}"
            if redis_set(self.redis_host, self.redis_port, redis_key, key_b64):
                self._send_json(
                    200,
                    {
                        "status": "ok",
                        "client_id": client_id,
                        "redis_key": redis_key,
                        "key_base64": key_b64,
                        "key_bytes": KEY_BYTES,
                    },
                )
            else:
                self._send_json(500, {"status": "error", "msg": "redis SET failed"})
            return

        if path == "/heartbeat":
            if not self._check_token():
                self._send_json(
                    401, {"status": "unauthorized", "msg": "token required"}
                )
                return
            body = self._read_json_body()
            if body is None:
                self._send_json(400, {"status": "error", "msg": "invalid json"})
                return
            ip = str(body.get("ip", "")).strip()
            port = body.get("port", None)
            online = body.get("online", 0)
            if not ip or not port:
                self._send_json(400, {"status": "error", "msg": "ip and port required"})
                return
            try:
                port = int(port)
                if port <= 0 or port > 65535:
                    raise ValueError()
            except (ValueError, TypeError):
                self._send_json(400, {"status": "error", "msg": "invalid port"})
                return
            try:
                online = int(online)
                if online < 0:
                    raise ValueError()
            except (ValueError, TypeError):
                self._send_json(400, {"status": "error", "msg": "invalid online"})
                return

            ok_ip = redis_hset(
                self.redis_host, self.redis_port, self.server_addr_key, "ip", ip
            )
            ok_port = redis_hset(
                self.redis_host,
                self.redis_port,
                self.server_addr_key,
                "port",
                str(port),
            )
            ok_online = redis_hset(
                self.redis_host,
                self.redis_port,
                self.server_addr_key,
                "online",
                str(online),
            )
            if ok_ip and ok_port and ok_online:
                self._send_json(
                    200, {"status": "ok", "ip": ip, "port": port, "online": online}
                )
            else:
                self._send_json(500, {"status": "error", "msg": "redis HSET failed"})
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
    Handler.key_prefix = cfg.get("redis", "key_prefix", fallback="tiny:key")
    Handler.server_addr_key = cfg.get(
        "redis", "server_addr_key", fallback="tiny:server:info"
    )
    Handler.api_token = cfg.get("auth", "token", fallback="").strip()

    server = HTTPServer((http_host, http_port), Handler)
    print(
        f"[global] HTTP server on {http_host}:{http_port}"
        f"  redis={Handler.redis_host}:{Handler.redis_port}"
        f"  key_prefix={Handler.key_prefix}"
        f"  server_addr_key={Handler.server_addr_key}"
    )
    print(f"[global] auth token: {'yes' if Handler.api_token else 'NO (unprotected)'}")
    print(f"[global] endpoints:")
    print(f"  POST /generate    body={{client_id}}")
    print(f"  POST /heartbeat   body={{ip, port, online}}  (token required)")
    print(f"  GET  /key?client_id=xxx    (token required)")
    print(f"  GET  /server")
    print(f"  GET  /health")
    try:
        server.serve_forever()
    except KeyboardInterrupt:
        print("[global] stopped")
        server.server_close()


if __name__ == "__main__":
    main()
