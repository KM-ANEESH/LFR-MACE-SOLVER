#pragma once
#include <stdint.h>
#include "Route.h"

// The start fixes the coordinate frame. Links exist only after a traversal.
class CourseMap {
public:
  static const uint8_t capacity = 48;
  void reset();
  // exits are relative to travel, with bit positions from Turn. Back is implicit.
  bool arrive(uint8_t exits, uint16_t lengthCm, bool finish = false);
  bool explore(Turn &move) const;
  void depart(Turn move) { heading = (heading + move) & 3; }
  // On failure the physically travelled fallback route is preserved.
  // Optional legCm receives up to capacity corridor lengths (cm) preceding each move.
  bool plan(Route &out, bool shortestFirst, uint8_t *legCm = nullptr) const;

private:
  static const uint8_t unknown = 255;
  struct Node {
    int16_t x, y;             // estimated centimetres relative to start
    uint8_t exits;            // absolute directions, clockwise from initial heading
    uint8_t next[4], cm[4];   // symmetric links and lengths
  };
  Node nodes[capacity];
  uint8_t count, current, heading;
  void addNode(int16_t x, int16_t y, uint8_t exits);
  bool hasFrontier(uint8_t id) const;
  void distances(uint16_t *dist, bool toFrontier) const;
};
