#pragma once

#include "net/endpoint.h"
#include "net/session.h"

#include <cstdint>
#include <expected>
#include <memory>
#include <string>

class TinyClient {
public:
  TinyClient();
  ~TinyClient();
  TinyClient(const TinyClient&) = delete;
  TinyClient& operator=(const TinyClient&) = delete;

  bool Connect(const Endpoint& remote);
  void Close();

  auto SendRecv(std::string_view req, uint32_t timeout_ms) -> std::expected<std::string, std::string>;

private:
  std::unique_ptr<Socket> m_socket;
  ClientSessionPtr m_session;
  sockaddr_in m_remote{};
  bool m_connected{false};
  std::string m_symmetric_key;
};