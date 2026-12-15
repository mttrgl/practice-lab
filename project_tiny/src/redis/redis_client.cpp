#include "redis/redis_client.h"

#include <print>

RedisClient::RedisClient() = default;

RedisClient::~RedisClient() {
  Disconnect();
}

void RedisClient::Disconnect() {
  if(m_ctx) {
    redisFree(m_ctx);
    m_ctx = nullptr;
  }
}

auto RedisClient::Connect(const RedisConfig& cfg) -> std::expected<void, RedisError> {
  m_ctx = redisConnect(cfg.host.c_str(), cfg.port);
  if(!m_ctx || m_ctx->err) {
    std::println("[redis] connect {}:{} failed: {}", cfg.host, cfg.port, m_ctx ? m_ctx->errstr : "null ctx");
    Disconnect();
    return std::unexpected(RedisError::ConnectFailed);
  }

  if(!cfg.password.empty()) {
    auto* reply = static_cast<redisReply*>(redisCommand(m_ctx, "AUTH %s", cfg.password.c_str()));
    if(!reply || reply->type == REDIS_REPLY_ERROR) {
      std::println("[redis] auth failed");
      freeReplyObject(reply);
      Disconnect();
      return std::unexpected(RedisError::AuthFailed);
    }
    freeReplyObject(reply);
  }

  std::println("[redis] connected {}:{}", cfg.host, cfg.port);
  return {};
}

auto RedisClient::ExecArgs(int argc, const char** argv, const size_t* argvlen) -> redisReply* {
  return static_cast<redisReply*>(redisCommandArgv(m_ctx, argc, argv, argvlen));
}

auto RedisClient::Ping() -> std::expected<std::string, RedisError> {
  auto* reply = static_cast<redisReply*>(redisCommand(m_ctx, "PING"));
  if(!reply) {
    return std::unexpected(RedisError::CommandFailed);
  }
  if(reply->type != REDIS_REPLY_STATUS) {
    freeReplyObject(reply);
    return std::unexpected(RedisError::CommandFailed);
  }
  auto result = std::string(reply->str, reply->len);
  freeReplyObject(reply);
  return result;
}

auto RedisClient::Set(std::string_view key, std::string_view value) -> std::expected<void, RedisError> {
  auto* reply = static_cast<redisReply*>(redisCommand(m_ctx, "SET %b %b", key.data(), key.size(), value.data(), value.size()));
  if(!reply || reply->type != REDIS_REPLY_STATUS) {
    freeReplyObject(reply);
    return std::unexpected(RedisError::CommandFailed);
  }
  freeReplyObject(reply);
  return {};
}

auto RedisClient::Get(std::string_view key) -> std::expected<std::optional<std::string>, RedisError> {
  auto* reply = static_cast<redisReply*>(redisCommand(m_ctx, "GET %b", key.data(), key.size()));
  if(!reply) {
    return std::unexpected(RedisError::CommandFailed);
  }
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
  auto* reply = static_cast<redisReply*>(redisCommand(m_ctx, "DEL %b", key.data(), key.size()));
  if(!reply) {
    return std::unexpected(RedisError::CommandFailed);
  }
  freeReplyObject(reply);
  return {};
}

auto RedisClient::HSet(std::string_view key, std::string_view field, std::string_view value) -> std::expected<void, RedisError> {
  auto* reply = static_cast<redisReply*>(redisCommand(m_ctx, "HSET %b %b %b", key.data(), key.size(), field.data(), field.size(), value.data(), value.size()));
  if(!reply) {
    return std::unexpected(RedisError::CommandFailed);
  }
  freeReplyObject(reply);
  return {};
}

auto RedisClient::HGet(std::string_view key, std::string_view field) -> std::expected<std::optional<std::string>, RedisError> {
  auto* reply = static_cast<redisReply*>(redisCommand(m_ctx, "HGET %b %b", key.data(), key.size(), field.data(), field.size()));
  if(!reply) {
    return std::unexpected(RedisError::CommandFailed);
  }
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

auto RedisClient::HGetAll(std::string_view key) -> std::expected<std::vector<std::pair<std::string, std::string>>, RedisError> {
  auto* reply = static_cast<redisReply*>(redisCommand(m_ctx, "HGETALL %b", key.data(), key.size()));
  if(!reply) {
    return std::unexpected(RedisError::CommandFailed);
  }
  if(reply->type == REDIS_REPLY_NIL) {
    freeReplyObject(reply);
    return std::vector<std::pair<std::string, std::string>>{};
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
  auto* reply = static_cast<redisReply*>(redisCommand(m_ctx, "LPUSH %b %b", key.data(), key.size(), value.data(), value.size()));
  if(!reply) {
    return std::unexpected(RedisError::CommandFailed);
  }
  freeReplyObject(reply);
  return {};
}

auto RedisClient::RPush(std::string_view key, std::string_view value) -> std::expected<void, RedisError> {
  auto* reply = static_cast<redisReply*>(redisCommand(m_ctx, "RPUSH %b %b", key.data(), key.size(), value.data(), value.size()));
  if(!reply) {
    return std::unexpected(RedisError::CommandFailed);
  }
  freeReplyObject(reply);
  return {};
}

auto RedisClient::LPop(std::string_view key) -> std::expected<std::optional<std::string>, RedisError> {
  auto* reply = static_cast<redisReply*>(redisCommand(m_ctx, "LPOP %b", key.data(), key.size()));
  if(!reply) {
    return std::unexpected(RedisError::CommandFailed);
  }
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
  auto* reply = static_cast<redisReply*>(redisCommand(m_ctx, "RPOP %b", key.data(), key.size()));
  if(!reply) {
    return std::unexpected(RedisError::CommandFailed);
  }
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

auto RedisClient::LRange(std::string_view key, int start, int stop) -> std::expected<std::vector<std::string>, RedisError> {
  auto* reply = static_cast<redisReply*>(redisCommand(m_ctx, "LRANGE %b %d %d", key.data(), key.size(), start, stop));
  if(!reply) {
    return std::unexpected(RedisError::CommandFailed);
  }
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