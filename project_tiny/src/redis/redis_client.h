#pragma once

#include <hiredis/hiredis.h>

#include <expected>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

struct RedisConfig {
  std::string host{"127.0.0.1"};
  int port{6379};
  std::string password;
};

enum class RedisError {
  ConnectFailed,
  AuthFailed,
  CommandFailed,
  NullReply,
};

class RedisClient {
public:
  RedisClient();
  ~RedisClient();

  RedisClient(const RedisClient&) = delete;
  RedisClient& operator=(const RedisClient&) = delete;

  auto Connect(const RedisConfig& cfg) -> std::expected<void, RedisError>;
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

  bool Connected() const {
    return m_ctx != nullptr;
  }

private:
  auto ExecArgs(int argc, const char** argv, const size_t* argvlen) -> redisReply*;

  redisContext* m_ctx{nullptr};
};