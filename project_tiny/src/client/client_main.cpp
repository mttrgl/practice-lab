#include "client.h"
#include "common/path.h"
#include "config/config.h"

#include <gflags/gflags.h>

#include <print>

DEFINE_string(config, "config/config.client.ini", "config file path");

int main(int argc, char** argv) {
  gflags::ParseCommandLineFlags(&argc, &argv, true);

  auto cfg_path = resolve_config_path(FLAGS_config);
  if(!cfg_path) {
    std::println(stderr, "config not found: {}", FLAGS_config);
    return -1;
  }
  std::println("[client] config: {}", cfg_path->string());

  Config cfg;
  if(!cfg.Load(cfg_path->string())) {
    std::println(stderr, "config load failed: {}", cfg_path->string());
    return -1;
  }

  std::string server_addr;
  std::string command;
  int positional = 0;
  for(int i = 1; i < argc; ++i) {
    if(positional == 0) {
      server_addr = argv[i];
      positional++;
    } else if(positional == 1) {
      command = argv[i];
      break;
    }
  }
  if(server_addr.empty()) {
    server_addr = cfg.GetString("kcp", "server", "");
  }
  if(server_addr.empty() || command.empty()) {
    std::println(stderr, "usage: tiny_client [--config <ini>] [server_ip:port] <command>");
    std::println(stderr, "  server_addr default from config [kcp] server");
    return -2;
  }

  auto endpoint = parse_ip_addr(server_addr);
  if(!endpoint) {
    std::println(stderr, "parse server address failed: {}", server_addr);
    return -3;
  }

  TinyClient client;

  if(!client.Connect(endpoint.value())) {
    std::println(stderr, "client connect failed");
    return -4;
  }

  auto resp = client.SendRecv(command, 5000);
  if(!resp) {
    std::println(stderr, "SendRecv failed: {}", resp.error());
    return -5;
  }

  std::println("[client] response: {}", *resp);
  client.Close();
  return 0;
}