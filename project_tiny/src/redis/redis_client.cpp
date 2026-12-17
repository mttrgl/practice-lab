#include "redis/redis_client.h"

#include <hiredis/hiredis.h>

#include <expected>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace {

auto check_ctx(redisContext* ctx) -> bool {
  return ctx != nullptr && ctx->err == 0;
}

auto make_error_msg(RedisError e) -> std::string_view {
  switch(e) {
  case RedisError::ConnectFailed:
    return "connect failed";
  case RedisError::AuthFailed:
    return "auth failed";
  case RedisError::CommandFailed:
    return "command failed";
  case RedisError::NullReply:
    return "null reply";
  }
  return "unknown";
}

} // namespace

struct RedisClient::Impl {
  redisContext* ctx{nullptr};

  ~Impl() {
    if(ctx) {
      redisFree(ctx);
      ctx = nullptr;
    }
  }
};

RedisClient::RedisClient()
    : m_impl(std::make_unique<Impl>()) {
}

RedisClient::~RedisClient() = default;

void RedisClient::Disconnect() {
  if(m_impl->ctx) {
    redisFree(m_impl->ctx);
    m_impl->ctx = nullptr;
  }
}

bool RedisClient::Connected() const {
  return check_ctx(m_impl->ctx);
}

auto RedisClient::Connect(std::string_view host, int port, std::string_view password)
    -> std::expected<void, RedisError> {
  Disconnect();

  auto host_str = std::string(host);
  m_impl->ctx = redisConnect(host_str.c_str(), port);
  if(!m_impl->ctx || m_impl->ctx->err) {
    std::println("[redis] connect {}:{} failed: {}", host, port, m_impl->ctx ? m_impl->ctx->errstr : "null ctx");
    Disconnect();
    return std::unexpected(RedisError::ConnectFailed);
  }

  if(!password.empty()) {
    auto pw = std::string(password);
    auto* reply = static_cast<redisReply*>(redisCommand(m_impl->ctx, "AUTH %s", pw.c_str()));
    if(!reply || reply->type == REDIS_REPLY_ERROR) {
      std::println("[redis] auth failed");
      freeReplyObject(reply);
      Disconnect();
      return std::unexpected(RedisError::AuthFailed);
    }
    freeReplyObject(reply);
  }

  std::println("[redis] connected {}:{}", host, port);
  return {};
}

auto RedisClient::Ping() -> std::expected<std::string, RedisError> {
  if(!check_ctx(m_impl->ctx))
    return std::unexpected(RedisError::CommandFailed);
  auto* reply = static_cast<redisReply*>(redisCommand(m_impl->ctx, "PING"));
  if(!reply)
    return std::unexpected(RedisError::CommandFailed);
  if(reply->type != REDIS_REPLY_STATUS) {
    freeReplyObject(reply);
    return std::unexpected(RedisError::CommandFailed);
  }
  auto result = std::string(reply->str, reply->len);
  freeReplyObject(reply);
  return result;
}

auto RedisClient::Set(std::string_view key, std::string_view value) -> std::expected<void, RedisError> {
  if(!check_ctx(m_impl->ctx))
    return std::unexpected(RedisError::CommandFailed);
  auto* reply = static_cast<redisReply*>(
      redisCommand(m_impl->ctx, "SET %b %b", key.data(), key.size(), value.data(), value.size()));
  if(!reply || reply->type != REDIS_REPLY_STATUS) {
    freeReplyObject(reply);
    return std::unexpected(RedisError::CommandFailed);
  }
  freeReplyObject(reply);
  return {};
}

auto RedisClient::Get(std::string_view key) -> std::expected<std::optional<std::string>, RedisError> {
  if(!check_ctx(m_impl->ctx))
    return std::unexpected(RedisError::CommandFailed);
  auto* reply = static_cast<redisReply*>(redisCommand(m_impl->ctx, "GET %b", key.data(), key.size()));
  if(!reply)
    return std::unexpected(RedisError::CommandFailed);
  if(reply->type == REDIS_REPLY_NIL) {
    freeReplyObject(reply);
    return std::nullopt;
  }
  if(reply->type != REDIS_REPLY_STRING) {
    freeReplyObject(reply);
    return std::unexpected(RedisError::CommandFailed);
  }
  auto result = std::string(reply->str, reply->len);
  freeReplyObject(reply);
  return result;
}

auto RedisClient::Del(std::string_view key) -> std::expected<void, RedisError> {
  if(!check_ctx(m_impl->ctx))
    return std::unexpected(RedisError::CommandFailed);
  auto* reply = static_cast<redisReply*>(redisCommand(m_impl->ctx, "DEL %b", key.data(), key.size()));
  if(!reply)
    return std::unexpected(RedisError::CommandFailed);
  freeReplyObject(reply);
  return {};
}

auto RedisClient::HSet(std::string_view key, std::string_view field, std::string_view value)
    -> std::expected<void, RedisError> {
  if(!check_ctx(m_impl->ctx))
    return std::unexpected(RedisError::CommandFailed);
  auto* reply = static_cast<redisReply*>(redisCommand(m_impl->ctx, "HSET %b %b %b", key.data(), key.size(),
                                                      field.data(), field.size(), value.data(), value.size()));
  if(!reply)
    return std::unexpected(RedisError::CommandFailed);
  freeReplyObject(reply);
  return {};
}

