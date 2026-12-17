#include "scoped_fd.h"

#include <unistd.h>

namespace tiny::utils {

scoped_fd::~scoped_fd() noexcept {
  if(m_fd > 0) {
    ::close(m_fd);
  }
  m_fd = -1;
}

} // namespace tiny::utils
