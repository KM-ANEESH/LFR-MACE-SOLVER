#include "CourseMap.h"
#include "Settings.h"
#include <string.h>

namespace {
constexpr uint16_t inf = UINT16_MAX;
constexpr uint8_t order[] = {Straight, Left, Right, Back};
constexpr int8_t dx[] = {0, 1, 0, -1}, dy[] = {1, 0, -1, 0};
uint16_t difference(int a, int b) { return a >= b ? a-b : b-a; }
uint16_t turnCost(uint8_t change) {
  return change == Straight ? 0 : change == Back ? aboutTurnCs : quarterTurnCs;
}
}

void CourseMap::addNode(int16_t x, int16_t y, uint8_t exits) {
  Node &n = nodes[count++];
  n.x = x;
  n.y = y;
  n.exits = exits;
  memset(n.next, unknown, sizeof(n.next));
  memset(n.cm, 0, sizeof(n.cm));
}

void CourseMap::reset() {
  count = current = heading = 0;
  addNode(0, 0, 1U << Straight);
}

bool CourseMap::arrive(uint8_t exits, uint16_t length, bool finish) {
  if (length == 0 || length > 255) return false;
  Node &from = nodes[current];
  if (!(from.exits & (1U << heading))) return false;
  const uint8_t reverse = (heading + Back) & 3;
  uint8_t ports = 1U << reverse;
  for (uint8_t d = 0; d < 4; ++d)
    if (exits & (1U << d)) ports |= 1U << ((heading + d) & 3);
  uint8_t dest = from.next[heading];
  if (dest != unknown) {
    // Returning down a known corridor is a stronger fix than dead reckoning.
    if (finish || nodes[dest].exits != ports || nodes[dest].next[reverse] != current ||
        difference(length, from.cm[heading]) > nearJunctionCm + from.cm[heading]/4U)
      return false;
    length = (length + from.cm[heading] + 1U)/2;
  } else {
    const int16_t x = from.x + dx[heading]*int(length);
    const int16_t y = from.y + dy[heading]*int(length);
    // Close a loop only at one compatible junction. A conflicting nearby
    // observation invalidates the map rather than fabricating a shortcut.
    for (uint8_t i = 0; i < count; ++i) {
      if (i == current) continue;
      const Node &n = nodes[i];
      uint16_t across = (heading & 1) ? difference(y,n.y) : difference(x,n.x);
      uint16_t along  = (heading & 1) ? difference(x,n.x) : difference(y,n.y);
      if (across > nearJunctionCm || along > nearJunctionCm + length/12U) continue;
      if (finish || n.exits != ports || n.next[reverse] != unknown || dest != unknown)
        return false;
      dest = i;
    }
    if (dest == unknown) {
      if (count == capacity) return false;
      dest = count;
      addNode(x, y, ports);
    }
    from.next[heading] = dest;
    nodes[dest].next[reverse] = current;
  }
  from.cm[heading] = nodes[dest].cm[reverse] = uint8_t(length);
  current = dest;
  return true;
}

bool CourseMap::hasFrontier(uint8_t id) const {
  for (uint8_t d = 0; d < 4; ++d)
    if ((nodes[id].exits & (1U << d)) && nodes[id].next[d] == unknown) return true;
  return false;
}

// Multi-source Dijkstra. Sources are either all unexplored junctions or the finish.
void CourseMap::distances(uint16_t *dist, bool toFrontier) const {
  uint8_t used[(capacity+7)/8] = {};
  for (uint8_t i = 0; i < count; ++i)
    dist[i] = (toFrontier ? hasFrontier(i) : i == current) ? 0 : inf;
  while (true) {
    uint8_t u = unknown;
    uint16_t best = inf;
    for (uint8_t i = 0; i < count; ++i) {
      if (!(used[i/8] & (1U << (i%8))) && dist[i] < best) { best = dist[i]; u = i; }
    }
    if (u == unknown) return;
    used[u/8] |= 1U << (u%8);
    for (uint8_t d = 0; d < 4; ++d) {
      uint8_t v = nodes[u].next[d];
      if (v == unknown) continue;
      uint16_t via = best + nodes[u].cm[d];
      if (via < dist[v]) dist[v] = via;
    }
  }
}

