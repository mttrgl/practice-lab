#include "server.h"

#include "common/crypto.h"
#include "net/endpoint.h"
#include "net/session.h"
#include "net/socket.h"

#include <netinet/in.h>
#include <sys/poll.h>
#include <sys/socket.h>

#include <array>
#include <atomic>
#include <cerrno>
#include <condition_variable>
#include <cstdint>
#include <expected>
#include <flat_map>
#include <format>
#include <jthread>
#include <memory>
#include <mutex>
#include <once_flag>
#include <print>
#include <queue>
#include <shared_mutex>
#include <string>
#include <vector>

namespace {

using PeerKey = uint64_t;

struct TinyMessage {
  IUINT32 session_id;
  std::string data;
};
using TinyMessagePtr = std::unique_ptr<TinyMessage>;

constexpr uint32_t PollTimeoutMs = 10;
constexpr size_t RecvBufSize = 2048;

PeerKey make_peer_key(const sockaddr_in& peer) {
  uint32_t ip = ntohl(peer.sin_addr.s_addr);
  uint16_t port = ntohs(peer.sin_port);
  return (static_cast<uint64_t>(ip) << 16) | port;
}

} // namespace

struct TinyServer::Impl {
  Endpoint m_endpoint;
  std::shared_ptr<Socket> m_socket;

  std::shared_mutex m_sessions_lock;
  std::flat_map<IUINT32, ServerSessionPtr> m_sessions;

  std::mutex m_peer_conv_lock;
  std::flat_map<PeerKey, IUINT32> m_peer_conv_map;

  std::mutex m_recv_queue_lock;
  std::condition_variable m_recv_queue_cv;
  std::queue<TinyMessagePtr> m_recv_queue;

  std::string m_symmetric_key;

  std::atomic<bool> m_dispatch_running{false};
  std::jthread m_dispatch_thread;

  std::atomic<bool> m_net_running{false};
  std::jthread m_net_thread;

  std::once_flag m_start_once;

  explicit Impl(const Endpoint& endpoint)
      : m_endpoint(endpoint) {
  }

