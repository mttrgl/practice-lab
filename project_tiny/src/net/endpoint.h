#pragma once

#include <arpa/inet.h>
#include <netinet/in.h>

#include <charconv>
#include <cstdint>
#include <expected>
#include <ranges>
#include <string>
#include <string_view>

struct Endpoint {
  std::string ip;
  uint16_t port;

  auto ToString() const -> std::string {
    return ip + ":" + std::to_string(port);
  }

  void FromSockaddrIn(const sockaddr_in& addr) {
    ip = inet_ntoa(addr.sin_addr);
    port = ntohs(addr.sin_port);
  }

  auto ToSockaddrIn() const -> sockaddr_in {
    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_port = htons(port);
    ::inet_pton(AF_INET, ip.c_str(), &addr.sin_addr);
    return addr;
  }
};

enum class EndpointResult { Success, InvalidAddr, InvalidIp, InvalidPort };

inline auto parse_ip_addr(std::string_view addr) -> std::expected<Endpoint, EndpointResult> {
  auto pos = addr.find(':');
  if(pos == std::string_view::npos) {
    return std::unexpected(EndpointResult::InvalidAddr);
  }

  auto ip = addr.substr(0, pos);
  auto ip_view = ip | std::views::split('.');
  if(std::ranges::distance(ip_view) != 4) {
    return std::unexpected(EndpointResult::InvalidIp);
  }
  for(auto&& part : ip_view) {
    auto dot = uint8_t{0};
    auto [ptr, ec] = std::from_chars(part.data(), part.data() + part.size(), dot);
    if(ec != std::errc{} || ptr != part.data() + part.size()) {
      return std::unexpected(EndpointResult::InvalidIp);
    }
  }

  auto port = uint16_t{0};
  auto [ptr, ec] = std::from_chars(addr.data() + pos + 1, addr.data() + addr.size(), port);
  if(ec != std::errc{} || ptr != addr.data() + addr.size()) {
    return std::unexpected(EndpointResult::InvalidPort);
  }
  return Endpoint(std::string(ip), port);
}