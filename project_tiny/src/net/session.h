#pragma once

#include "ikcp.h"
#include "net/socket.h"

#include <arpa/inet.h>
#include <netinet/in.h>

#include <format>
#include <memory>
#include <string>

struct ServerTag {};
struct ClientTag {};

constexpr unsigned int SessionTimeoutMs = 60000;

IUINT32 kcp_now_ms();

class SessionBase {
public:
  int m_fd{-1};
  sockaddr_in m_peer{};

  int Fd() const {
    return m_fd;
  }
  const sockaddr_in& Peer() const {
    return m_peer;
  }
};

class Session : public SessionBase {
public:
  explicit Session();
  ~Session();
  Session(const Session&) = delete;
  Session& operator=(const Session&) = delete;

  auto Conv() const {
    return m_conv;
  }

  auto PeerInfo() const -> std::string {
    char ip_str[INET_ADDRSTRLEN]{};
    ::inet_ntop(AF_INET, &m_peer.sin_addr, ip_str, sizeof(ip_str));
    return std::format("{}:{}", ip_str, ntohs(m_peer.sin_port));
  }

  auto Timeout(IUINT32 now_ms) const {
    return (now_ms - m_last_recv_ms) > SessionTimeoutMs;
  }

  template <typename Tag> bool Init(int fd, IUINT32 conv, sockaddr_in peer);

  void Update(IUINT32 now_ms);
  int Input(const char* data, size_t len);
  int Send(const char* data, size_t len);
  int Recv(char* buf, size_t buf_size);

private:
  IUINT32 m_last_recv_ms{0};
  IUINT32 m_conv{0};
  ikcpcb* m_kcp{nullptr};
};

using ServerSessionPtr = std::shared_ptr<Session>;
using ClientSessionPtr = std::shared_ptr<Session>;