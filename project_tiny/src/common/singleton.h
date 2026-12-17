#pragma once

#include "common/nocopy.h"

namespace tiny::common {

template <typename Derived> class Singleton : public NoCopyable, public NoMoveable {
public:
  static Derived& Instance() {
    static Derived instance;
    return instance;
  }

protected:
  Singleton() = default;
  ~Singleton() = default;
};

} // namespace tiny::common