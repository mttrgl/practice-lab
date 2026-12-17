#include "client.h"

#include "common/crypto.h"
#include "http/http_client.h"
#include "net/endpoint.h"
#include "net/session.h"
#include "net/socket.h"

#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/poll.h>
#include <sys/socket.h>

#include <atomic>
#include <cerrno>
#include <chrono>
#include <cstring>
#include <expected>
#include <format>
#include <jthread>
#include <once_flag>
#include <print>
#include <string>

struct TinyClient::Impl {
  Endpoint m_global_addr;
  Endpoint m_remote;
  HttpClient& m_http = HttpClient::Instance();

  std::shared_ptr<Socket> m_socket;
  ClientSessionPtr m_session;

  std::string m_client_id;
  std::string m_symmetric_key;

  std::atomic<bool> m_connected{false};
  std::atomic<bool> m_running{false};
  std::once_flag m_start_once;
  std::jthread m_net_thread;

  bool Init(const Endpoint& remote) {
    m_remote = remote;

    m_socket = std::make_shared<Socket>(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if(!m_socket->Init(m_remote))
      return false;
    if(!m_socket->SetBufferSize())
      return false;
    if(!m_socket->SetNonBlocking())
      return false;

    return true;
  }

  bool Connect() {
    auto conv = static_cast<IUINT32>(
        std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch())
            .count());

    m_session = std::make_shared<Session>();
    if(!m_session->Init<ClientTag>(m_socket->Fd(), conv, m_remote)) {
      std::println("[client] session init failed");
      return false;
    }

    m_connected = true;
    std::println("[client] connected to {}:{} conv={}", m_remote.ip, m_remote.port, conv);
    return true;
  }

  void Run() {
    if(!Connect()) {
      std::println("[client] connect failed");
      return;
    }
    while(m_running.load(std::memory_order_relaxed)) {
      m_session->Update(kcp_now_ms());
    }
  }
};

TinyClient::TinyClient()
    : m_impl(std::make_unique<Impl>()) {
}

TinyClient::~TinyClient() = default;

bool TinyClient::Init(const Endpoint& remote) {
  return m_impl->Init(remote);
}

void TinyClient::Start() {
  std::call_once(m_impl->m_start_once, [this]() {
    m_impl->m_running.store(true, std::memory_order_relaxed);
    m_impl->m_net_thread = std::jthread([this]() {
      m_impl->Run();
    });
  });
}

void TinyClient::Close() {
  m_impl->m_running.store(false, std::memory_order_relaxed);
  if(m_impl->m_net_thread.joinable()) {
    m_impl->m_net_thread.join();
  }
}