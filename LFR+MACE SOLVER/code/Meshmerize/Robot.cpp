#include <Arduino.h>
#include <EEPROM.h>
#include <string.h>
#include "Settings.h"
#include "Route.h"
#include "CourseMap.h"

#if defined(__AVR__)
extern "C" char __heap_start;   // linker symbols for the stack-headroom report
extern "C" char *__brkval;
#endif

namespace {
constexpr uint8_t inputPins[] = {A0,A1,A2,A3,A4,A5,A6,A7};
constexpr uint8_t button = 2, standby = 4, red = 12, status = LED_BUILTIN;
struct Motor { uint8_t pwm, in1, in2; int sign; };
constexpr Motor leftMotor{5,7,8,leftSign}, rightMotor{6,9,10,rightSign};
struct Calibration { int16_t black[8], white[8]; };
Calibration cal;
int16_t adcGain[8];
Route route;
uint8_t legCm[CourseMap::capacity];
CourseMap course;
enum State { Idle, WhiteSample, BlackSample, Follow, Probe, Pivot, Parking, BackOff, Finished, Fault };
State state;
bool dryInterrupted = false;
bool replay, routeValid, legCmValid, pressed, rawButton, sawGap, sawLeft, sawRight;
bool mapActive, traceValid, powered, haveError, statusLit, wipeOnCal;
bool pendingCheckpoint, arcsOn, exploreMode, goalSaved;
uint32_t pendingStartAt, faultAt;
int runReplayPWM = replayPWM, runReplayStraightPWM = replayStraightPWM;
bool skipPivotExit, passedSideLine, passingStraight, inArc;
uint8_t stepIndex;
uint32_t changed, downAt, stateAt, lastTick, broadAt, centeredAt, blankAt;
uint32_t startedAt, straightSince;
// Signed PWM*ms since the axle left the last junction; may start negative or
// positive where the axle is known to be behind or past the junction centre.
int32_t legDutyMs, probeStartDuty, boxLegDuty, backTarget;
uint8_t lastMask, activeMask, forwardDuty, centerHistory, straightMiss;
int previousError, lastLeft, lastRight;
Turn turning;
constexpr int calAddress = 0, pathAddress = 64, dryFlagAddress = 290, legAddress = 300;
constexpr uint8_t routeTag = 0xD2, legacyRouteTag = 0xD1, legTag = 0xA1;

// Two separate EEPROM records. Commit byte written last so a partial write
// fails validation. A zero-length route is valid for a straight course.
uint16_t crcByte(uint16_t crc, uint8_t value) {
  crc ^= uint16_t(value) << 8;
  for (uint8_t i=0; i<8; ++i)
    crc = (crc & 0x8000) ? (crc << 1) ^ 0x1021 : crc << 1;
  return crc;
}
bool record(int address, void *data, unsigned count, uint8_t tag, bool save) {
  uint8_t *bytes = static_cast<uint8_t*>(data);
  if (save) EEPROM.update(address, 0);
  else if (EEPROM.read(address) != tag) return false;
  uint16_t crc = 0xffff;
  for (unsigned i=0; i<count; ++i) {
    if (save) EEPROM.update(address+1+i, bytes[i]);
    else bytes[i] = EEPROM.read(address+1+i);
    crc = crcByte(crc, bytes[i]);
  }
  int trailer = address+1+count;
  if (!save) return EEPROM.read(trailer)==uint8_t(crc) &&
                    EEPROM.read(trailer+1)==uint8_t(crc>>8);
  EEPROM.update(trailer, uint8_t(crc));
  EEPROM.update(trailer+1, uint8_t(crc>>8));
  EEPROM.update(address, tag);
  return true;
}
bool loadRoute() {
  if (EEPROM.read(pathAddress)!=legacyRouteTag)
    return record(pathAddress,&route,sizeof(route),routeTag,false) && route.length<=Route::capacity;
  // The first release used one byte per turn. Stream and validate its full
  // record so old boards can replay immediately, without a second RAM buffer.
  uint8_t length=EEPROM.read(pathAddress+1);
  if (length>Route::capacity) return false;
  uint16_t crc=crcByte(0xffff,length);
  for (uint8_t i=0;i<Route::capacity;++i) {
    uint8_t raw=EEPROM.read(pathAddress+2+i);
    crc=crcByte(crc,raw);
    if (i<length) {
      if (raw>Left) return false;
      route.set(i,Turn(raw));
    }
  }
  const int trailer=pathAddress+2+Route::capacity;
  if (EEPROM.read(trailer)!=uint8_t(crc) || EEPROM.read(trailer+1)!=uint8_t(crc>>8)) return false;
  route.length=length;
  return true;
}
void wheel(const Motor &m, int speed) {
  speed *= m.sign;
  if (speed == 0 && useShortBrake) {
    digitalWrite(m.in1, HIGH);
    digitalWrite(m.in2, HIGH);
    analogWrite(m.pwm, 255);
    return;
  }
  digitalWrite(m.in1, speed>0);
  digitalWrite(m.in2, speed<0);
  analogWrite(m.pwm, abs(speed));
}
void drive(int left, int right) {
  left = constrain(left,-maxPWM,maxPWM);
  right = constrain(right,-maxPWM,maxPWM);
  if (!powered || left != lastLeft) wheel(leftMotor,left);
  if (!powered || right != lastRight) wheel(rightMotor,right);
  if (!powered) digitalWrite(standby,HIGH);
  lastLeft=left;
  lastRight=right;
  int average=(left+right)/2;
  forwardDuty=average>0 ? average : 0;
  powered=true;
}
// Apply a steering correction without losing it to PWM saturation: if one wheel
// would exceed maxPWM, both slow down so the speed difference is preserved.
void steer(int base, int correction) {
  int l=base+correction, r=base-correction;
  int over=max(l,r)-maxPWM;
  if (over>0) { l-=over; r-=over; }
  int under=-maxPWM-min(l,r);
  if (under>0) { l+=under; r+=under; }
  drive(l,r);
}
uint16_t legCmNow() { return legDutyMs<=0 ? 0 : uint16_t((legDutyMs + dutyMsPerCm/2)/dutyMsPerCm); }
void halt() {
  digitalWrite(standby,LOW);
  analogWrite(leftMotor.pwm,0);
  analogWrite(rightMotor.pwm,0);
  powered=false;
  forwardDuty=0;
}
bool moving() { return state==Follow || state==Probe || state==Pivot || state==Parking || state==BackOff; }
void fail(const __FlashStringHelper *reason) {
  halt();
  if (moving() && !replay) dryInterrupted=true;
  // The red LED is lit only once the box is confirmed, and then it stays lit.
  state=Fault;
  faultAt=millis();
  Serial.println(reason);
}
void capture(int16_t *target) {
  for (uint8_t i=0;i<8;++i) {
    if (fastAdcPrescaler) (void)analogRead(inputPins[i]);
    long sum=0;
    for (uint8_t j=0;j<32;++j) sum+=analogRead(inputPins[i]);
    target[i]=sum/32;
  }
}
bool goodContrast() {
  for (uint8_t i=0;i<8;++i) {
    int span=cal.white[i]-cal.black[i];
    if (abs(span)<minContrast) return false;
    // Division is paid once on calibration/load, instead of eight times a frame.
    int16_t gain=(255L*4096 + abs(span)/2)/abs(span);
    adcGain[i]=span<0 ? -gain : gain;
  }
  return true;
}
void follow(uint32_t now, bool keepStraight = false) {
  state=Follow;
  stateAt=now;
  blankAt=0;
  lastMask=0;
  if (!keepStraight) straightSince=0;
  straightMiss=0;
  previousError=0;
  haveError=false;
  inArc=false;
  passingStraight=false;
}
void startRun(uint32_t now) {
  pendingStartAt=0;
  pendingCheckpoint=false;
  // Jumpers are read at every start so they can be changed between runs.
  bool safe=digitalRead(safeJumperPin)==LOW;
  arcsOn=useArcTurns && !safe;
  runReplayPWM=safe ? safeReplayPWM : replayPWM;
  runReplayStraightPWM=safe ? safeReplayStraightPWM : replayStraightPWM;
  exploreMode=digitalRead(exploreJumperPin)==LOW;
  goalSaved=false;
  replay=routeValid;
  if (!replay) {
    route.length=0;
    course.reset();
    // Map even after a checkpoint restart: the frontier search cannot circle a
    // loop the way wall-following can. Only a continuous run from START is saved.
    mapActive=true;
    traceValid=true;
    EEPROM.update(dryFlagAddress,0xDA);
  }
  Serial.println(replay ? F("Run: replay") : dryInterrupted ? F("Run: checkpoint explore, not saved")
                                                            : F("Run: dry from START"));
  if (safe) Serial.println(F("SAFE jumper: no arcs, slow replay"));
  if (exploreMode && !replay) Serial.println(F("EXPLORE jumper: explore past the finish"));
  stepIndex=0;
  activeMask=0;
  legDutyMs=0;
  startedAt=now;
  digitalWrite(red,LOW);
  follow(now);
}
void releaseButton(uint32_t now, uint32_t duration) {
  if (duration>=recalHoldMs) {
    halt();
    pendingStartAt=0;
    pendingCheckpoint=false;
    digitalWrite(red,LOW);
    wipeOnCal=duration>=wipeHoldMs;
    state=WhiteSample;
    Serial.println(wipeOnCal ? F("New maze: route will be cleared. Tap on white, then tap on black")
                             : F("Recalibrate, route kept: tap on white, then tap on black"));
  } else if (state==WhiteSample) {
    capture(cal.white);
    state=BlackSample;
  } else if (state==BlackSample) {
    capture(cal.black);
    if (!goodContrast()) { state=WhiteSample; return; }
    record(calAddress,&cal,sizeof(cal),0xC1,true);
    if (wipeOnCal) {
      // Only an explicit long hold forgets the learned route.
      EEPROM.update(pathAddress,0);
      EEPROM.update(legAddress,0);
      routeValid=false;
      legCmValid=false;
      EEPROM.update(dryFlagAddress,0);
      dryInterrupted=false;
      wipeOnCal=false;
    }
    state=Idle;
  } else if (state==Idle || state==Finished || state==Fault) {
    if (pendingStartAt && pendingCheckpoint) {
      // Second tap: the bot is at START, so this attempt can be saved.
      dryInterrupted=false;
      pendingCheckpoint=false;
      pendingStartAt=now;
    } else if (!pendingStartAt) {
      // A single tap after an interrupted dry run means a checkpoint restart,
      // but waits doubleTapMs for a possible second tap.
      pendingCheckpoint=!routeValid && dryInterrupted;
      pendingStartAt=now;
    }
  }
}
bool ignoreRelease;
void handleButton(uint32_t now) {
  bool down=digitalRead(button)==LOW;
  if (down!=rawButton) { rawButton=down; changed=now; }
  if (now-changed<25 || pressed==down) return;
  pressed=down;
  if (down) {
    downAt=now;
    ignoreRelease=moving();
    if (ignoreRelease) fail(F("Stopped by button"));
  } else if (!ignoreRelease) releaseButton(now,now-downAt);
}
void startTurn(Turn move, bool left, bool right, uint32_t now, bool arc) {
  turning=move;
  state=Pivot;
  stateAt=now;
  sawGap=false;
  centeredAt=0;
  inArc=arc && (move==Left || move==Right);
  // At a junction a return to the nearest frontier can require a U-turn.
  // Rotate through the empty side if possible. With two side exits, count
  // the intermediate line and leave it before accepting the return line.
  skipPivotExit=move==Back && left && right;
  passedSideLine=false;
  if (inArc) {
    drive(move==Right ? arcOuterPWM : arcInnerPWM, move==Right ? arcInnerPWM : arcOuterPWM);
  } else {
    bool pivotRight=move==Right || (move==Back && left && !right);
    int speed=pivotRight ? pivotPWM : -pivotPWM;
    drive(speed,-speed);
  }
}
void choose(bool left, bool straight, bool right, uint32_t now) {
  Turn move;
  if (replay) {
    if (stepIndex>=route.length) { fail(F("Unexpected junction")); return; }
    move=route.at(stepIndex++);
    if ((move==Left && !left) || (move==Right && !right) || (move==Straight && !straight)) {
      fail(F("Stored exit missing")); return;
    }
  } else {
    uint8_t exits = (left << Left) | (straight << Straight) | (right << Right);
    const uint16_t cm = legCmNow();
    if (mapActive) mapActive=course.arrive(exits,cm);
    if (mapActive) {
      // Once the box is known, head back to it if the dry budget would run out.
      bool headHome=course.goalKnown() &&
          now-startedAt + uint32_t(course.cmToGoal())*learnCsPerCm*10UL > dryBudgetMs;
      mapActive=course.explore(move,headHome);
    }
    if (mapActive) course.depart(move);
    else if (goalSaved) { fail(F("Map lost after finish; saved route kept")); return; }
    else move=left ? Left : straight ? Straight : right ? Right : Back;
    if (traceValid && !goalSaved) traceValid=route.append(move);
    if (!traceValid && !mapActive) { fail(F("No route storage")); return; }
    // Bench log for odometry calibration: leg length, exits seen, move taken.
    Serial.print(F("J cm=")); Serial.print(cm);
    Serial.print(F(" exits=")); Serial.print(exits);
    Serial.print(F(" move=")); Serial.println(uint8_t(move));
  }
  legDutyMs=0;
  if (move==Straight) {
    bool keep = replay && straightSince != 0;
    follow(now, keep);
    int sp = replay ? runReplayStraightPWM : probePWM;
    drive(sp,sp);
    return;
  }
  startTurn(move,left,right,now,false);
}
// Save the best route known now. A planned route needs the bot at the goal.
// allowTrace: fall back to the travelled turn sequence if planning fails.
bool saveRoute(bool allowTrace) {
  memset(legCm,0,sizeof(legCm));
  bool planned=mapActive && course.atGoal() && course.plan(route,preferShortestDistance,legCm);
  if (planned || (allowTrace && traceValid)) {
    routeValid=record(pathAddress,&route,sizeof(route),routeTag,true);
    legCmValid=routeValid && planned && record(legAddress,legCm,sizeof(legCm),legTag,true);
    if (!legCmValid) EEPROM.update(legAddress,0);
    if (routeValid) EEPROM.update(dryFlagAddress,0);
  }
  Serial.println(planned ? F("Mapped route") : allowTrace && traceValid ? F("Travelled route")
                                             : F("Route unchanged"));
  return planned;
}
#if defined(__AVR__)
// Stack headroom: paint free RAM at boot, report how much was never touched.
void paintStack() {
  char *p=__brkval ? __brkval : &__heap_start;
  char *sp=reinterpret_cast<char*>(SP);
  while (p<sp-16) *p++=0xA5;
}
uint16_t untouchedRam() {
  char *p=__brkval ? __brkval : &__heap_start;
  uint16_t n=0;
  while (*p==char(0xA5)) { ++p; ++n; }
  return n;
}
#endif
void finish(uint32_t now) {
  halt();
  if (!replay && !dryInterrupted) {
    if (mapActive && !course.atGoal()) mapActive=course.arrive(0,uint16_t((boxLegDuty+dutyMsPerCm/2)/dutyMsPerCm),true);
    // After explore-after-finish the earlier saved route stands unless planning improves it.
    saveRoute(!goalSaved);
  }
  state=Finished;
  Serial.print(replay ? F("Replay ms: ") : F("Dry attempt ms: "));
  Serial.println(now-startedAt);
  if (!replay && !dryInterrupted)
    Serial.println(now-startedAt<=dryPracticeTargetMs ? F("Within practice target") : F("Over practice target"));
#if defined(__AVR__)
  Serial.print(F("Untouched RAM bytes: "));
  Serial.println(untouchedRam());
#endif
}
struct Reading { uint8_t mask; int error; }; // -112 left, +112 right
int pdCorrection(int error, int delta, uint32_t elapsed) {
  const int kp = replay ? replayProportionalPWM : proportionalPWM;
  const int kd = replay ? replayDerivativePWMms : derivativePWMms;
  // delta is the change over `elapsed` ms, so kd/elapsed keeps the derivative a rate.
  int dGain = elapsed > uint32_t(kd) ? 0 : int(kd / uint16_t(elapsed));
  // Multiply in 32-bit so sharp jumps (dGain * delta up to ~63,000) never overflow AVR 16-bit int.
  int32_t corr = (int32_t(kp) * error + int32_t(dGain) * delta) / 112;
  int32_t limit = int32_t(maxPWM) * 2;
  return int(constrain(corr, -limit, limit));
}
Reading sense() {
  uint16_t mass=0;
  int32_t moment=0;
  uint8_t mask=0;
  const bool needError = state==Follow || (state==Probe && passingStraight);
  for (uint8_t i=0;i<8;++i) {
    uint8_t p=reverseArray ? 7-i : i;
    // Discard first read after switching MUX channels so unbuffered IR arrays settle cleanly at 500 kHz ADC clock.
    if (fastAdcPrescaler) (void)analogRead(inputPins[p]);
    int32_t scaled=int32_t(analogRead(inputPins[p])-cal.black[p])*adcGain[p];
    uint8_t value=scaled<=0 ? 0 : scaled>=255L*4096 ? 255 : uint8_t((scaled+2048)>>12);
    uint8_t lane=1U<<i;
    if (value>=((activeMask & lane) ? whiteOff : whiteOn)) mask |= lane;
    if (needError && value>valueFloor) {
      uint8_t weight=value-valueFloor;
      mass+=weight;
      moment+=int32_t(weight)*(int(i)*32-112);
    }
  }
  activeMask=mask;
  return {mask,mass ? int(moment/mass) : 0};
}
void tick(uint32_t now, uint32_t elapsed) {
  // Leg odometry: every mapped dry-run leg; on replay the look-ahead legs and the
  // approach into each junction (arc start is measured by distance).
  const bool countLeg = state!=Pivot && state!=BackOff &&
      ((!replay && mapActive) || (replay && (state==Probe || (useLookAhead && legCmValid && state==Follow))));
  if (countLeg) {
    // Saturate implausibly long legs, so mapping can fall back without wrapping.
    int16_t effectiveDuty = forwardDuty > motorDeadbandPWM ? int16_t(forwardDuty - motorDeadbandPWM) : 0;
    const int32_t limit=256L*dutyMsPerCm;
    if (elapsed>uint32_t(limit/maxPWM)) legDutyMs=limit;
    else { legDutyMs+=int32_t(elapsed)*effectiveDuty; if (legDutyMs>limit) legDutyMs=limit; }
  }
  Reading r=sense();
  bool center=r.mask & 0x18;
  bool left=(r.mask & 0x03)==0x03, right=(r.mask & 0xc0)==0xc0;
  bool broad=(r.mask & 0x7e)==0x7e && (r.mask & 0x81);
  uint32_t age=now-stateAt;
  if (state==Parking) {
    if (broad) {
      blankAt=0;
      if (now-broadAt>=finishTravelMs) finish(now);
    } else {
      if (!blankAt) blankAt=now;
      if (now-blankAt>=settleMs || now-broadAt>=finishTravelMs) {
        if ((r.mask & 0x18) && !(r.mask & 0xc3)) {
          // A lone centred line again: that was a wide crossing, not the box.
          digitalWrite(red,LOW);
          fail(F("Crossing mistaken for finish"));
        } else {
          // Black or one-sided white: drifted over the box edge. The box was
          // confirmed for finishMs, so the run is complete and the LED stays lit.
          finish(now);
        }
      }
    }
    return;
  }
  if (state==BackOff) {
    // Reverse to where the box was first seen, then turn back into the corridor.
    backTarget-=int32_t(elapsed)*probePWM;
    if (backTarget<=0) {
      course.depart(Back);
      legDutyMs=0;
      startTurn(Back,false,false,now,false);
    } else if (age>turnTimeoutMs) fail(F("Back-off timeout"));
    return;
  }
  if (state==Pivot) {
    if (!center) sawGap=true;
    if (age>turnTimeoutMs) { fail(F("Turn timeout")); return; }
    if (inArc) {
      if (age>=arcMinMs && center && !left && !right) {
        if (!centeredAt) centeredAt=now;
        if (now-centeredAt>=settleMs) {
          // The arc leaves the axle ~arcExitCm along the new corridor.
          legDutyMs=int32_t(arcExitCm)*dutyMsPerCm;
          follow(now);
          drive(runReplayPWM,runReplayPWM);
        }
      } else centeredAt=0;
      return;
    }
    if (skipPivotExit) {
      if (sawGap && age>=quarterMinMs && center && !left && !right) {
        if (!centeredAt) centeredAt=now;
        if (now-centeredAt>=settleMs) passedSideLine=true;
      } else centeredAt=0;
      if (passedSideLine && !center) skipPivotExit=false;
      return;
    }
    if (sawGap && age>=(turning==Back ? backMinMs : quarterMinMs) && center && !left && !right) {
      if (!centeredAt) centeredAt=now;
      if (now-centeredAt>=settleMs) {
        legDutyMs=0;
        follow(now);
        int sp = replay ? runReplayPWM : probePWM;
        drive(sp,sp);
      }
    } else centeredAt=0;
    return;
  }
  bool leftSeen=left && (lastMask & 3)==3;
  bool rightSeen=right && (lastMask & 0xc0)==0xc0;
  bool allowJunction = age>=postTurnBlankMs;
  if (replay && useLookAhead && legCmValid && stepIndex<CourseMap::capacity && legCm[stepIndex]>0) {
    // Ignore junction-like marks over the first part of a known leg. Side sensors
    // see the next junction ~8 cm before the axle reaches it, so stop gating
    // 11 cm before the stored leg end even if odometry runs a little long.
    uint8_t leg=legCm[stepIndex];
    uint8_t minBlankCm = uint8_t((uint16_t(leg)*2)/5);
    if (minBlankCm>8) minBlankCm=8;
    if (leg<=11) minBlankCm=0;
    else if (minBlankCm>leg-11) minBlankCm=leg-11;
    if (legDutyMs < int32_t(minBlankCm)*dutyMsPerCm) allowJunction=false;
  }
  if (state==Follow && allowJunction && ((r.mask|lastMask)&0x18) && (leftSeen || rightSeen)) {
    state=Probe;
    stateAt=now;
    age=0;
    sawLeft=sawRight=false;
    broadAt=centeredAt=0;
    centerHistory=0;
    probeStartDuty=legDutyMs;
    passingStraight = replay && stepIndex<route.length && route.at(stepIndex)==Straight;
  }
  lastMask=r.mask;
  if (state==Probe) {
    centerHistory=((centerHistory<<1) | center) & 7;
    sawLeft |= leftSeen;
    sawRight |= rightSeen;
    const bool arcNext = replay && arcsOn && !passingStraight && stepIndex<route.length &&
                         (route.at(stepIndex)==Left || route.at(stepIndex)==Right);
    if (passingStraight) {
      if (center && !left && !right) {
        int delta = haveError ? r.error - previousError : 0;
        int correction = pdCorrection(r.error, delta, elapsed);
        haveError = true;
        previousError = r.error;
        steer(runReplayStraightPWM, correction);
      } else {
        // Hold heading straight across 1-sided T-branches rather than steering into the branch.
        haveError = false;
        drive(runReplayStraightPWM, runReplayStraightPWM);
      }
    } else if (arcNext) {
      drive(arcApproachPWM,arcApproachPWM);
    } else {
      drive(probePWM,probePWM);
    }
    if (broad) {
      // The box node sits where the axle was when the box was first seen.
      if (!broadAt) { broadAt=now; boxLegDuty=legDutyMs; }
      if (now-broadAt>=finishMs) {
        if (replay && stepIndex!=route.length) { fail(F("Finish before end of route")); return; }
        if (!replay && mapActive && !course.atGoal())
          mapActive=course.arrive(0,uint16_t(boxLegDuty<=0 ? 0 : (boxLegDuty+dutyMsPerCm/2)/dutyMsPerCm),true);
        if (!replay && exploreMode && !dryInterrupted && !goalSaved && mapActive && course.atGoal()) {
          // Save the route found so far, then look for a shorter one if time allows.
          // Stop first: EEPROM writes block for up to ~0.35 s.
          halt();
          saveRoute(true);
          goalSaved=routeValid;
          uint32_t used=now-startedAt;
          if (goalSaved && course.worthExploring() && used+used/2 < dryBudgetMs) {
            state=BackOff;
            stateAt=now;
            backTarget=legDutyMs-boxLegDuty;
            drive(-probePWM,-probePWM);
            return;
          }
        }
        digitalWrite(red,HIGH);
        state=Parking;
        blankAt=0;
        drive(parkPWM,parkPWM);
        return;
      }
    } else broadAt=0;
    // A verified straight replay exit skips the slowdown and axle-alignment wait.
    if (passingStraight && center && !left && !right) {
      if (!centeredAt) centeredAt=now;
      if (now-centeredAt>=settleMs) {
        ++stepIndex;
        // The axle is still ~straightPassLagCm short of the junction centre.
        legDutyMs=-int32_t(straightPassLagCm)*dutyMsPerCm;
        follow(now,true);
        return;
      }
    } else centeredAt=0;
    if (arcNext) {
      int32_t since=legDutyMs-probeStartDuty;
      const int32_t startAt=int32_t(arcStartMm)*dutyMsPerCm/10;
      if (since>=startAt && since<startAt+int32_t(dutyMsPerCm)) {
        Turn move = route.at(stepIndex);
        // If the stored side has not been seen yet, wait; past the window the
        // axle-aligned pivot below decides (and checks the exit) instead.
        if ((move==Left && sawLeft) || (move==Right && sawRight)) {
          ++stepIndex;
          legDutyMs=0;
          startTurn(move,sawLeft,sawRight,now,true);
          return;
        }
      }
    }
    if (age>=probeMs && !broad) {
      // One noisy centre sample at axle alignment must not change the map.
      bool straight=centerHistory==3 || centerHistory==5 || centerHistory>=6;
      choose(sawLeft,straight,sawRight,now);
    }
    return;
  }
  if (!r.mask) {
    straightSince=0;
    haveError=false;
    if (!blankAt) blankAt=now;
    uint32_t blank=now-blankAt;
    if (abs(previousError)>48) {
      // A line which slid off the side is weak evidence for a dead end:
      // arc toward the last sighting, then pivot that way, then give up.
      if (blank<lineRecoveryMs) {
        int steer=previousError>0 ? probePWM/2 : -probePWM/2;
        drive(probePWM+steer,probePWM-steer);
      } else if (blank<lineRecoveryMs+lineSearchMs) {
        int sp=previousError>0 ? pivotPWM : -pivotPWM;
        drive(sp,-sp);
      } else fail(F("Line lost off side"));
    } else {
      drive(probePWM,probePWM);
      if (blank>=deadEndMs) choose(false,false,false,now);
    }
    return;
  }
  blankAt=0;
  const int baseMin=replay ? runReplayPWM : learnPWM;
  const int baseMax=replay ? runReplayStraightPWM : learnStraightPWM;
  int delta=haveError ? r.error-previousError : 0;
  int base=baseMin;
  // One noisy off-centre tick must not drop the speed ramp.
  bool steady=center && !left && !right && abs(r.error)<=22 && abs(delta)<=12;
  if (steady) straightMiss=0;
  else if (straightMiss<255) ++straightMiss;
  if (straightMiss>=straightMissTicks) straightSince=0;
  else if (steady && !straightSince) straightSince=now;
  if (straightSince) {
    uint32_t held=now-straightSince;
    base=held>=straightRampMs ? baseMax : baseMin+int(int32_t(held)*(baseMax-baseMin)/straightRampMs);
  }
  if (replay && useLookAhead && legCmValid && stepIndex<route.length &&
      route.at(stepIndex)!=Straight && legCm[stepIndex]>0) {
    int32_t travelledCm=legDutyMs/int32_t(dutyMsPerCm);
    if (travelledCm+lookAheadBrakingCm>=legCm[stepIndex] && base>runReplayPWM)
      base=runReplayPWM;
  }
  int correction=pdCorrection(r.error, delta, elapsed);
  haveError=true;
  previousError=r.error;
  steer(base,correction);
}
// Built-in LED. While stationary it always says what the next tap will do:
//   steady            route saved: tap = replay (actual run)
//   1 Hz, half on     no route: tap = dry run from START (route is saved)
//   4 Hz              dry run was interrupted: tap = checkpoint explore (not saved),
//                     double tap = fresh dry run from START (saved)
//   10 Hz flicker     fault, for faultBlinkMs, then the pattern above
// Holding the button: off until recalHoldMs (recalibrate, keep route), on until
// wipeHoldMs, then flicker (release = recalibrate and clear the route).
bool statusLight(uint32_t now) {
  if (moving()) return false;
  if (pressed && !ignoreRelease) {
    uint32_t held=now-downAt;
    return held>=wipeHoldMs ? now%100<50 : held>=recalHoldMs;
  }
  uint16_t phase=now%1000;
  if (state==WhiteSample) return phase<140;
  if (state==BlackSample) return phase<140 || (phase>=280 && phase<420);
  if (state==Fault && now-faultAt<faultBlinkMs) return now%100<50;
  if (routeValid) return true;
  if (dryInterrupted) return now%250<125;
  return phase<500;
}
} // namespace

