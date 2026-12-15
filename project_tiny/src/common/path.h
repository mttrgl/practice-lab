#pragma once

#include <filesystem>
#include <optional>
#include <string_view>

inline auto resolve_config_path(std::string_view filename) -> std::optional<std::filesystem::path> {
  std::error_code ec;
  std::filesystem::path p = filename;
  if(std::filesystem::is_regular_file(p, ec)) {
    return std::filesystem::absolute(p);
  }

  auto exe = std::filesystem::read_symlink("/proc/self/exe", ec);
  if(ec) {
    return std::nullopt;
  }

  auto candidate = exe.parent_path().parent_path() / filename;
  if(!std::filesystem::is_regular_file(candidate, ec)) {
    return std::nullopt;
  }
  return std::filesystem::absolute(candidate);
}