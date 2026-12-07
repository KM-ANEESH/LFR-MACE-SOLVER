#include <Arduino.h>
#include <EEPROM.h>
#include <string.h>
#include "Settings.h"
#include "Route.h"
#include "CourseMap.h"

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
enum State { Idle, WhiteSample, BlackSample, Follow, Probe, Pivot, Parking, Finished, Fault };
State state;
bool dryInterrupted = false;
bool replay, routeValid, legCmValid, pressed, rawButton, sawGap, sawLeft, sawRight;
bool mapActive, traceValid, powered, haveError, statusLit;
bool skipPivotExit, passedSideLine, passingStraight, inArc;
uint8_t stepIndex;
uint32_t changed, downAt, stateAt, lastTick, broadAt, centeredAt, blankAt;
uint32_t startedAt, straightSince, legDutyMs;
uint8_t lastMask, activeMask, forwardDuty, centerHistory;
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
void halt() {
  digitalWrite(standby,LOW);
  analogWrite(leftMotor.pwm,0);
  analogWrite(rightMotor.pwm,0);
  powered=false;
  forwardDuty=0;
}
bool moving() { return state==Follow || state==Probe || state==Pivot || state==Parking; }
void fail(const __FlashStringHelper *reason) {
  halt();
  if (moving() && !replay) dryInterrupted=true;
  state=Fault;
  digitalWrite(red,LOW);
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
  previousError=0;
  haveError=false;
  inArc=false;
  passingStraight=false;
}
void releaseButton(uint32_t now, uint32_t duration) {
  if (duration>=2000) {
    halt();
    digitalWrite(red,LOW);
    state=WhiteSample;
    Serial.println(F("Calibration: tap on white, then tap on black"));
  } else if (state==WhiteSample) {
    capture(cal.white);
    state=BlackSample;
  } else if (state==BlackSample) {
    capture(cal.black);
    if (!goodContrast()) { state=WhiteSample; return; }
    EEPROM.update(pathAddress,0);
    EEPROM.update(legAddress,0);
    routeValid=false;
    legCmValid=false;
    EEPROM.update(dryFlagAddress,0);
    dryInterrupted=false;
    record(calAddress,&cal,sizeof(cal),0xC1,true);
    state=Idle;
  } else if (state==Idle || state==Finished || state==Fault) {
    replay=routeValid;
    if (!replay) {
      route.length=0;
      course.reset();
      mapActive=!dryInterrupted;
      traceValid=true;
      EEPROM.update(dryFlagAddress,0xDA);
    }
    stepIndex=0;
    activeMask=0;
    legDutyMs=0;
    startedAt=now;
    digitalWrite(red,LOW);
    follow(now);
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
    const uint16_t cm = (legDutyMs + dutyMsPerCm/2)/dutyMsPerCm;
    if (mapActive) mapActive=course.arrive(exits,cm) && course.explore(move);
    if (mapActive) course.depart(move);
    else move=left ? Left : straight ? Straight : right ? Right : Back;
    if (traceValid) traceValid=route.append(move);
    if (!traceValid && !mapActive) { fail(F("No route storage")); return; }
  }
  legDutyMs=0;
  if (move==Straight) {
    bool keep = replay && straightSince != 0;
    follow(now, keep);
    int sp = replay ? replayStraightPWM : probePWM;
    drive(sp,sp);
    return;
  }
  startTurn(move,left,right,now,false);
}
void finish(uint32_t now) {
  halt();
  if (!replay && !dryInterrupted) {
    uint16_t cm=(legDutyMs + dutyMsPerCm/2)/dutyMsPerCm;
    memset(legCm,0,sizeof(legCm));
    bool planned=mapActive && course.arrive(0,cm,true) && course.plan(route,preferShortestDistance,legCm);
    if (planned || traceValid) {
      routeValid=record(pathAddress,&route,sizeof(route),routeTag,true);
      legCmValid=routeValid && planned && record(legAddress,legCm,sizeof(legCm),legTag,true);
      if (!legCmValid) EEPROM.update(legAddress,0);
    }
    Serial.println(planned ? F("Mapped route") : traceValid ? F("Travelled route") : F("Route unavailable"));
  }
  if (routeValid) EEPROM.update(dryFlagAddress,0);
  state=Finished;
  Serial.print(replay ? F("Replay ms: ") : F("Dry attempt ms: "));
  Serial.println(now-startedAt);
  if (!replay && !dryInterrupted)
    Serial.println(now-startedAt<=dryPracticeTargetMs ? F("Within practice target") : F("Over practice target"));
}
struct Reading { uint8_t mask; int error; }; // -112 left, +112 right
int pdCorrection(int error, int delta, uint32_t elapsed) {
  int dGain = elapsed > derivativePWMms ? 0 : int(derivativePWMms / uint16_t(elapsed));
  // Multiply in 32-bit so sharp jumps (dGain * delta up to ~63,000) never overflow AVR 16-bit int.
  int32_t corr = (int32_t(proportionalPWM) * error + int32_t(dGain) * delta) / 112;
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
    if (needError) {
      mass+=value;
      moment+=int32_t(value)*(int(i)*32-112);
    }
  }
  activeMask=mask;
  return {mask,mass ? int(moment/mass) : 0};
}
void tick(uint32_t now, uint32_t elapsed) {
  if (state!=Pivot && ((!replay && mapActive) || (replay && useLookAhead && legCmValid && state==Follow))) {
    // Saturate implausibly long legs, so mapping can fall back without wrapping.
    uint16_t effectiveDuty = forwardDuty > motorDeadbandPWM ? uint16_t(forwardDuty - motorDeadbandPWM) : 0;
    const uint32_t limit=256UL*dutyMsPerCm;
    if (elapsed>limit/maxPWM) legDutyMs=limit;
    else { legDutyMs+=elapsed*effectiveDuty; if (legDutyMs>limit) legDutyMs=limit; }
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
      if (now-blankAt>=settleMs || now-broadAt>=finishTravelMs)
        fail(F("Left white box before parking"));
    }
    return;
  }
  if (state==Pivot) {
    if (!center) sawGap=true;
    if (age>turnTimeoutMs) { fail(F("Turn timeout")); return; }
    if (inArc) {
      if (age>=arcMinMs && center && !left && !right) {
        if (!centeredAt) centeredAt=now;
        if (now-centeredAt>=settleMs) {
          legDutyMs=0;
          follow(now);
          drive(replayPWM,replayPWM);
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
        int sp = replay ? replayPWM : probePWM;
        drive(sp,sp);
      }
    } else centeredAt=0;
    return;
  }
  bool leftSeen=left && (lastMask & 3)==3;
  bool rightSeen=right && (lastMask & 0xc0)==0xc0;
  bool allowJunction = age>=postTurnBlankMs;
  if (replay && useLookAhead && legCmValid && stepIndex<CourseMap::capacity && legCm[stepIndex]>0) {
    uint8_t minBlankCm = uint8_t((uint16_t(legCm[stepIndex])*2)/5);
    if (minBlankCm>8) minBlankCm=8;
    if (legDutyMs < uint32_t(minBlankCm)*dutyMsPerCm) allowJunction=false;
  }
  if (state==Follow && allowJunction && ((r.mask|lastMask)&0x18) && (leftSeen || rightSeen)) {
    state=Probe;
    stateAt=now;
    age=0;
    sawLeft=sawRight=false;
    broadAt=centeredAt=0;
    centerHistory=0;
    passingStraight = replay && stepIndex<route.length && route.at(stepIndex)==Straight;
  }
  lastMask=r.mask;
  if (state==Probe) {
    centerHistory=((centerHistory<<1) | center) & 7;
    sawLeft |= leftSeen;
    sawRight |= rightSeen;
    if (passingStraight) {
      if (center && !left && !right) {
        int delta = haveError ? r.error - previousError : 0;
        int correction = pdCorrection(r.error, delta, elapsed);
        haveError = true;
        previousError = r.error;
        drive(replayStraightPWM + correction, replayStraightPWM - correction);
      } else {
        // Hold heading straight across 1-sided T-branches rather than steering into the branch.
        haveError = false;
        drive(replayStraightPWM, replayStraightPWM);
      }
    } else if (replay && useArcTurns && stepIndex<route.length && route.at(stepIndex)!=Straight) {
      drive(arcApproachPWM,arcApproachPWM);
    } else {
      drive(probePWM,probePWM);
    }
    if (broad) {
      if (!broadAt) broadAt=now;
      if (now-broadAt>=finishMs) {
        if (replay && stepIndex!=route.length) { fail(F("Finish before end of route")); return; }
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
        legDutyMs=0;
        follow(now,true);
        return;
      }
    } else centeredAt=0;
    if (replay && useArcTurns && !passingStraight && stepIndex<route.length && !broad && age>=arcDelayMs) {
      Turn move = route.at(stepIndex++);
      if ((move==Left && !sawLeft) || (move==Right && !sawRight)) {
        fail(F("Stored exit missing"));
        return;
      }
      legDutyMs=0;
      startTurn(move,sawLeft,sawRight,now,true);
      return;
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
    if (abs(previousError)>48) {
      // A line which slid off the side is weak evidence for a dead end.
      int steer=previousError>0 ? probePWM/2 : -probePWM/2;
      drive(probePWM+steer,probePWM-steer);
      if (now-blankAt>=lineRecoveryMs) fail(F("Line lost off side"));
    } else {
      drive(probePWM,probePWM);
      if (now-blankAt>=deadEndMs) choose(false,false,false,now);
    }
    return;
  }
  blankAt=0;
  const int baseMin=replay ? replayPWM : learnPWM;
  const int baseMax=replay ? replayStraightPWM : learnStraightPWM;
  int delta=haveError ? r.error-previousError : 0;
  int base=baseMin;
  if (center && !left && !right && abs(r.error)<=22 && abs(delta)<=12) {
    if (!straightSince) straightSince=now;
    uint32_t held=now-straightSince;
    base=held>=straightRampMs ? baseMax : baseMin+int(int32_t(held)*(baseMax-baseMin)/straightRampMs);
  } else straightSince=0;
  if (replay && useLookAhead && legCmValid && stepIndex<route.length &&
      route.at(stepIndex)!=Straight && legCm[stepIndex]>0) {
    uint32_t travelledCm=legDutyMs/dutyMsPerCm;
    if (travelledCm+lookAheadBrakingCm>=legCm[stepIndex] && base>replayPWM)
      base=replayPWM;
  }
  int correction=pdCorrection(r.error, delta, elapsed);
  haveError=true;
  previousError=r.error;
  drive(base+correction,base-correction);
}
} // namespace

