#pragma once

#include <memory>
#include <string>
#include <string_view>

class Config {
public:
  Config();
  ~Config();

  Config(const Config&) = delete;
  Config& operator=(const Config&) = delete;

  bool Load(std::string_view path);

  auto GetString(std::string_view section, std::string_view key, std::string_view def = "") const -> std::string;
  auto GetInt(std::string_view section, std::string_view key, int def = 0) const -> int;
  auto GetBool(std::string_view section, std::string_view key, bool def = false) const -> bool;

private:
  struct Impl;
  std::unique_ptr<Impl> m_impl;
};