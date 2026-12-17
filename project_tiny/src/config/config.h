#pragma once

#include "common/singleton.h"

#include <memory>
#include <string>
#include <string_view>

namespace tiny::config {
class Config final : public tiny::common::Singleton<Config> {
  friend class tiny::common::Singleton<Config>;

public:
  auto Load(std::string_view path) -> bool;

  auto GetString(std::string_view section, std::string_view key, std::string_view def = "") const -> std::string;
  auto GetInt(std::string_view section, std::string_view key, int def = 0) const -> int;
  auto GetBool(std::string_view section, std::string_view key, bool def = false) const -> bool;

private:
  Config();
  ~Config();

  struct Impl;
  std::unique_ptr<Impl> m_impl;
};

} // namespace tiny::config
