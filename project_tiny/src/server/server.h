#pragma once

#include "net/endpoint.h"
#include "net/session.h"
#include "redis/redis_client.h"

#include <atomic>
#include <condition_variable>
#include <cstdint>
#include <expected>
#include <flat_map>
#include <memory>
#include <mutex>
#include <queue>
#include <shared_mutex>
#include <string>
#include <thread>

using PeerKey = uint64_t;

struct TinyMessage {
  IUINT32 session_id;
  std::string data;
};
using TinyMessagePtr = std::unique_ptr<TinyMessage>;

class TinyServer {
public:
  explicit TinyServer(const Endpoint& endpoint);
  ~TinyServer();

  TinyServer(const TinyServer&) = delete;
  TinyServer& operator=(const TinyServer&) = delete;

  void SetRedis(std::shared_ptr<RedisClient> redis) {
    m_redis = std::move(redis);
  }

  auto LoadSymmetricKey() -> std::expected<void, std::string>;

  bool Init();
  void Start();
  void Stop();

private:
  void DispatchLoop();
  void NetLoop();

  auto CreateSession(IUINT32 conv, const sockaddr_in& peer) -> ServerSessionPtr;
  auto GetSession(IUINT32 conv) -> ServerSessionPtr;
  void UpdateSessions(IUINT32 now_ms);
  void CleanupTimeout(IUINT32 now_ms);

  void HandleMessage(ServerSessionPtr session, std::string_view data);

  void SendEncrypted(ServerSessionPtr session, std::string_view plaintext);

private:
  static constexpr size_t RecvBufSize = 2048;

  Endpoint m_endpoint;
  std::shared_ptr<Socket> m_socket;

  std::shared_mutex m_sessions_lock;
  std::flat_map<IUINT32, ServerSessionPtr> m_sessions;

  std::mutex m_peer_conv_lock;
  std::flat_map<PeerKey, IUINT32> m_peer_conv_map;

  std::mutex m_recv_queue_lock;
  std::condition_variable m_recv_queue_cv;
  std::queue<TinyMessagePtr> m_recv_queue;

  std::shared_ptr<RedisClient> m_redis;
  std::string m_symmetric_key;

  std::atomic<bool> m_dispatch_running{false};
  std::jthread m_dispatch_thread;

  std::atomic<bool> m_net_running{false};
  std::jthread m_net_thread;

  std::once_flag m_start_once;
};

PeerKey make_peer_key(const sockaddr_in& peer);