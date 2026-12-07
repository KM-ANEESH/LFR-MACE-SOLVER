// PC-only fixtures. No arena coordinates are linked into the Nano sketch.
#include "../Meshmerize/Robot.cpp"
#include <algorithm>
#include <array>
#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <vector>

namespace {
struct Site { int x, y; };
struct Arena {
  std::vector<Site> sites;
  std::vector<std::array<int,4>> links;
  Arena(std::initializer_list<Site> points, std::initializer_list<std::pair<int,int>> edges)
      : sites(points), links(sites.size(), {{-1,-1,-1,-1}}) {
    for (auto edge : edges) {
      int a=edge.first, b=edge.second, d=direction(a,b);
      assert(links[a][d]<0 && links[b][(d+2)%4]<0);
      links[a][d]=b;
      links[b][(d+2)%4]=a;
    }
  }
  int direction(int a, int b) const {
    auto p=sites[a], q=sites[b];
    assert((p.x==q.x) != (p.y==q.y));
    return p.x==q.x ? (q.y<p.y ? 0 : 2) : (q.x>p.x ? 1 : 3);
  }
  int length(int a,int b) const {
    return abs(sites[a].x-sites[b].x)+abs(sites[a].y-sites[b].y);
  }
  uint8_t exits(int at,int h) const {
    uint8_t mask=0;
    for (int d=0; d<4; ++d)
      if (links[at][d]>=0) mask|=1U<<((d+4-h)%4);
    return mask;
  }
};

// Figure 1 topology from the supplied PDF. Centreline lengths are approximate cm.
Arena example() {
  return {{{190,198},{160,198},{160,227},{160,159},{130,159},{130,189},
           {181,159},{210,159},{181,120},{150,120},{214,120},{214,90},
           {181,90},{181,58},{214,58},{214,23},{150,58},{150,88},{150,23},
           {120,23},{120,64},{120,100},{88,23},{88,64},{50,23},{20,23},
           {20,64},{50,64},{50,100},{20,100},{80,100},{80,130},{120,130},
           {80,159},{50,130},{20,130},{20,198},{50,198}},
          {{0,1},{1,2},{1,3},{3,4},{4,5},{3,6},{6,7},{6,8},{8,9},{8,10},
           {10,11},{11,12},{12,13},{13,14},{14,11},{14,15},{15,18},{13,16},
           {16,17},{16,18},{18,19},{19,20},{20,21},{19,22},{22,23},{23,20},
           {22,24},{24,25},{25,26},{26,27},{27,24},{27,28},{28,29},{28,30},
           {30,21},{30,31},{31,32},{31,33},{28,34},{34,35},{35,36},{36,37}}};
}

int routeLength(const Arena &arena,const Route &route) {
  int h=arena.direction(0,1), u=0, length=0;
  unsigned step=0;
  const int goal=int(arena.sites.size()-1);
  while (u!=goal) {
    if (u!=0 || length>0) {
      assert(step<route.length);
      h=(h+route.at(step++))%4;
    }
    int v=arena.links[u][h];
    assert(v>=0);
    length+=arena.length(u,v);
    u=v;
  }
  assert(step==route.length);
  return length;
}

// Independent repeated edge relaxation, using the fixture's true coordinates.
int referenceLength(const Arena &arena,const std::vector<std::array<int,4>> &known) {
  std::vector<int> dist(known.size(),1000000);
  dist[0]=0;
  for (size_t pass=0;pass<known.size();++pass)
    for (size_t u=0;u<known.size();++u)
      for (int v : known[u])
        if (v>=0) dist[v]=std::min(dist[v],dist[u]+arena.length(int(u),v));
  return dist.back();
}

void sampleRun(bool noisy) {
  Arena arena=example();
  auto seen=arena.links;
  for(auto &ports:seen) ports.fill(-1);
  CourseMap map;
  map.reset();
  int u=0,h=arena.direction(0,1),dryLength=0,legs=0,turns=0,backs=0;
  const int goal=int(arena.sites.size()-1);
  while (u!=goal) {
    assert(++legs<200);
    int v=arena.links[u][h];
    assert(v>=0);
    int length=arena.length(u,v);
    dryLength+=length;
    seen[u][h]=v;
    seen[v][(h+2)%4]=u;
    u=v;
    // Repeatable +/- 1 cm perturbation includes visits from opposite directions.
    int estimated=length+(noisy ? legs%3-1 : 0);
    assert(map.arrive(arena.exits(u,h),estimated,u==goal));
    if (u!=goal) {
      Turn move;
      assert(map.explore(move));
      map.depart(move);
      h=(h+move)%4;
      turns+=move==Left || move==Right;
      backs+=move==Back;
    }
  }
  Route route;
  assert(map.plan(route,true));
  int length=routeLength(arena,route), bestSeen=referenceLength(arena,seen);
  if (!noisy) assert(length==bestSeen);
  printf("Figure 1 (%s): dry %d cm, %d legs, %d quarter turns, %d reversals; replay %d cm, %u decisions; shortest seen %d cm; full-map optimum %d cm\n",
         noisy?"perturbed":"ideal",dryLength,legs,turns,backs,length,unsigned(route.length),bestSeen,
         referenceLength(arena,arena.links));
}

void distanceVersusTime(bool equalLength) {
  // Extending the zigzag to x=67 makes the two paths equal in length.
  const int bendX=equalLength ? 67 : 40;
  Arena a({{0,-20},{0,0},{0,25},{15,25},{15,38},{bendX,38},{bendX,46},{60,46},
           {60,60},{-7,0},{-7,60},{90,60}},
          {{0,1},{1,2},{2,3},{3,4},{4,5},{5,6},{6,7},{7,8},{1,9},{9,10},{10,8},{8,11}});
  CourseMap map;
  map.reset();
  const int walk[]={0,1,2,3,4,5,6,7,8,10,9,1,9,10,8,11};
  for(size_t i=1;i<sizeof(walk)/sizeof(*walk);++i) {
    int prev=walk[i-1],at=walk[i], h=a.direction(prev,at);
    assert(map.arrive(a.exits(at,h),a.length(prev,at),at==11));
    if(at!=11) map.depart(Turn((a.direction(at,walk[i+1])+4-h)%4));
  }
  Route shortest, fastest;
  assert(map.plan(shortest,true) && map.plan(fastest,false));
  assert(routeLength(a,shortest)==(equalLength ? 184 : 170));
  assert(routeLength(a,fastest)==184);
  assert(equalLength ? shortest.length==fastest.length : shortest.length>fastest.length);
  printf("Cost tradeoff: shortest %d cm, time-weighted %d cm\n",routeLength(a,shortest),routeLength(a,fastest));
}

void rejectedObservation() {
  CourseMap map;
  map.reset();
  assert(map.arrive(1U<<Straight,30));
  map.depart(Back);
  assert(!map.arrive(1U<<Left,30)); // start has only the return exit
  map.reset();
  for(unsigned i=1;i<CourseMap::capacity;++i) assert(map.arrive(1U<<Straight,12));
  assert(!map.arrive(1U<<Straight,12));
  map.reset();
  assert(!map.arrive(1U<<Straight,0) && !map.arrive(1U<<Straight,256));
}

// Differential-drive fixture. Only the optical readings and the start button
// enter the production firmware. The arena is never passed to its planner.
struct Tape { double x0,y0,x1,y1; };
struct TrackRun {
  std::vector<Tape> tape;
  Site start,goal;
  double leftFactor,rightFactor;
  double x,y,angle,travel;
  TrackRun(const Arena &a,double leftScale,double rightScale)
      : start(a.sites.front()),goal(a.sites.back()),leftFactor(leftScale),rightFactor(rightScale) {
    for (size_t u=0;u<a.sites.size();++u) {
      for (int v : a.links[u]) {
        if (v<=int(u)) continue;
        Site p=a.sites[u],q=a.sites[v];
        tape.push_back({std::min(p.x,q.x)-1.5,std::min(p.y,q.y)-1.5,
                        std::max(p.x,q.x)+1.5,std::max(p.y,q.y)+1.5});
      }
    }
    tape.push_back({double(goal.x),goal.y-20.0,goal.x+40.0,goal.y+20.0});
    place();
  }
  void place() { x=start.x; y=start.y; angle=std::acos(-1.0); travel=0; }
  int sample(double px,double py) const {
    double inside=-1;
    for (const auto &t:tape) {
      double margin=std::min(std::min(px-t.x0,t.x1-px),std::min(py-t.y0,t.y1-py));
      inside=std::max(inside,margin);
    }
    double white=std::max(0.0,std::min(1.0,0.5+inside/0.30));  // 3 mm optical transition
    return int(900-800*white);
  }
  void tick() {
    constexpr double dt=5, trackCm=10.8, opticalLeadCm=6.6, pitchCm=1.0;
    constexpr double nominalDutyMsPerCm=4200.0; // independent, ideal motor model
    double dl=0,dr=0;
    if (digital[standby]) {
      dl=leftFactor*dt*pwm[5]*(digital[7]-digital[8])*leftSign/nominalDutyMsPerCm;
      dr=rightFactor*dt*pwm[6]*(digital[9]-digital[10])*rightSign/nominalDutyMsPerCm;
    }
    double ds=(dl+dr)/2, yaw=(dl-dr)/trackCm;
    x+=ds*std::cos(angle+yaw/2);
    y+=ds*std::sin(angle+yaw/2);
    travel+=std::abs(ds);
    angle+=yaw;
    double c=std::cos(angle),s=std::sin(angle);
    for (int i=0;i<8;++i) {
      double lateral=(i-3.5)*pitchCm;
      adc[inputPins[reverseArray ? 7-i : i]]=sample(x+c*opticalLeadCm-s*lateral,y+s*opticalLeadCm+c*lateral);
    }
    clockMs+=uint32_t(dt);
    loop();
  }
  void buttonTap() {
    digital[button]=LOW;
    for(int i=0;i<8;++i) { clockMs+=5; loop(); }
    digital[button]=HIGH;
    for(int i=0;i<8;++i) { clockMs+=5; loop(); }
  }
  void lap() {
    place();
    tick();
    buttonTap();
    while (moving() && clockMs-startedAt<330000) tick();
    printf("Wheel scales %.2f/%.2f, %s: %.2f s, %.2f m, axle (%.1f, %.1f) cm\n",
           leftFactor,rightFactor,replay?"replay":"dry",(clockMs-startedAt)/1000.0,travel/100,x,y);
    fflush(stdout);
    assert(state==Finished && digital[red] && !digital[standby] && routeValid);
    for (double forward : {-5.4,7.4}) for (double lateral : {-6.15,6.15}) {
      double cornerX=x+forward*std::cos(angle)-lateral*std::sin(angle);
      double cornerY=y+forward*std::sin(angle)+lateral*std::cos(angle);
      assert(cornerX>=goal.x && cornerX<=goal.x+40 && std::abs(cornerY-goal.y)<=20);
    }
  }
};
void driveFigureOne(double leftScale,double rightScale) {
  auto arena=example();
  TrackRun car(arena,leftScale,rightScale);
  EEPROM.mem.fill(0xff);
  setup();
  for(int i=0;i<8;++i) adc[A0+i]=100;
  car.buttonTap();
  for(int i=0;i<8;++i) adc[A0+i]=900;
  car.buttonTap();
  assert(state==Idle);
  car.lap();
  assert(clockMs-startedAt<=dryPracticeTargetMs);
  assert(routeLength(arena,route)==referenceLength(arena,arena.links));
  setup();
  car.lap();
}
}

int main() {
  sampleRun(false);
  sampleRun(true);
  distanceVersusTime(false);
  distanceVersusTime(true);
  rejectedObservation();
  driveFigureOne(1,1);
  driveFigureOne(0.90,0.92);
}