bool CourseMap::explore(Turn &move) const {
  const Node &n = nodes[current];
  for (uint8_t relative : order) {
    uint8_t d = (heading + relative) & 3;
    if ((n.exits & (1U << d)) && n.next[d] == unknown) {
      move = Turn(relative);
      return true;
    }
  }
  uint16_t dist[capacity];
  distances(dist, true);
  if (dist[current] == inf) return false;
  uint8_t bestRel = unknown;
  uint32_t bestCost = UINT32_MAX;
  for (uint8_t relative : order) {
    uint8_t d = (heading + relative) & 3, v = n.next[d];
    if (v != unknown && dist[v] < dist[current]) {
      // Strictly decreasing dist[v] guarantees no cycles while avoiding slow U-turns.
      uint32_t cost = uint32_t(n.cm[d] + dist[v]) * learnCsPerCm + turnCost(relative);
      if (cost < bestCost) {
        bestCost = cost;
        bestRel = relative;
      }
    }
  }
  if (bestRel != unknown) {
    move = Turn(bestRel);
    return true;
  }
  return false;
}

bool CourseMap::plan(Route &out, bool shortestFirst, uint8_t *legCm) const {
  // Each state includes the arrival heading, since the same exit may require
  // a pivot from one direction and no pivot from another. Run only at rest.
  constexpr uint8_t states = capacity*4;
  uint16_t cm[capacity], time[states];
  uint8_t settled[(states+7)/8] = {};
  if (shortestFirst) distances(cm, false);
  const uint8_t nStates = count*4;
  for (uint8_t s = 0; s < nStates; ++s) time[s] = s/4 == current ? 0 : inf;
  while (true) {
    uint8_t s = unknown;
    uint16_t best = inf;
    for (uint8_t i = 0; i < nStates; ++i)
      if (!(settled[i/8] & (1U << (i%8))) && time[i] < best) { s=i; best=time[i]; }
    if (s == unknown) return false;
    if (s == 0) break; // start, facing along its one outgoing segment
    settled[s/8] |= 1U << (s%8);
    uint8_t v = s/4, d = s%4, rev = (d+Back)&3, u = nodes[v].next[rev];
    if (u == unknown) continue;
    uint8_t edge = nodes[v].cm[rev];
    if (shortestFirst && cm[u] != cm[v]+edge) continue;
    for (uint8_t h = 0; h < 4; ++h) {
      uint32_t via = uint32_t(best) + uint16_t(edge)*replayCsPerCm + turnCost((d+4-h)&3);
      if (via < time[4*u+h]) time[4*u+h] = uint16_t(via);
    }
  }
  uint8_t sequence[capacity], length = 0, u = 0, h = 0;
  while (u != current) {
    uint8_t next = unknown;
    for (uint8_t rel : order) {
      uint8_t d = (h+rel)&3, v = nodes[u].next[d];
      if (v == unknown || time[4*v+d] == inf) continue;
      uint8_t edge = nodes[u].cm[d];
      if (shortestFirst && cm[u] != cm[v]+edge) continue;
      uint32_t via = uint32_t(time[4*v+d]) + uint16_t(edge)*replayCsPerCm + turnCost(rel);
      if (via != time[4*u+h]) continue;
      if (u == 0) {
        if (legCm) legCm[0] = edge;
      } else {
        if (length == capacity) return false;
        sequence[length++] = rel;
        if (legCm && length < capacity) legCm[length] = edge;
      }
      h = d;
      next = v;
      break;
    }
    if (next == unknown) return false;
    u = next;
  }
  for (uint8_t i=0; i<length; ++i) out.set(i,Turn(sequence[i]));
  out.length = length;
  return true;
}
