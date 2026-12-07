#pragma once
#include <stdint.h>

// Logical channel 0 is on the robot's left, looking forward.
constexpr bool reverseArray = false;
constexpr int leftSign = 1, rightSign = 1;

// Speeds (0..255). Tuned for 6 V 300 RPM N20 motors with 43.5 mm wheels.
constexpr int learnPWM = 135, replayPWM = 185, probePWM = 130, pivotPWM = 155;
constexpr int learnStraightPWM = 185, replayStraightPWM = 245, parkPWM = 160, maxPWM = 255;

constexpr unsigned tickMs = 2, settleMs = 12, straightRampMs = 110;
constexpr bool fastAdcPrescaler = true;                 // 500 kHz ADC clock on AVR (~26 us/read)
constexpr bool useShortBrake = true;                    // TB6612 active brake (IN1=IN2=HIGH) on zero drive
constexpr int minContrast = 80;                         // raw ADC counts
constexpr uint8_t whiteOn = 145, whiteOff = 120;        // calibrated range 0..255
constexpr int proportionalPWM = 95, derivativePWMms = 560;          // dry run
constexpr int replayProportionalPWM = 95, replayDerivativePWMms = 560; // replay: tune separately
constexpr uint8_t valueFloor = 20;                      // ignore faint reflections in the line position
constexpr uint8_t straightMissTicks = 3;                // a spike and its rebound both read unsteady

// Initial values for the 66 mm sensor lead. Measure with the assembled bot.
constexpr unsigned probeMs = 235, finishMs = 185;
// A dead end needs ~3 cm of black at probePWM, so a tape joint is not a dead end.
constexpr uint8_t deadEndCm = 3;
constexpr unsigned lineRecoveryMs = 95;                 // steer toward the last sighting first,
constexpr unsigned lineSearchMs = 600;                  // then pivot that way before giving up
constexpr unsigned quarterMinMs = 115, backMinMs = 260, turnTimeoutMs = 2000;
constexpr unsigned postTurnBlankMs = 45;                // ignore corner edges right after a turn

// Replay arc-turn and look-ahead profiling (preserves momentum around 90 deg corners).
constexpr bool useArcTurns = true;
// Side sensors see the branch edge with the axle ~81 mm before the junction centre.
// The 235/-15 arc has a ~49 mm axle radius, so start it ~32 mm later; the axle then
// leaves the arc ~5 cm along the new corridor. Measured by distance, not time, so
// T, + and one-sided junctions behave alike.
constexpr uint8_t arcStartMm = 32, arcExitCm = 5;
constexpr unsigned arcMinMs = 225;
constexpr int arcApproachPWM = 145, arcOuterPWM = 235, arcInnerPWM = -15;
// A straight replay pass is confirmed with the axle ~5 cm before the junction centre.
constexpr uint8_t straightPassLagCm = 5;
constexpr bool useLookAhead = true;
constexpr uint8_t lookAheadBrakingCm = 14;              // slow toward replayPWM before planned turns

// The axle is behind the optical bar when the first side exit is seen.
// Accumulate effective forward PWM * milliseconds between axle positions.
// Set motorDeadbandPWM after measuring stall/start PWM under load (0 = ideal linear model).
constexpr uint16_t dutyMsPerCm = 4200;
constexpr uint8_t motorDeadbandPWM = 0;
constexpr unsigned deadEndMs = (uint32_t(deadEndCm)*dutyMsPerCm + probePWM - 1)/probePWM;
// From first wide-white reading: 6.6 cm sensor lead puts the axle 13.4 cm inside
// the 40 cm box, leaving 6.7 cm behind the CAD deck tail and ~19 cm ahead of the nose.
constexpr uint8_t finishTravelCm = 20;
constexpr uint32_t finishTravelMs = (uint32_t(finishTravelCm)*dutyMsPerCm+parkPWM-1)/parkPWM;
constexpr uint8_t nearJunctionCm = 4;                   // base loop-closure tolerance
// Dead-reckoning error assumed per cm travelled. Loop closure tolerates this much
// error over the loop being closed (mapped distance back + new corridor), up to maxMatchCm.
constexpr uint8_t odometryDriftPct = 6, maxMatchCm = 15;
constexpr uint8_t unseenEntryPenaltyCm = 3;             // per exit that differs between two visits

// Button gestures (stationary bot). Hold >= recalHoldMs: recalibrate, keep the route.
// Hold >= wipeHoldMs: recalibrate and forget the route (new maze). After an interrupted
// dry run, a double tap within doubleTapMs means "placed at START".
constexpr uint16_t recalHoldMs = 2000, wipeHoldMs = 5000, doubleTapMs = 500;
constexpr uint16_t faultBlinkMs = 2000;                 // fault flicker, then show what the next tap does
constexpr uint16_t startDelayMs = 200;                  // hand clear of the bot before it moves

// Jumpers to GND, read at every start, so behaviour can change without reflashing
// (code changes after deposit are not allowed). Open = normal.
constexpr uint8_t safeJumperPin = 3;                    // SAFE: no arc turns, slower replay
constexpr int safeReplayPWM = 150, safeReplayStraightPWM = 190;
constexpr uint8_t exploreJumperPin = 11;                // explore past the finish for a shorter route
// Explore-after-finish: when the box is first reached, the route is saved, then the bot
// backs out and explores only exits that could still shorten it, heading back to the
// box once nothing useful is left or dryBudgetMs would be exceeded. Ask the organisers
// whether leaving the box is allowed before using it.
constexpr uint32_t dryBudgetMs = 150000UL;
constexpr uint8_t learnCsPerCm = 3, replayCsPerCm = 2;  // centiseconds/cm for explore & replay planning
constexpr uint8_t quarterTurnCs = 22, aboutTurnCs = 42; // added pivot/acquisition cost
constexpr bool preferShortestDistance = true;           // official shortest-path points
constexpr uint32_t dryPracticeTargetMs = 120000UL;      // timing report, no cutoff
