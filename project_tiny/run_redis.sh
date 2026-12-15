#!/bin/bash
set -eu

cd "$(dirname "$0")"

usage() {
    cat <<EOF
用法: $0 <up|down|logs|cli|reset>

  up       启动 Redis 容器
  down     停止并删除容器
  logs     查看 Redis 日志
  cli      进入 redis-cli
  reset    停止 + 删除数据卷（清空数据）
EOF
}

case "${1:-}" in
    up)
        docker compose up -d
        echo "[redis] 启动中..."
        sleep 1
        docker compose ps
        echo ""
        echo "[redis] 测试连接:"
        docker compose exec redis redis-cli ping
        ;;
    down)
        docker compose down
        ;;
    logs)
        docker compose logs -f redis
        ;;
    cli)
        docker compose exec redis redis-cli
        ;;
    reset)
        docker compose down -v
        echo "[redis] 数据已清空"
        ;;
    *)
        usage; exit 1 ;;
esac