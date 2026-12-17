#include "client.h"

#include "common/signals.h"
#include "config/config.h"
#include "net/endpoint.h"

#include <gflags/gflags.h>

#include <print>
#include <thread>

DEFINE_string(config, "config/config.client.ini", "config file path");

int main(int argc, char** argv) {
  gflags::ParseCommandLineFlags(&argc, &argv, true);

  tiny::common::ignore_signals();

  auto& cfg = tiny::config::Config::Instance();
  if(!cfg.Load(FLAGS_config)) {
    std::println(stderr, "config load failed: {}", FLAGS_config);
    return -1;
  }

  tiny::net::Endpoint endpoint;
  endpoint.ip = cfg.GetString("server", "ip", "");
  endpoint.port = cfg.GetInt("server", "port", 0);

  TinyClient client;
  if(!client.Init(endpoint)) {
    std::println(stderr, "client init failed");
    return -1;
  }
  client.Start();

  wait_signals();

  client.Close();
  return 0;
}