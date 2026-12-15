#include "common/common.h"
#include "common/path.h"
#include "config/config.h"
#include "server.h"

#include <gflags/gflags.h>

#include <print>

DEFINE_string(config, "config/config.server.ini", "config file path");

int main(int argc, char** argv) {
  gflags::ParseCommandLineFlags(&argc, &argv, true);

  auto cfg_path = resolve_config_path(FLAGS_config);
  if(!cfg_path) {
    std::println(stderr, "config not found: {}", FLAGS_config);
    return -1;
  }
  std::println("[server] config: {}", cfg_path->string());

  Config cfg;
  if(!cfg.Load(cfg_path->string())) {
    std::println(stderr, "config load failed: {}", cfg_path->string());
    return -1;
  }

  std::string listen_addr;
  if(argc > 1) {
    listen_addr = argv[1];
  }
  if(listen_addr.empty()) {
    listen_addr = cfg.GetString("kcp", "listen", "");
  }
  if(listen_addr.empty()) {
    std::println(stderr, "no listen address specified (argv[1] or [kcp] listen in config)");
    return -2;
  }

  auto kcp_endpoint = parse_ip_addr(listen_addr);
  if(!kcp_endpoint) {
    std::println(stderr, "parse kcp address failed: {}", listen_addr);
    return -3;
  }

  RedisConfig redis_cfg;
  redis_cfg.host = cfg.GetString("redis", "host", "127.0.0.1");
  redis_cfg.port = cfg.GetInt("redis", "port", 6379);

  if(!ignore_signals()) {
    std::println(stderr, "ignore_signals failed");
    return -4;
  }

  auto redis = std::make_shared<RedisClient>();
  auto ret = redis->Connect(redis_cfg);
  if(!ret) {
    std::println("[server] redis connect failed (continue without redis): {}", static_cast<int>(ret.error()));
    redis.reset();
  } else {
    std::println("[server] redis connected to {}:{}", redis_cfg.host, redis_cfg.port);
  }

  TinyServer server(*kcp_endpoint);
  if(redis)
    server.SetRedis(redis);

  if(redis) {
    auto key_ret = server.LoadSymKey();
    if(!key_ret) {
      std::println("[server] warn: symkey load failed: {} (running without encryption)", key_ret.error());
    }
  }

  if(!server.Init()) {
    std::println(stderr, "server Init failed");
    return -5;
  }
  server.Start();

  wait_signals();
  server.Stop();

  std::println("server stopped");
  return 0;
}