#!/bin/bash
set -eu

cd "$(dirname "$0")"

BUILD_DIR="build"

ensure_deps() {
    local missing=""

    dpkg -s libssl-dev            >/dev/null 2>&1 || missing="$missing libssl-dev"
    dpkg -s libcurl4-openssl-dev  >/dev/null 2>&1 || missing="$missing libcurl4-openssl-dev"
    dpkg -s libhiredis-dev        >/dev/null 2>&1 || missing="$missing libhiredis-dev"

    if [ -z "$missing" ]; then
        echo "[deps] OK  openssl=$(pkg-config --modversion openssl 2>/dev/null || echo ?)  curl=$(pkg-config --modversion libcurl 2>/dev/null || echo ?)  hiredis=$(ls /usr/include/hiredis/hiredis.h >/dev/null 2>&1 && echo ok || echo ?)"
        return
    fi

    echo "[deps] 缺失:${missing} — 正在自动安装..."
    if [ "$(id -u)" -eq 0 ]; then
        apt-get update -qq && apt-get install -y $missing
    else
        sudo apt-get update -qq && sudo apt-get install -y $missing
    fi
    echo "[deps] 安装完成。"
}

usage() {
    cat <<EOF
用法: $0 <release|debug|reset|clean|help>

  release   Release 构建（-O3 -DNDEBUG）
  debug     Debug 构建（-g -O0）
  reset     重置 CMake 缓存，保留 _deps 源码
  clean     彻底删除 build 目录

依赖: curl + hiredis + OpenSSL（系统，自动安装）, kcp（FetchContent）
EOF
}

BUILD_TYPE=""
case "${1:-}" in
    reset|--reset)
        if [ -d "$BUILD_DIR" ]; then
            find "$BUILD_DIR" -mindepth 1 -maxdepth 1 -not -name '_deps' -exec rm -rf {} +
            find "$BUILD_DIR/_deps" -mindepth 1 -maxdepth 1 -not -name '*-src' -exec rm -rf {} + 2>/dev/null || true
            echo "已重置（保留 _deps 源码）。"
        else
            echo "$BUILD_DIR 不存在，无需重置。"
        fi
        exit 0 ;;
    clean|--clean)
        rm -rf "$BUILD_DIR"
        echo "已清理整个 $BUILD_DIR 目录。"
        exit 0 ;;
    help|--help|-h) usage; exit 0 ;;
    release|rel)  BUILD_TYPE="Release" ;;
    debug|dbg)    BUILD_TYPE="Debug" ;;
    *) usage; exit 1 ;;
esac

ensure_deps

mkdir -p "$BUILD_DIR"
cd "$BUILD_DIR"

if [ -f CMakeCache.txt ]; then
    cached=$(grep '^CMAKE_BUILD_TYPE:' CMakeCache.txt 2>/dev/null | cut -d= -f2 || true)
    if [ "$cached" != "$BUILD_TYPE" ]; then
        echo "[cmake] 构建类型变更: ${cached:-无} → $BUILD_TYPE，清除缓存..."
        find . -maxdepth 1 -not -name '_deps' -not -name '.' -exec rm -rf {} +
        find _deps -maxdepth 1 -not -name '*-src' -exec rm -rf {} + 2>/dev/null || true
    fi
fi

if [ ! -f CMakeCache.txt ]; then
    echo "[cmake] configure ($BUILD_TYPE)"
    cmake .. -DCMAKE_BUILD_TYPE="$BUILD_TYPE" -DCMAKE_EXPORT_COMPILE_COMMANDS=ON
fi

echo "[cmake] build ($BUILD_TYPE)"
cmake --build . -j"$(nproc)"