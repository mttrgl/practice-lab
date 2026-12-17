#pragma once

#include <csignal>

namespace tiny::common {

inline void ignore_signals() {
  struct sigaction sa{};
  sa.sa_handler = SIG_IGN;
  sigemptyset(&sa.sa_mask);
  sa.sa_flags = 0;

  sigaction(SIGPIPE, &sa, nullptr);
}

inline void wait_signals() {
  sigset_t wait;
  sigemptyset(&wait);
  sigaddset(&wait, SIGINT);
  sigaddset(&wait, SIGTERM);
  sigprocmask(SIG_BLOCK, &wait, nullptr);

  int sig{0};
  do {
    sigwait(&wait, &sig);
  } while(sig != SIGINT && sig != SIGTERM);
}

} // namespace tiny::common
