#include "net/socket.h"
#include "net/endpoint.h"
#include "utils/scoped_fd.h"

#include <arpa/inet.h>
#include <fcntl.h>
#include <sys/socket.h>
#include <unistd.h>

#include <cerrno>
#include <format>
#include <print>

struct Socket::Impl {
  int family{-1};
  int type{-1};
  int protocol{-1};
  utils::scoped_fd fd;
  Endpoint endpoint;

  explicit Impl(int fd, const Endpoint& endpoint) noexcept
      : fd(fd),
        endpoint(endpoint) {
  }

  Impl(int family, int type, int protocol) noexcept
      : family(family),
        type(type),
        protocol(protocol) {
  }
};

Socket::Socket(int fd, const Endpoint& endpoint) noexcept
    : m_impl(std::make_unique<Impl>(fd, endpoint)) {
}

Socket::Socket(int family, int type, int protocol) noexcept
    : m_impl(std::make_unique<Impl>(family, type, protocol)) {
}

Socket::Socket(Socket&& other) noexcept
    : m_impl(std::move(other.m_impl)) {
  other.m_impl = nullptr;
}

Socket& Socket::operator=(Socket&& other) noexcept {
  if(this == &other) {
    return *this;
  }

  m_impl = std::move(other.m_impl);
  other.m_impl = nullptr;
  return *this;
}

Socket::~Socket() noexcept = default;

int Socket::Fd() const {
  if(m_impl == nullptr) {
    return -1;
  }
  return m_impl->fd.get();
}

auto Socket::ToString() const -> std::string {
  if(m_impl == nullptr) {
    return "invalid socket";
  }

  return std::format("fd: {}, family: {}, type: {}, protocol: {}, endpoint: {}", m_impl->fd.get(), m_impl->family,
                     m_impl->type, m_impl->protocol, m_impl->endpoint.ToString());
}

bool Socket::Init(const Endpoint& endpoint) {
  if(m_impl == nullptr) {
    return false;
  }

  auto fd = ::socket(m_impl->family, m_impl->type, m_impl->protocol);
  if(fd < 0) {
    std::println("[socket] socket failed: {}", errno);
    return false;
  }

  m_impl->fd.set(fd);
  m_impl->endpoint = endpoint;
  return true;
}

bool Socket::Bind() {
  if(m_impl == nullptr) {
    return false;
  }

  int opt = 1;
  auto ret = ::setsockopt(m_impl->fd.get(), SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));
  if(ret < 0) {
    std::println("[socket] SO_REUSEADDR failed: {}", errno);
    return false;
  }

  auto ln = m_impl->endpoint.ToSockaddrIn();
  ret = ::bind(m_impl->fd.get(), reinterpret_cast<sockaddr*>(&ln), sizeof(ln));
  if(ret < 0) {
    std::println("[socket] bind failed: {}", errno);
    return false;
  }
  return true;
}

bool Socket::Listen() {
  if(m_impl == nullptr) {
    return false;
  }

  auto ret = ::listen(m_impl->fd.get(), 2048);
  if(ret < 0) {
    std::println("[socket] listen failed: {}", errno);
    return false;
  }
  return true;
}

auto Socket::Accept() -> SocketPtr {
  if(m_impl == nullptr) {
    return nullptr;
  }

  sockaddr_in addr{};
  socklen_t len = sizeof(addr);
  auto new_fd = ::accept(m_impl->fd.get(), reinterpret_cast<sockaddr*>(&addr), &len);
  if(new_fd < 0) {
    std::println("[socket] accept failed: {}", errno);
    return nullptr;
  }

  Endpoint endpoint;
  endpoint.ip = inet_ntoa(addr.sin_addr);
  endpoint.port = ntohs(addr.sin_port);

  auto sock = std::make_unique<Socket>(new_fd, endpoint);
  if(!sock->SetBufferSize()) {
    return nullptr;
  }
  if(!sock->SetNonBlocking()) {
    return nullptr;
  }
  return sock;
}

bool Socket::Connect() {
  if(m_impl == nullptr) {
    return false;
  }

  auto addr = m_impl->endpoint.ToSockaddrIn();
  auto ret = ::connect(m_impl->fd.get(), reinterpret_cast<sockaddr*>(&addr), sizeof(addr));
  if(ret < 0) {
    std::println("[socket] connect failed: {}", errno);
    return false;
  }
  return true;
}

bool Socket::SetBufferSize() {
  if(m_impl == nullptr) {
    return false;
  }

  constexpr int DefaultBufferSize = 4 * 1024 * 1024;

  auto ret = ::setsockopt(m_impl->fd.get(), SOL_SOCKET, SO_RCVBUF, &DefaultBufferSize, sizeof(DefaultBufferSize));
  if(ret < 0) {
    std::println("[socket] SO_RCVBUF failed: {}", errno);
    return false;
  }
  ret = ::setsockopt(m_impl->fd.get(), SOL_SOCKET, SO_SNDBUF, &DefaultBufferSize, sizeof(DefaultBufferSize));
  if(ret < 0) {
    std::println("[socket] SO_SNDBUF failed: {}", errno);
    return false;
  }
  return true;
}

bool Socket::SetNonBlocking() {
  if(m_impl == nullptr) {
    return false;
  }

  auto flags = ::fcntl(m_impl->fd.get(), F_GETFL, 0);
  if(flags < 0) {
    std::println("[socket] fcntl(F_GETFL) failed: {}", errno);
    return false;
  }
  auto ret = ::fcntl(m_impl->fd.get(), F_SETFL, flags | O_NONBLOCK);
  if(ret < 0) {
    std::println("[socket] fcntl(O_NONBLOCK) failed: {}", errno);
    return false;
  }
  return true;
}