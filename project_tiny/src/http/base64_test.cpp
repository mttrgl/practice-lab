#include <chrono>
#include <cstdint>
#include <cstring>
#include <optional>
#include <string>

#include <gtest/gtest.h>

#include "base64.h"

namespace {

using tiny::http::base64::decode;
using tiny::http::base64::encode;

using tiny::http::base64::decode_url;
using tiny::http::base64::encode_url;

struct EncodingCase {
  const char* raw;
  std::size_t raw_len;
  const char* encoded;
};

constexpr EncodingCase kRfc4648Cases[] = {
    {"", 0, ""},
    {"f", 1, "Zg=="},
    {"fo", 2, "Zm8="},
    {"foo", 3, "Zm9v"},
    {"foob", 4, "Zm9vYg=="},
    {"fooba", 5, "Zm9vYmE="},
    {"foobar", 6, "Zm9vYmFy"},
    {"Man", 3, "TWFu"},
    {"Ma", 2, "TWE="},
    {"M", 1, "TQ=="},
};

TEST(Base64, EncodeRfc4648) {
  for(const auto& c : kRfc4648Cases) {
    std::string raw(c.raw, c.raw_len);
    EXPECT_EQ(encode(raw), c.encoded) << "encode failed for input length " << c.raw_len;
  }
}

TEST(Base64, DecodeRfc4648) {
  for(const auto& c : kRfc4648Cases) {
    auto out = decode(c.encoded);
    ASSERT_TRUE(out.has_value()) << "decode returned nullopt for '" << c.encoded << "'";
    EXPECT_EQ(out->size(), c.raw_len);
    if(c.raw_len > 0) {
      EXPECT_EQ(memcmp(out->data(), c.raw, c.raw_len), 0) << "decoded bytes mismatch for '" << c.encoded << "'";
    }
  }
}

TEST(Base64, RoundtripVariousLengths) {
  std::string buf(4096, '\0');
  for(std::size_t i = 0; i < buf.size(); ++i) {
    buf[i] = static_cast<char>(i * 31 + 7);
  }

  for(std::size_t len = 0; len <= 512; ++len) {
    auto enc = encode(std::string_view(buf.data(), len));
    auto dec = decode(enc);
    ASSERT_TRUE(dec.has_value()) << "roundtrip failed at len=" << len;
    ASSERT_EQ(dec->size(), len) << "roundtrip size mismatch at len=" << len;
    if(len > 0) {
      EXPECT_EQ(memcmp(dec->data(), buf.data(), len), 0) << "roundtrip data mismatch at len=" << len;
    }
  }
}

TEST(Base64, RoundtripBinaryViaString) {
  std::string raw = {char(0xde), char(0xad), char(0xbe), char(0xef), char(0xca), char(0xfe)};
  auto enc = encode(raw);
  auto dec = decode(enc);
  ASSERT_TRUE(dec.has_value());
  EXPECT_EQ(*dec, raw);
}

TEST(Base64, UrlAlphabetRoundtrip) {
  std::string raw = "\xfb\xef\xbe\xff";
  auto enc = encode_url(raw);
  for(char c : enc) {
    EXPECT_TRUE(c != '+' && c != '/') << "URL alphabet should not produce + or /";
  }
  auto dec = decode_url(enc);
  ASSERT_TRUE(dec.has_value());
  EXPECT_EQ(*dec, raw);
}

TEST(Base64, UrlAlphabetVsStd) {
  std::string raw = "\xfb\xef\xbe";
  auto std_enc = encode(raw);
  auto url_enc = encode_url(raw);
  EXPECT_NE(std_enc, url_enc);

  auto std_dec = decode(std_enc);
  auto url_dec = decode_url(url_enc);
  ASSERT_TRUE(std_dec.has_value());
  ASSERT_TRUE(url_dec.has_value());
  EXPECT_EQ(*std_dec, *url_dec);

  auto mixed_dec = decode_url(std_enc);
  EXPECT_FALSE(mixed_dec.has_value());
}

TEST(Base64, RejectInvalidCharacters) {
  EXPECT_FALSE(decode("Zg!=").has_value());
  EXPECT_FALSE(decode("Zm?v").has_value());
  EXPECT_FALSE(decode("  Zg==").has_value());
}

TEST(Base64, RejectJunkAfterPadding) {
  EXPECT_FALSE(decode("Zg==AAA").has_value());
  EXPECT_FALSE(decode("Zm9vYg==extra").has_value());
}

TEST(Base64, RejectLengthMod4Eq1) {
  EXPECT_FALSE(decode("Zm9vY").has_value());
}

TEST(Base64, RejectNonZeroPadBitsTail2) {
  EXPECT_FALSE(decode("Zh==").has_value());
}

TEST(Base64, RejectNonZeroPadBitsTail3) {
  EXPECT_FALSE(decode("Zm9vYmB=").has_value());
}

TEST(Base64, RejectPaddingWhenNotNeeded) {
  EXPECT_FALSE(decode("Zg====").has_value());
}

TEST(Base64, BoundarySingleByteValues) {
  for(int v = 0; v < 256; ++v) {
    unsigned char b = static_cast<unsigned char>(v);
    auto enc = encode(std::string_view(reinterpret_cast<const char*>(&b), 1));
    auto dec = decode(enc);
    ASSERT_TRUE(dec.has_value()) << "roundtrip fail byte=" << v;
    ASSERT_EQ(dec->size(), 1);
    EXPECT_EQ(static_cast<unsigned char>((*dec)[0]), b);
  }
}

TEST(Base64, BoundaryTwoByteValues) {
  for(int v = 0; v < 256; v += 3) {
    unsigned char buf[2] = {static_cast<unsigned char>(v), static_cast<unsigned char>(v ^ 0xAA)};
    auto enc = encode(std::string_view(reinterpret_cast<const char*>(buf), 2));
    auto dec = decode(enc);
    ASSERT_TRUE(dec.has_value());
    ASSERT_EQ(dec->size(), 2);
    EXPECT_EQ(static_cast<unsigned char>((*dec)[0]), buf[0]);
    EXPECT_EQ(static_cast<unsigned char>((*dec)[1]), buf[1]);
  }
}

TEST(Base64, EncodeNoPadding) {
  EXPECT_EQ(encode("f", false), "Zg");
  EXPECT_EQ(encode("fo", false), "Zm8");
  EXPECT_EQ(encode("foo", false), "Zm9v");
  EXPECT_EQ(encode("foob", false), "Zm9vYg");
}

TEST(Base64, DecodeNoPaddingInput) {
  EXPECT_TRUE(decode("Zg").has_value());
  EXPECT_TRUE(decode("Zm8").has_value());
  EXPECT_TRUE(decode("Zm9vYg").has_value());
}

TEST(Base64, LargeDataRoundtrip) {
  constexpr std::size_t kSize = 1 << 20;
  std::string data(kSize, '\0');
  for(std::size_t i = 0; i < kSize; ++i) {
    data[i] = static_cast<char>(i * 17 + 13);
  }
  auto enc = encode(data);
  auto dec = decode(enc);
  ASSERT_TRUE(dec.has_value());
  ASSERT_EQ(dec->size(), data.size());
  EXPECT_EQ(memcmp(dec->data(), data.data(), data.size()), 0);
}

TEST(Base64, EncodePerformance) {
  constexpr std::size_t kBytes = 1 << 20;
  constexpr int kIter = 200;
  std::string data(kBytes, '\0');
  for(std::size_t i = 0; i < kBytes; ++i) {
    data[i] = static_cast<char>(i);
  }

  auto t0 = std::chrono::steady_clock::now();
  std::size_t checksum = 0;
  for(int i = 0; i < kIter; ++i) {
    auto enc = encode(data);
    checksum += enc.size();
  }
  auto t1 = std::chrono::steady_clock::now();
  EXPECT_GT(checksum, 0u);

  double ms = std::chrono::duration<double, std::milli>(t1 - t0).count();
  double throughput = (kBytes * kIter / 1.0e6) / (ms / 1000.0);
  std::cout << "[perf] encode 1MB x " << kIter << ": " << ms << " ms (" << throughput << " MB/s)\n";
  EXPECT_GT(throughput, 40.0);
}

TEST(Base64, DecodePerformance) {
  constexpr std::size_t kBytes = 1 << 20;
  constexpr int kIter = 200;
  std::string data(kBytes, '\0');
  for(std::size_t i = 0; i < kBytes; ++i) {
    data[i] = static_cast<char>(i);
  }
  std::string enc = encode(data);

  auto t0 = std::chrono::steady_clock::now();
  std::size_t checksum = 0;
  for(int i = 0; i < kIter; ++i) {
    auto dec = decode(enc);
    ASSERT_TRUE(dec.has_value());
    checksum += dec->size();
  }
  auto t1 = std::chrono::steady_clock::now();
  EXPECT_GT(checksum, 0u);

  double ms = std::chrono::duration<double, std::milli>(t1 - t0).count();
  double throughput = (kBytes * kIter / 1.0e6) / (ms / 1000.0);
  std::cout << "[perf] decode 1MB x " << kIter << ": " << ms << " ms (" << throughput << " MB/s)\n";
  EXPECT_GT(throughput, 40.0);
}

} // namespace