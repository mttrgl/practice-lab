#pragma once

#include <memory>

struct Endpoint;

class TinyClient {
public:
  TinyClient();
  ~TinyClient();
  TinyClient(const TinyClient&) = delete;
  TinyClient& operator=(const TinyClient&) = delete;

  bool Init(const Endpoint& remote);
  void Start();
  void Close();

private:
  struct Impl;
  std::unique_ptr<Impl> m_impl;
};