  bool InitSocket() {
    m_socket = std::make_shared<Socket>(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if(!m_socket->Init(m_endpoint))
      return false;
    if(!m_socket->Bind())
      return false;
    if(!m_socket->SetBufferSize())
      return false;
    return true;
  }

  void Start() {
    std::println("[server] start on {}", m_endpoint.ToString());

    std::call_once(m_start_once, [this]() {
      m_dispatch_running.store(true, std::memory_order_relaxed);
      m_dispatch_thread = std::jthread([this]() {
        DispatchLoop();
      });
      m_net_running.store(true, std::memory_order_relaxed);
      m_net_thread = std::jthread([this]() {
        NetLoop();
      });
    });
  }

  void Stop() {
    m_net_running.store(false, std::memory_order_relaxed);
    if(m_net_thread.joinable())
      m_net_thread.join();

    m_dispatch_running.store(false, std::memory_order_relaxed);
    m_recv_queue_cv.notify_all();
    if(m_dispatch_thread.joinable())
      m_dispatch_thread.join();
  }

  auto CreateSession(IUINT32 conv, const sockaddr_in& peer) -> ServerSessionPtr {
    auto key = make_peer_key(peer);
    {
      std::lock_guard lock(m_peer_conv_lock);
      if(m_peer_conv_map.contains(key))
        return nullptr;
      m_peer_conv_map.emplace(key, conv);
    }

    auto session = std::make_shared<Session>();
    if(!session->Init<ServerTag>(m_socket->Fd(), conv, peer)) {
      std::lock_guard lock(m_peer_conv_lock);
      m_peer_conv_map.erase(key);
      return nullptr;
    }

    {
      std::unique_lock lock(m_sessions_lock);
      m_sessions.emplace(conv, session);
    }
    return session;
  }

  auto GetSession(IUINT32 conv) -> ServerSessionPtr {
    std::shared_lock lock(m_sessions_lock);
    auto it = m_sessions.find(conv);
    return it != m_sessions.end() ? it->second : nullptr;
  }

  void UpdateSessions(IUINT32 now_ms) {
    std::shared_lock lock(m_sessions_lock);
    for(auto&& [_, s] : m_sessions)
      s->Update(now_ms);
  }

  void CleanupTimeout(IUINT32 now_ms) {
    std::vector<std::pair<IUINT32, PeerKey>> removed;
    {
      std::unique_lock lock(m_sessions_lock);
      std::erase_if(m_sessions, [&](const auto& kv) {
        if(!kv.second->Timeout(now_ms))
          return false;
        auto peer = kv.second->Peer();
        removed.emplace_back(kv.first, make_peer_key(peer));
        std::println("[server] session {} timeout, removed. total: {}", kv.first, m_sessions.size() - 1);
        return true;
      });
    }
    if(!removed.empty()) {
      std::lock_guard lock(m_peer_conv_lock);
      for(auto& [conv, key] : removed)
        m_peer_conv_map.erase(key);
    }
  }

  void SendEncrypted(ServerSessionPtr session, std::string_view plaintext) {
    if(m_symmetric_key.empty()) {
      session->Send(plaintext.data(), plaintext.size());
      return;
    }
    auto enc = xor_crypt(plaintext, m_symmetric_key);
    session->Send(enc.data(), enc.size());
  }

  void HandleMessage(ServerSessionPtr session, std::string_view data) {
    std::string plain;
    if(!m_symmetric_key.empty())
      plain = xor_crypt(data, m_symmetric_key);
    else
      plain = data;

    std::println("[server] recv from {}: {}", session->PeerInfo(), plain);

    if(plain.starts_with("PING")) {
      SendEncrypted(session, "PONG");
    } else {
      SendEncrypted(session, plain);
    }
  }

  void DispatchLoop() {
    std::println("[server] dispatch loop running...");
    while(m_dispatch_running.load(std::memory_order_relaxed)) {
      std::vector<TinyMessagePtr> batch;
      {
        std::unique_lock lock(m_recv_queue_lock);
        m_recv_queue_cv.wait(lock, [this]() {
          return !m_recv_queue.empty() || !m_dispatch_running.load(std::memory_order_relaxed);
        });
        if(!m_dispatch_running.load(std::memory_order_relaxed))
          break;
        while(!m_recv_queue.empty()) {
          batch.push_back(std::move(m_recv_queue.front()));
          m_recv_queue.pop();
        }
      }
      for(auto& msg : batch) {
        auto session = GetSession(msg->session_id);
        if(!session)
          continue;
        HandleMessage(session, msg->data);
      }
    }
  }

  void NetLoop() {
    auto raw_buf = std::array<char, RecvBufSize>{};
    auto recv_buf = std::array<char, RecvBufSize>{};
    auto pfd = pollfd{m_socket->Fd(), POLLIN, 0};

    while(m_net_running.load(std::memory_order_relaxed)) {
      auto ret = ::poll(&pfd, 1, PollTimeoutMs);
      if(ret < 0) {
        if(errno == EINTR)
          continue;
        std::println("[server] poll failed: {}", errno);
        break;
      }

      auto now = kcp_now_ms();

      if(pfd.revents & POLLIN) {
        while(true) {
          sockaddr_in peer{};
          socklen_t peer_len = sizeof(peer);
          auto n = ::recvfrom(m_socket->Fd(), raw_buf.data(), raw_buf.size(), 0, reinterpret_cast<sockaddr*>(&peer),
                              &peer_len);
          if(n < 0) {
            if(errno == EAGAIN || errno == EWOULDBLOCK || errno == EINTR)
              break;
            std::println("[server] recvfrom failed: {}", errno);
            break;
          }
          if(n == 0)
            continue;

          auto conv = ikcp_getconv(static_cast<void*>(raw_buf.data()));
          auto session = GetSession(conv);
          if(!session) {
            session = CreateSession(conv, peer);
            if(session)
              std::println("[server] new session conv={} peer={}", conv, session->PeerInfo());
          }
          if(!session)
            continue;

          session->Input(raw_buf.data(), static_cast<size_t>(n));

          while(true) {
            auto recv_n = session->Recv(recv_buf.data(), recv_buf.size());
            if(recv_n <= 0)
              break;
            auto msg = std::make_unique<TinyMessage>();
            msg->session_id = conv;
            msg->data.assign(recv_buf.data(), static_cast<size_t>(recv_n));
            {
              std::lock_guard qlock(m_recv_queue_lock);
              m_recv_queue.push(std::move(msg));
            }
            m_recv_queue_cv.notify_one();
          }
        }
      }

      UpdateSessions(now);
      CleanupTimeout(now);
    }
  }
};

TinyServer::TinyServer(const Endpoint& endpoint)
    : m_impl(std::make_unique<Impl>(endpoint)) {
}

TinyServer::~TinyServer() = default;

void TinyServer::Start() {
  if(!m_impl->InitSocket()) {
    std::println(stderr, "[server] socket init failed");
    return;
  }
  m_impl->Start();
}

void TinyServer::Stop() {
  m_impl->Stop();
}