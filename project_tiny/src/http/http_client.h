#pragma once

#include "common/singleton.h"

#include <expected>
#include <map>
#include <memory>
#include <string>
#include <string_view>

namespace tiny::http {

struct HttpResponse {
  long status_code{0};
  std::string body;
  std::map<std::string, std::string> headers;
};

enum class HttpError {
  InitFailed,
  EasyInitFailed,
  PerformFailed,
  HeaderCallbackFailed,
  SslVerifyFailed,
};

class HttpClient final : public tiny::common::Singleton<HttpClient> {
  friend class tiny::common::Singleton<HttpClient>;

public:
  auto Get(std::string_view url) -> std::expected<HttpResponse, HttpError>;
  auto Post(std::string_view url, std::string_view body, std::string_view content_type = "application/json")
      -> std::expected<HttpResponse, HttpError>;
  auto Put(std::string_view url, std::string_view body, std::string_view content_type = "application/json")
      -> std::expected<HttpResponse, HttpError>;
  auto Delete(std::string_view url) -> std::expected<HttpResponse, HttpError>;

  void SetTimeoutMs(long ms);
  void SetUserAgent(const std::string& ua);
  void SetVerifySsl(bool verify);

private:
  HttpClient();
  ~HttpClient();

  struct Impl;
  std::unique_ptr<Impl> m_impl;
};

} // namespace tiny::http
