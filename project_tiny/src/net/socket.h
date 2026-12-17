#pragma once

#include <memory>
#include <string>

namespace tiny::net {
class Socket;
using SocketPtr = std::shared_ptr<Socket>;

struct Endpoint;
class Socket {
public:
  Socket(int fd, const Endpoint& endpoint) noexcept;
  Socket(int family, int type, int protocol = 0) noexcept;

  Socket(Socket&& other) noexcept;
  Socket& operator=(Socket&& other) noexcept;
  ~Socket() noexcept;

  Socket(const Socket&) = delete;
  Socket& operator=(const Socket&) = delete;

  int Fd() const;
  auto ToString() const -> std::string;

  bool Init(const Endpoint& endpoint);
  bool Bind();
  bool Listen();
  bool Connect();
  auto Accept() -> SocketPtr;

  bool SetBufferSize();
  bool SetNonBlocking();

private:
  struct Impl;
  std::unique_ptr<Impl> m_impl;
};

} // namespace tiny::net