auto RedisClient::HGet(std::string_view key, std::string_view field)
    -> std::expected<std::optional<std::string>, RedisError> {
  if(!check_ctx(m_impl->ctx))
    return std::unexpected(RedisError::CommandFailed);
  auto* reply = static_cast<redisReply*>(
      redisCommand(m_impl->ctx, "HGET %b %b", key.data(), key.size(), field.data(), field.size()));
  if(!reply)
    return std::unexpected(RedisError::CommandFailed);
  if(reply->type == REDIS_REPLY_NIL) {
    freeReplyObject(reply);
    return std::nullopt;
  }
  if(reply->type != REDIS_REPLY_STRING) {
    freeReplyObject(reply);
    return std::unexpected(RedisError::CommandFailed);
  }
  auto result = std::string(reply->str, reply->len);
  freeReplyObject(reply);
  return result;
}

auto RedisClient::HGetAll(std::string_view key)
    -> std::expected<std::vector<std::pair<std::string, std::string>>, RedisError> {
  if(!check_ctx(m_impl->ctx))
    return std::unexpected(RedisError::CommandFailed);
  auto* reply = static_cast<redisReply*>(redisCommand(m_impl->ctx, "HGETALL %b", key.data(), key.size()));
  if(!reply)
    return std::unexpected(RedisError::CommandFailed);
  if(reply->type == REDIS_REPLY_NIL) {
    freeReplyObject(reply);
    return {};
  }
  if(reply->type != REDIS_REPLY_ARRAY) {
    freeReplyObject(reply);
    return std::unexpected(RedisError::CommandFailed);
  }
  std::vector<std::pair<std::string, std::string>> result;
  for(size_t i = 0; i + 1 < reply->elements; i += 2) {
    auto* f = reply->element[i];
    auto* v = reply->element[i + 1];
    result.emplace_back(std::string(f->str, f->len), std::string(v->str, v->len));
  }
  freeReplyObject(reply);
  return result;
}

auto RedisClient::LPush(std::string_view key, std::string_view value) -> std::expected<void, RedisError> {
  if(!check_ctx(m_impl->ctx))
    return std::unexpected(RedisError::CommandFailed);
  auto* reply = static_cast<redisReply*>(
      redisCommand(m_impl->ctx, "LPUSH %b %b", key.data(), key.size(), value.data(), value.size()));
  if(!reply)
    return std::unexpected(RedisError::CommandFailed);
  freeReplyObject(reply);
  return {};
}

auto RedisClient::RPush(std::string_view key, std::string_view value) -> std::expected<void, RedisError> {
  if(!check_ctx(m_impl->ctx))
    return std::unexpected(RedisError::CommandFailed);
  auto* reply = static_cast<redisReply*>(
      redisCommand(m_impl->ctx, "RPUSH %b %b", key.data(), key.size(), value.data(), value.size()));
  if(!reply)
    return std::unexpected(RedisError::CommandFailed);
  freeReplyObject(reply);
  return {};
}

auto RedisClient::LPop(std::string_view key) -> std::expected<std::optional<std::string>, RedisError> {
  if(!check_ctx(m_impl->ctx))
    return std::unexpected(RedisError::CommandFailed);
  auto* reply = static_cast<redisReply*>(redisCommand(m_impl->ctx, "LPOP %b", key.data(), key.size()));
  if(!reply)
    return std::unexpected(RedisError::CommandFailed);
  if(reply->type == REDIS_REPLY_NIL) {
    freeReplyObject(reply);
    return std::nullopt;
  }
  if(reply->type != REDIS_REPLY_STRING) {
    freeReplyObject(reply);
    return std::unexpected(RedisError::CommandFailed);
  }
  auto result = std::string(reply->str, reply->len);
  freeReplyObject(reply);
  return result;
}

auto RedisClient::RPop(std::string_view key) -> std::expected<std::optional<std::string>, RedisError> {
  if(!check_ctx(m_impl->ctx))
    return std::unexpected(RedisError::CommandFailed);
  auto* reply = static_cast<redisReply*>(redisCommand(m_impl->ctx, "RPOP %b", key.data(), key.size()));
  if(!reply)
    return std::unexpected(RedisError::CommandFailed);
  if(reply->type == REDIS_REPLY_NIL) {
    freeReplyObject(reply);
    return std::nullopt;
  }
  if(reply->type != REDIS_REPLY_STRING) {
    freeReplyObject(reply);
    return std::unexpected(RedisError::CommandFailed);
  }
  auto result = std::string(reply->str, reply->len);
  freeReplyObject(reply);
  return result;
}

auto RedisClient::LRange(std::string_view key, int start, int stop)
    -> std::expected<std::vector<std::string>, RedisError> {
  if(!check_ctx(m_impl->ctx))
    return std::unexpected(RedisError::CommandFailed);
  auto* reply =
      static_cast<redisReply*>(redisCommand(m_impl->ctx, "LRANGE %b %d %d", key.data(), key.size(), start, stop));
  if(!reply)
    return std::unexpected(RedisError::CommandFailed);
  if(reply->type != REDIS_REPLY_ARRAY) {
    freeReplyObject(reply);
    return std::unexpected(RedisError::CommandFailed);
  }
  std::vector<std::string> result;
  for(size_t i = 0; i < reply->elements; ++i) {
    auto* e = reply->element[i];
    if(e->type == REDIS_REPLY_STRING) {
      result.emplace_back(e->str, e->len);
    }
  }
  freeReplyObject(reply);
  return result;
}