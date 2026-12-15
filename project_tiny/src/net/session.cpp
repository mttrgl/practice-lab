#include "net/session.h"

#include <chrono>
#include <sys/socket.h>

IUINT32 kcp_now_ms() {
  using std::chrono::duration_cast;
  using std::chrono::milliseconds;
  using std::chrono::steady_clock;
  return static_cast<IUINT32>(duration_cast<milliseconds>(steady_clock::now().time_since_epoch()).count());
}

static int kcp_output_cb(const char* buf, int len, ikcpcb* kcp, void* user) {
  auto session = static_cast<SessionBase*>(user);
  auto& peer = session->Peer();
  auto n = ::sendto(session->Fd(), buf, static_cast<size_t>(len), 0, reinterpret_cast<const sockaddr*>(&peer), sizeof(peer));
  return n < 0 ? -1 : static_cast<int>(n);
}

template <typename Tag>
  requires SessionTag<Tag>
Session<Tag>::Session() = default;

template <typename Tag>
  requires SessionTag<Tag>
Session<Tag>::~Session() {
  if(m_kcp) {
    ikcp_release(m_kcp);
    m_kcp = nullptr;
  }
}

template <typename Tag>
  requires SessionTag<Tag>
bool Session<Tag>::Init(std::shared_ptr<Socket> sock, IUINT32 conv, sockaddr_in peer) {
  m_conv = conv;
  m_peer = peer;
  m_socket = std::move(sock);
  m_fd = m_socket->Fd();

  m_kcp = ikcp_create(conv, this);
  if(!m_kcp)
    return false;

  ikcp_setoutput(m_kcp, kcp_output_cb);
  ikcp_setmtu(m_kcp, 1400);
  ikcp_wndsize(m_kcp, 128, 128);

  if constexpr(IsServer) {
    ikcp_nodelay(m_kcp, /*nodelay=*/0, /*interval=*/10, /*resend=*/0, /*nc=*/0);
  } else {
    ikcp_nodelay(m_kcp, /*nodelay=*/1, /*interval=*/10, /*resend=*/2, /*nc=*/1);
  }
  return true;
}

template <typename Tag>
  requires SessionTag<Tag>
void Session<Tag>::Update(IUINT32 now_ms) {
  ikcp_update(m_kcp, now_ms);
}

template <typename Tag>
  requires SessionTag<Tag>
int Session<Tag>::Input(const char* data, size_t len) {
  m_last_recv_ms = kcp_now_ms();
  return ikcp_input(m_kcp, data, static_cast<int>(len));
}

template <typename Tag>
  requires SessionTag<Tag>
int Session<Tag>::Send(const char* data, size_t len) {
  return ikcp_send(m_kcp, data, static_cast<int>(len));
}

template <typename Tag>
  requires SessionTag<Tag>
int Session<Tag>::Recv(char* buf, size_t buf_size) {
  return ikcp_recv(m_kcp, buf, static_cast<int>(buf_size));
}

template class Session<ServerTag>;
template class Session<ClientTag>;