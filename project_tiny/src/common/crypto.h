#pragma once

#include <array>
#include <string>
#include <string_view>

namespace tiny::crypto {

inline auto xor_crypt(std::string_view data, std::string_view key) -> std::string {
  std::string out(data.size(), '\0');
  for(std::size_t i = 0; i < data.size(); i++) {
    out[i] = data[i] ^ key[i % key.size()];
  }
  return out;
}

} // namespace tiny::crypto
