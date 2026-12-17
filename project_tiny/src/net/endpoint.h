#pragma once

#include <arpa/inet.h>
#include <netinet/in.h>

#include <cstdint>
#include <string>
#include <string_view>

namespace tiny::net {

struct Endpoint {
  bool valid{true};
  uint16_t port{0};
  std::string ip{};
  sockaddr_in addr{};

  Endpoint(std::string_view s, uint16_t t)
      : ip(s),
        port(t) {
    addr.sin_family = AF_INET;
    addr.sin_port = htons(t);
    if(::inet_pton(AF_INET, s.data(), &addr.sin_addr) != 1) {
      valid = false;
    }
  }

  explicit Endpoint(const sockaddr_in& in)
      : addr(in) {
    char buf[INET_ADDRSTRLEN] = {0};
    if(::inet_ntop(AF_INET, &in.sin_addr, buf, sizeof(buf)) == nullptr) {
      valid = false;
    } else {
      ip = buf;
    }
    port = ::ntohs(in.sin_port);
  }

  auto ToString() const -> std::string { return ip + ":" + std::to_string(port); }
};

} // namespace tiny::net