#pragma once

namespace tiny::common {

class NoCopyable {
public:
  NoCopyable(const NoCopyable&) = delete;
  NoCopyable& operator=(const NoCopyable&) = delete;

protected:
  NoCopyable() = default;
  ~NoCopyable() = default;
};

class NoMoveable {
public:
  NoMoveable(NoMoveable&&) = delete;
  NoMoveable& operator=(NoMoveable&&) = delete;

protected:
  NoMoveable() = default;
  ~NoMoveable() = default;
};

} // namespace tiny::common