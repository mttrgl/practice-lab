#pragma once

#include "net/endpoint.h"

#include <concepts>
#include <memory>

class Socket {
public:
  Socket();
  ~Socket();
  Socket(const Socket&) = delete;
  Socket& operator=(const Socket&) = delete;

  auto Fd() const {
    return m_fd;
  }

  bool Init(const Endpoint& endpoint);
  bool Bind();
  bool SetOptions();

private:
  int m_fd{-1};
  Endpoint m_endpoint;
};

struct ServerTag {};
struct ClientTag {};

template <typename Tag>
concept IsServerTag = std::is_same_v<Tag, ServerTag>;
template <typename Tag>
concept IsClientTag = std::is_same_v<Tag, ClientTag>;
template <typename Tag>
concept SessionTag = IsServerTag<Tag> || IsClientTag<Tag>;