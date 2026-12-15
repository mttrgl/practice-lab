#include "client.h"
#include "common/crypto.h"
#include "ikcp.h"

#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/poll.h>
#include <sys/socket.h>

#include <cerrno>
#include <chrono>
#include <cstring>
#include <format>
#include <print>

TinyClient::TinyClient() = default;

TinyClient::~TinyClient() {
  Close();
}

bool TinyClient::Connect(const Endpoint& remote) {
  m_remote = remote.ToSockaddrIn();

  Endpoint local{"0.0.0.0", 0};
  m_socket = std::make_unique<Socket>(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
  if(!m_socket->Init(local)) {
    return false;
  }
  if(!m_socket->SetBufferSize()) {
    return false;
  }
  if(!m_socket->Bind()) {
    return false;
  }

  auto conv = static_cast<IUINT32>(
      std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch())
          .count());

  m_session = std::make_shared<Session>();
  if(!m_session->Init<ClientTag>(m_socket->Fd(), conv, m_remote)) {
    std::println("[client] session init failed");
    return false;
  }

  m_connected = true;
  std::println("[client] connected to {}:{} conv={}", remote.ip, remote.port, conv);
  return true;
}

void TinyClient::Close() {
  if(m_socket && m_socket->Fd() >= 0) {
    ::shutdown(m_socket->Fd(), SHUT_RDWR);
  }
  m_session.reset();
  m_socket.reset();
  m_connected = false;
}

auto TinyClient::SendRecv(std::string_view req, uint32_t timeout_ms) -> std::expected<std::string, std::string> {
  if(!m_connected || !m_session) {
    return std::unexpected("not connected");
  }

  std::string to_send;
  if(!m_symmetric_key.empty()) {
    to_send = xor_crypt(req, m_symmetric_key);
    std::println("[client] xor-encrypted req ({} bytes)", to_send.size());
  } else {
    to_send = req;
  }

  auto ret = m_session->Send(to_send.data(), to_send.size());
  if(ret < 0) {
    return std::unexpected(std::format("kcp send failed: {}", ret));
  }

  auto now = kcp_now_ms();
  m_session->Update(now);

  char raw_buf[65536];
  char recv_buf[65536];
  auto start = now;

  while((kcp_now_ms() - start) < timeout_ms) {
    auto remaining = timeout_ms - (kcp_now_ms() - start);
    if(remaining == 0) {
      break;
    }

    pollfd pfd{m_socket->Fd(), POLLIN, 0};
    auto pr = ::poll(&pfd, 1, static_cast<int>(remaining));
    if(pr < 0) {
      if(errno == EINTR) {
        continue;
      }
      return std::unexpected(std::format("poll failed: {}", errno));
    }
    if(pr == 0) {
      m_session->Update(kcp_now_ms());
      continue;
    }

    if(pfd.revents & POLLIN) {
      while(true) {
        sockaddr_in from{};
        socklen_t from_len = sizeof(from);
        auto n = ::recvfrom(m_socket->Fd(), raw_buf, sizeof(raw_buf), 0, reinterpret_cast<sockaddr*>(&from), &from_len);
        if(n < 0) {
          if(errno == EAGAIN || errno == EWOULDBLOCK || errno == EINTR) {
            break;
          }
          return std::unexpected(std::format("recvfrom failed: {}", errno));
        }
        if(n == 0) {
          continue;
        }

        m_session->Input(raw_buf, static_cast<size_t>(n));
      }
    }

    auto recv_n = m_session->Recv(recv_buf, sizeof(recv_buf));
    if(recv_n > 0) {
      std::string_view blob(recv_buf, static_cast<size_t>(recv_n));
      if(!m_symmetric_key.empty()) {
        return xor_crypt(blob, m_symmetric_key);
      }
      return std::string(blob);
    }

    m_session->Update(kcp_now_ms());
  }

  return std::unexpected("timeout waiting for response");
}