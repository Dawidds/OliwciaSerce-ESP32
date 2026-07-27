#include <stdint.h>
// TODO: Optimization possible: store x2 and y2 cached, based on define.

template <typename T = int16_t> struct BoundingBox {
  T x;
  T y;
  T x2; // inclusive
  T y2;

  BoundingBox() = default;
  BoundingBox(T x1, T y1, T x2, T y2) : x(x1), y(y1), x2(x2), y2(y2) {};
  static inline BoundingBox FromSize(T x, T y, T width, T height) {
    return BoundingBox(x, y, x + width - 1, y + height - 1);
  }
  inline T width() const {
    return x2 - x + 1;
  }
  inline T height() const {
    return y2 - y + 1;
  }

  inline bool contains(const T px, const T py) const {
    return (px >= x && px <= x2 && py >= y && py <= y2);
  }
  inline bool intersects(const BoundingBox& other) const {
    return !(other.x > x2 || other.x2 < x || other.y > y2 || other.y2 < y);
  }
};