void setup() {
  const uint8_t outputs[]={4,5,6,7,8,9,10,red,status};
  for (uint8_t p:outputs) pinMode(p,OUTPUT);
  halt();
  pinMode(button,INPUT_PULLUP);
  Serial.begin(115200);
#if defined(__AVR__) && defined(ADCSRA)
  if (fastAdcPrescaler) ADCSRA=(ADCSRA & ~0x07) | 0x05; // 500 kHz ADC clock
#endif
  bool calibrated=record(calAddress,&cal,sizeof(cal),0xC1,false) && goodContrast();
  routeValid=calibrated && loadRoute();
  legCmValid=routeValid && EEPROM.read(pathAddress)==routeTag &&
             record(legAddress,legCm,sizeof(legCm),legTag,false);
  dryInterrupted=!routeValid && EEPROM.read(dryFlagAddress)==0xDA;
  state=calibrated ? Idle : WhiteSample;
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
  bool light=false;
  if (state==WhiteSample) light=now%1000<140;
  if (state==BlackSample) light=now%1000<140 || (now%1000>=280 && now%1000<420);
  if (state==Fault) light=now%200<100;
  if (state==Idle || state==Finished) light=true;
  if (light!=statusLit) { statusLit=light; digitalWrite(status,light); }
  if (wasMoving && moving()) tick(now,elapsed);
}
