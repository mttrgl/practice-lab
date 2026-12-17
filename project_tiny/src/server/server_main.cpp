#include "server.h"

#include "common/signals.h"
#include "config/config.h"
#include "net/endpoint.h"

#include <gflags/gflags.h>

#include <print>

DEFINE_string(config, "config/config.server.ini", "config file path");

int main(int argc, char** argv) {
  gflags::ParseCommandLineFlags(&argc, &argv, true);

  ignore_signals();

  auto& cfg = Config::Instance();
  if(!cfg.Load(FLAGS_config)) {
    std::println(stderr, "config load failed: {}", FLAGS_config);
    return -1;
  }

  Endpoint endpoint;
  endpoint.ip = cfg.GetString("server", "ip", "");
  endpoint.port = cfg.GetInt("server", "port", 0);

  TinyServer server(endpoint);
  if(!server.Init()) {
    std::println(stderr, "server init failed");
    return -4;
  }
  server.Start();

  wait_signals();

  server.Stop();
  return 0;
}