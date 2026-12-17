#pragma once

#include <cstdint>
#include <memory>

struct Endpoint;

class TinyServer {
public:
  explicit TinyServer(const Endpoint& endpoint);
  ~TinyServer();

  TinyServer(const TinyServer&) = delete;
  TinyServer& operator=(const TinyServer&) = delete;

  bool Init();
  void Start();
  void Stop();

private:
  struct Impl;
  std::unique_ptr<Impl> m_impl;
};