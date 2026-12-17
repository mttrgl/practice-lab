#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

namespace tiny::http::base64 {

namespace detail {

inline constexpr std::string_view STD = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
inline constexpr std::string_view URL = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_";

using LookupTable = std::array<int, 256>;

constexpr LookupTable build_lookup(std::string_view alphabet) {
  LookupTable table{};
  table.fill(-1);
  for(int i = 0; i < 64; ++i) {
    table[static_cast<unsigned char>(alphabet[i])] = i;
  }
  return table;
}

inline constexpr LookupTable STD_LOOKUP = build_lookup(STD);
inline constexpr LookupTable URL_LOOKUP = build_lookup(URL);

inline std::string encode_impl(std::string_view s, std::string_view alphabet, bool pad) {
  const std::size_t n = s.size();
  const std::size_t full_triplets = n / 3;
  const std::size_t tail = n % 3;

  std::string out;
  out.resize(full_triplets * 4 + (tail ? (pad ? 4 : tail + 1) : 0));

  auto dst = out.data();
  auto p = reinterpret_cast<const unsigned char*>(s.data());
  for(std::size_t i = 0; i < full_triplets; ++i) {
    std::uint32_t v = (p[i * 3] << 16) | (p[i * 3 + 1] << 8) | p[i * 3 + 2];
    dst[0] = alphabet[(v >> 18) & 0x3F];
    dst[1] = alphabet[(v >> 12) & 0x3F];
    dst[2] = alphabet[(v >> 6) & 0x3F];
    dst[3] = alphabet[v & 0x3F];
    dst += 4;
  }

  if(tail) {
    std::uint32_t v = p[full_triplets * 3] << 16;
    if(tail == 2) {
      v |= p[full_triplets * 3 + 1] << 8;
    }
    dst[0] = alphabet[(v >> 18) & 0x3F];
    dst[1] = alphabet[(v >> 12) & 0x3F];
    if(tail == 2) {
      dst[2] = alphabet[(v >> 6) & 0x3F];
      dst += 3;
    } else {
      dst += 2;
    }
    if(pad) {
      dst[0] = '=';
      if(tail == 1) {
        dst[1] = '=';
      }
    }
  }
  return out;
}

inline std::optional<std::string> decode_impl(std::string_view s, const LookupTable& lookup) {
  std::size_t len = s.size();
  const bool has_pad = (len % 4 == 0 && len > 0 && s[len - 1] == '=');
  if(has_pad) {
    len -= (len >= 2 && s[len - 2] == '=') ? 2 : 1;
  }
  if(len % 4 == 1) {
    return std::nullopt;
  }

  std::string out;
  out.reserve(len * 3 / 4);

  const std::size_t full_quads = len / 4;
  for(std::size_t i = 0; i < full_quads; ++i) {
    int v0 = lookup[static_cast<unsigned char>(s[i * 4])];
    int v1 = lookup[static_cast<unsigned char>(s[i * 4 + 1])];
    int v2 = lookup[static_cast<unsigned char>(s[i * 4 + 2])];
    int v3 = lookup[static_cast<unsigned char>(s[i * 4 + 3])];
    if(v0 < 0 || v1 < 0 || v2 < 0 || v3 < 0) {
      return std::nullopt;
    }
    std::uint32_t pack = (static_cast<std::uint32_t>(v0) << 18) | (static_cast<std::uint32_t>(v1) << 12) |
                         (static_cast<std::uint32_t>(v2) << 6) | static_cast<std::uint32_t>(v3);
    out.push_back(static_cast<char>(pack >> 16));
    out.push_back(static_cast<char>(pack >> 8));
    out.push_back(static_cast<char>(pack));
  }

  const std::size_t tail = len % 4;
  if(tail == 2) {
    int v0 = lookup[static_cast<unsigned char>(s[full_quads * 4])];
    int v1 = lookup[static_cast<unsigned char>(s[full_quads * 4 + 1])];
    if(v0 < 0 || v1 < 0) {
      return std::nullopt;
    }
    if((v1 & 0x0F) != 0) {
      return std::nullopt;
    }
    std::uint32_t pack = (static_cast<std::uint32_t>(v0) << 18) | (static_cast<std::uint32_t>(v1) << 12);
    out.push_back(static_cast<char>(pack >> 16));
  } else if(tail == 3) {
    int v0 = lookup[static_cast<unsigned char>(s[full_quads * 4])];
    int v1 = lookup[static_cast<unsigned char>(s[full_quads * 4 + 1])];
    int v2 = lookup[static_cast<unsigned char>(s[full_quads * 4 + 2])];
    if(v0 < 0 || v1 < 0 || v2 < 0) {
      return std::nullopt;
    }
    if((v2 & 0x03) != 0) {
      return std::nullopt;
    }
    std::uint32_t pack = (static_cast<std::uint32_t>(v0) << 18) | (static_cast<std::uint32_t>(v1) << 12) |
                         (static_cast<std::uint32_t>(v2) << 6);
    out.push_back(static_cast<char>(pack >> 16));
    out.push_back(static_cast<char>(pack >> 8));
  }

  return out;
}

} // namespace detail

inline std::string encode(std::string_view s, bool pad = true) {
  return detail::encode_impl(s, detail::STD, pad);
}

inline std::string encode_url(std::string_view s, bool pad = true) {
  return detail::encode_impl(s, detail::URL, pad);
}

inline std::optional<std::string> decode(std::string_view s) {
  return detail::decode_impl(s, detail::STD_LOOKUP);
}

inline std::optional<std::string> decode_url(std::string_view s) {
  return detail::decode_impl(s, detail::URL_LOOKUP);
}

} // namespace tiny::http::base64
