#pragma once

#include "common/singleton.h"

#include <expected>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace tiny::redis {

enum class RedisError {
  ConnectFailed,
  AuthFailed,
  CommandFailed,
  NullReply,
};

class RedisClient final : public tiny::common::Singleton<RedisClient> {
  friend class tiny::common::Singleton<RedisClient>;

public:
  auto Connect(std::string_view host, int port, std::string_view password = {}) -> std::expected<void, RedisError>;
  void Disconnect();

  auto Ping() -> std::expected<std::string, RedisError>;
  auto Set(std::string_view key, std::string_view value) -> std::expected<void, RedisError>;
  auto Get(std::string_view key) -> std::expected<std::optional<std::string>, RedisError>;
  auto Del(std::string_view key) -> std::expected<void, RedisError>;

  auto HSet(std::string_view key, std::string_view field, std::string_view value) -> std::expected<void, RedisError>;
  auto HGet(std::string_view key, std::string_view field) -> std::expected<std::optional<std::string>, RedisError>;
  auto HGetAll(std::string_view key) -> std::expected<std::vector<std::pair<std::string, std::string>>, RedisError>;

  auto LPush(std::string_view key, std::string_view value) -> std::expected<void, RedisError>;
  auto RPush(std::string_view key, std::string_view value) -> std::expected<void, RedisError>;
  auto LPop(std::string_view key) -> std::expected<std::optional<std::string>, RedisError>;
  auto RPop(std::string_view key) -> std::expected<std::optional<std::string>, RedisError>;
  auto LRange(std::string_view key, int start, int stop) -> std::expected<std::vector<std::string>, RedisError>;

  bool Connected() const;

private:
  RedisClient();
  ~RedisClient();

  struct Impl;
  std::unique_ptr<Impl> m_impl;
};

} // namespace tiny::redis
