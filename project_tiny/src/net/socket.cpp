#include "net/socket.h"

#include <cerrno>
#include <fcntl.h>
#include <sys/socket.h>
#include <unistd.h>

#include <print>

Socket::Socket() {
}

Socket::~Socket() {
  if(m_fd >= 0) {
    ::close(m_fd);
    m_fd = -1;
  }
}

bool Socket::Init(const Endpoint& endpoint) {
  m_fd = ::socket(AF_INET, SOCK_DGRAM, 0);
  if(m_fd < 0) {
    std::println("[socket] socket failed: {}", errno);
    return false;
  }
  m_endpoint = endpoint;
  return true;
}

bool Socket::Bind() {
  auto ln = m_endpoint.SockaddrIn();
  auto ret = ::bind(m_fd, reinterpret_cast<sockaddr*>(&ln), sizeof(ln));
  if(ret < 0) {
    std::println("[socket] bind failed: {}", errno);
    return false;
  }
  std::println("[socket] listening on {}:{}", m_endpoint.ip, m_endpoint.port);
  return true;
}

bool Socket::SetOptions() {
  int opt = 1;
  auto ret = ::setsockopt(m_fd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));
  if(ret < 0) {
    std::println("[socket] SO_REUSEADDR failed: {}", errno);
    return false;
  }

  constexpr int BufSize = 4 * 1024 * 1024;
  ret = ::setsockopt(m_fd, SOL_SOCKET, SO_RCVBUF, &BufSize, sizeof(BufSize));
  if(ret < 0) {
    std::println("[socket] SO_RCVBUF failed: {}", errno);
    return false;
  }
  ret = ::setsockopt(m_fd, SOL_SOCKET, SO_SNDBUF, &BufSize, sizeof(BufSize));
  if(ret < 0) {
    std::println("[socket] SO_SNDBUF failed: {}", errno);
    return false;
  }

  auto flags = ::fcntl(m_fd, F_GETFL, 0);
  if(flags < 0) {
    std::println("[socket] fcntl(F_GETFL) failed: {}", errno);
    return false;
  }
  ret = ::fcntl(m_fd, F_SETFL, flags | O_NONBLOCK);
  if(ret < 0) {
    std::println("[socket] fcntl(O_NONBLOCK) failed: {}", errno);
    return false;
  }
  return true;
}