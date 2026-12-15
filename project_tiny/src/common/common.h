#pragma once

#include <csignal>

inline auto ignore_signals() -> bool {
  struct sigaction sa{};
  sa.sa_handler = SIG_IGN;
  sigemptyset(&sa.sa_mask);
  sa.sa_flags = 0;

  auto ret = sigaction(SIGPIPE, &sa, nullptr);
  return ret == 0;
}

inline auto wait_signals() {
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