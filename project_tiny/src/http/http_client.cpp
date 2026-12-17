#include "http/http_client.h"

#include <curl/curl.h>

#include <expected>
#include <map>
#include <memory>
#include <print>
#include <string>
#include <string_view>

namespace tiny::http {

struct HttpClient::Impl {
  CURL* handle{nullptr};
  long timeout_ms{10000};
  std::string user_agent{"tiny_client/1.0"};
  bool verify_ssl{true};

  Impl() {
    if(curl_global_init(CURL_GLOBAL_ALL) != CURLE_OK) {
      std::println("[http] curl_global_init failed");
      return;
    }
    handle = curl_easy_init();
    if(!handle) {
      std::println("[http] curl_easy_init failed");
      curl_global_cleanup();
    }
  }

  ~Impl() {
    if(handle) {
      curl_easy_cleanup(handle);
      handle = nullptr;
    }
    curl_global_cleanup();
  }

  static auto write_cb(char* ptr, size_t size, size_t nmemb, void* userdata) -> size_t {
    auto* resp = static_cast<HttpResponse*>(userdata);
    auto total = size * nmemb;
    resp->body.append(ptr, total);
    return total;
  }

  static auto header_cb(char* ptr, size_t size, size_t nmemb, void* userdata) -> size_t {
    auto* resp = static_cast<HttpResponse*>(userdata);
    auto total = size * nmemb;
    std::string line(ptr, total);
    if(line.ends_with("\r\n")) {
      line.resize(line.size() - 2);
    }
    auto pos = line.find(':');
    if(pos != std::string::npos) {
      auto key = line.substr(0, pos);
      auto val = line.substr(pos + 1);
      while(!val.empty() && val.front() == ' ') {
        val.erase(0, 1);
      }
      resp->headers[key] = val;
    }
    return total;
  }

  auto perform(std::string_view url, const char* method, std::string_view body, std::string_view content_type)
      -> std::expected<HttpResponse, HttpError> {
    if(!handle) {
      return std::unexpected(HttpError::EasyInitFailed);
    }

    HttpResponse response;
    auto url_str = std::string(url);

    curl_easy_reset(handle);
    curl_easy_setopt(handle, CURLOPT_URL, url_str.c_str());
    curl_easy_setopt(handle, CURLOPT_CUSTOMREQUEST, method);
    curl_easy_setopt(handle, CURLOPT_WRITEFUNCTION, &Impl::write_cb);
    curl_easy_setopt(handle, CURLOPT_WRITEDATA, &response);
    curl_easy_setopt(handle, CURLOPT_HEADERFUNCTION, &Impl::header_cb);
    curl_easy_setopt(handle, CURLOPT_HEADERDATA, &response);
    curl_easy_setopt(handle, CURLOPT_TIMEOUT_MS, timeout_ms);
    curl_easy_setopt(handle, CURLOPT_NOSIGNAL, 1L);
    curl_easy_setopt(handle, CURLOPT_USERAGENT, user_agent.c_str());
    curl_easy_setopt(handle, CURLOPT_SSL_VERIFYPEER, verify_ssl ? 1L : 0L);
    curl_easy_setopt(handle, CURLOPT_SSL_VERIFYHOST, verify_ssl ? 2L : 0L);
    curl_easy_setopt(handle, CURLOPT_FOLLOWLOCATION, 1L);

    auto* headers = static_cast<struct curl_slist*>(nullptr);
    if(!content_type.empty()) {
      auto h = std::string("Content-Type: ") + std::string(content_type);
      headers = curl_slist_append(headers, h.c_str());
      curl_easy_setopt(handle, CURLOPT_HTTPHEADER, headers);
    }
    if(!body.empty()) {
      curl_easy_setopt(handle, CURLOPT_POSTFIELDS, body.data());
      curl_easy_setopt(handle, CURLOPT_POSTFIELDSIZE, body.size());
    }

    auto ret = curl_easy_perform(handle);
    if(headers) {
      curl_slist_free_all(headers);
    }

    if(ret != CURLE_OK) {
      std::println("[http] {} {} failed: {}", method, url, curl_easy_strerror(ret));
      return std::unexpected(HttpError::PerformFailed);
    }

    curl_easy_getinfo(handle, CURLINFO_RESPONSE_CODE, &response.status_code);
    return response;
  }
};

HttpClient::HttpClient()
    : m_impl(std::make_unique<Impl>()) {
}

HttpClient::~HttpClient() = default;

auto HttpClient::Get(std::string_view url) -> std::expected<HttpResponse, HttpError> {
  return m_impl->perform(url, "GET", "", "");
}

auto HttpClient::Post(std::string_view url, std::string_view body, std::string_view content_type)
    -> std::expected<HttpResponse, HttpError> {
  return m_impl->perform(url, "POST", body, content_type);
}

auto HttpClient::Put(std::string_view url, std::string_view body, std::string_view content_type)
    -> std::expected<HttpResponse, HttpError> {
  return m_impl->perform(url, "PUT", body, content_type);
}

auto HttpClient::Delete(std::string_view url) -> std::expected<HttpResponse, HttpError> {
  return m_impl->perform(url, "DELETE", "", "");
}

void HttpClient::SetTimeoutMs(long ms) {
  m_impl->timeout_ms = ms;
}

void HttpClient::SetUserAgent(const std::string& ua) {
  m_impl->user_agent = ua;
}

void HttpClient::SetVerifySsl(bool verify) {
  m_impl->verify_ssl = verify;
}

} // namespace tiny::http