void setup() {
  const uint8_t outputs[]={4,5,6,7,8,9,10,red,status};
  for (uint8_t p:outputs) pinMode(p,OUTPUT);
  halt();
  pinMode(button,INPUT_PULLUP);
  Serial.begin(115200);
#if defined(__AVR__)
  paintStack();
#endif
#if defined(__AVR__) && defined(ADCSRA)
  if (fastAdcPrescaler) ADCSRA=(ADCSRA & ~0x07) | 0x05; // 500 kHz ADC clock
#endif
  bool calibrated=record(calAddress,&cal,sizeof(cal),0xC1,false) && goodContrast();
  routeValid=calibrated && loadRoute();
  legCmValid=routeValid && EEPROM.read(pathAddress)==routeTag &&
             record(legAddress,legCm,sizeof(legCm),legTag,false);
  dryInterrupted=!routeValid && EEPROM.read(dryFlagAddress)==0xDA;
  state=calibrated ? Idle : WhiteSample;
  pendingStartAt=0;
  pendingCheckpoint=false;
  wipeOnCal=false;
  pinMode(safeJumperPin,INPUT_PULLUP);
  pinMode(exploreJumperPin,INPUT_PULLUP);
  lastTick=millis();
  statusLit=false;
  digitalWrite(status,LOW);
  digitalWrite(red,LOW);
}
void loop() {
  uint32_t now=millis();
  uint32_t elapsed=now-lastTick;
  if (elapsed<tickMs) return;
  lastTick=now;
  bool wasMoving=moving();
  handleButton(now);
  // Start once the hand is clear; a checkpoint tap waits out the double-tap window.
  if (pendingStartAt && !rawButton &&
      now-pendingStartAt>=(pendingCheckpoint ? uint32_t(doubleTapMs) : uint32_t(startDelayMs)))
    startRun(now);
  bool light=statusLight(now);
  if (light!=statusLit) { statusLit=light; digitalWrite(status,light); }
  if (wasMoving && moving()) tick(now,elapsed);
}
