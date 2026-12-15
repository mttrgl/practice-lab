#pragma once

namespace utils {

class scoped_fd {
public:
  scoped_fd() = default;
  explicit scoped_fd(int fd) noexcept
      : m_fd(fd) {
  }

  ~scoped_fd() noexcept;

  scoped_fd(const scoped_fd&) = delete;
  scoped_fd& operator=(const scoped_fd&) = delete;

  scoped_fd(scoped_fd&& other) noexcept {
    m_fd = other.m_fd;
    other.m_fd = -1;
  }
  scoped_fd& operator=(scoped_fd&& other) noexcept {
    if(this == &other) {
      return *this;
    }
    m_fd = other.m_fd;
    other.m_fd = -1;
  }

  void set(int fd) noexcept {
    m_fd = fd;
  }
  int get() const noexcept {
    return m_fd;
  }
  void release() noexcept {
    m_fd = -1;
  }

private:
  int m_fd{-1};
};

} // namespace utils