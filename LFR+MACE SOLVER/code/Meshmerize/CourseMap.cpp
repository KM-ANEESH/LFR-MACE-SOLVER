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
  goal = unknown;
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
    // A length far from the stored one means a junction was missed or invented.
    if ((finish && dest != goal) || (!finish && dest == goal) || nodes[dest].next[reverse] != current ||
        difference(length, from.cm[heading]) > nearJunctionCm + from.cm[heading]/4U)
      return false;
    // A side exit missed on one pass is still an exit, so exits only accumulate.
    nodes[dest].exits |= ports;
    length = (length + from.cm[heading] + 1U)/2;
  } else {
    if (finish && goal != unknown) return false;   // one box, reached by one corridor
    const int16_t x = from.x + dx[heading]*int(length);
    const int16_t y = from.y + dy[heading]*int(length);
    // Close a loop at the nearest junction that could have this entrance. The
    // closing error builds up only around the loop itself: the mapped distance
    // back to the candidate plus this corridor. A junction whose matching side
    // already leads elsewhere cannot be this one. The finish is never an old
    // junction, and neither is a dead end (it has no other side to arrive from).
    const bool fresh = finish || exits == 0;
    uint16_t loop[capacity];
    if (!fresh) distances(loop, current);
    uint16_t best = UINT16_MAX;
    for (uint8_t i = 0; i < count && !fresh; ++i) {
      if (i == current || loop[i] == inf) continue;
      const Node &n = nodes[i];
      if (n.next[reverse] != unknown) continue;
      uint32_t tolerance = nearJunctionCm + ((uint32_t(loop[i]) + length)*odometryDriftPct + 99U)/100U;
      if (tolerance > maxMatchCm) tolerance = maxMatchCm;
      uint16_t ex = difference(x,n.x), ey = difference(y,n.y);
      if (ex > tolerance || ey > tolerance) continue;
      // Each exit seen on only one of the two visits counts as a few cm of distance.
      uint8_t mismatch = n.exits ^ ports;
      uint16_t score = ex + ey;
      for (; mismatch; mismatch &= mismatch - 1) score += unseenEntryPenaltyCm;
      if (score < best) { best = score; dest = i; }
    }
    if (dest == unknown) {
      if (count == capacity) return false;
      dest = count;
      addNode(x, y, ports);
    } else {
      nodes[dest].exits |= ports;
    }
    from.next[heading] = dest;
    nodes[dest].next[reverse] = current;
  }
  from.cm[heading] = nodes[dest].cm[reverse] = uint8_t(length);
  current = dest;
  if (finish) goal = dest;
  return true;
}

bool CourseMap::hasFrontier(uint8_t id) const {
  for (uint8_t d = 0; d < 4; ++d)
    if ((nodes[id].exits & (1U << d)) && nodes[id].next[d] == unknown) return true;
  return false;
}

bool CourseMap::useful(uint8_t id, const uint16_t *fromStart) const {
  if (!hasFrontier(id)) return false;
  if (goal == unknown) return true;
  // Any shorter route leaves the known map first at some unexplored exit, and the
  // known part up to that junction is at least fromStart[id] long.
  uint32_t bound = uint32_t(fromStart[id]) + difference(nodes[id].x, nodes[goal].x) +
                   difference(nodes[id].y, nodes[goal].y) + nearJunctionCm;
  return fromStart[id] != inf && bound < fromStart[goal];
}

bool CourseMap::worthExploring() const {
  if (goal == unknown) return true;
  uint16_t fromStart[capacity];
  distances(fromStart, 0);
  for (uint8_t i = 0; i < count; ++i)
    if (useful(i, fromStart)) return true;
  return false;
}

uint16_t CourseMap::cmToGoal() const {
  if (goal == unknown) return inf;
  uint16_t dist[capacity];
  distances(dist, goal);
  return dist[current];
}

void CourseMap::distances(uint16_t *dist, uint8_t source, const uint16_t *fromStart) const {
  uint8_t used[(capacity+7)/8] = {};
  for (uint8_t i = 0; i < count; ++i)
    dist[i] = (source == unknown ? useful(i, fromStart) : i == source) ? 0 : inf;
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

bool CourseMap::explore(Turn &move, bool headHome) const {
  const Node &n = nodes[current];
  uint16_t fromStart[capacity] = {}, dist[capacity];
  bool home = false;
  if (goal != unknown) {
    distances(fromStart, 0);
    home = true;
    for (uint8_t i = 0; i < count && home && !headHome; ++i)
      if (useful(i, fromStart)) home = false;
  }
  if (!home && useful(current, fromStart)) {
    for (uint8_t relative : order) {
      uint8_t d = (heading + relative) & 3;
      if ((n.exits & (1U << d)) && n.next[d] == unknown) {
        move = Turn(relative);
        return true;
      }
    }
  }
  if (home) distances(dist, goal);
  else distances(dist, unknown, fromStart);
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
  if (shortestFirst) distances(cm, current);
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
