#pragma once
#include <stdint.h>

// Logical channel 0 is on the robot's left, looking forward.
constexpr bool reverseArray = false;
constexpr int leftSign = 1, rightSign = 1;

// Speeds (0..255). Tuned for 6 V 300 RPM N20 motors with 40 mm wheels.
constexpr int learnPWM = 135, replayPWM = 185, probePWM = 130, pivotPWM = 155;
constexpr int learnStraightPWM = 185, replayStraightPWM = 245, parkPWM = 160, maxPWM = 255;

constexpr unsigned tickMs = 2, settleMs = 12, straightRampMs = 110;
constexpr bool fastAdcPrescaler = true;                 // 500 kHz ADC clock on AVR (~26 us/read)
constexpr bool useShortBrake = true;                    // TB6612 active brake (IN1=IN2=HIGH) on zero drive
constexpr int minContrast = 80;                         // raw ADC counts
constexpr uint8_t whiteOn = 145, whiteOff = 120;        // calibrated range 0..255
constexpr int proportionalPWM = 95, derivativePWMms = 560;

// Initial values for the 66 mm sensor lead. Measure with the assembled bot.
constexpr unsigned probeMs = 235, finishMs = 185, deadEndMs = 30;
constexpr unsigned lineRecoveryMs = 95;                 // blank following a strong sideways error
constexpr unsigned quarterMinMs = 115, backMinMs = 260, turnTimeoutMs = 1200;
constexpr unsigned postTurnBlankMs = 45;                // ignore corner edges right after a turn

// Replay arc-turn and look-ahead profiling (preserves momentum around 90 deg corners).
constexpr bool useArcTurns = true;
constexpr unsigned arcDelayMs = 35, arcMinMs = 225;
constexpr int arcApproachPWM = 145, arcOuterPWM = 235, arcInnerPWM = -15;
constexpr bool useLookAhead = true;
constexpr uint8_t lookAheadBrakingCm = 14;              // slow toward replayPWM before planned turns

// The axle is behind the optical bar when the first side exit is seen.
// Accumulate effective forward PWM * milliseconds between axle positions.
// Set motorDeadbandPWM after measuring stall/start PWM under load (0 = ideal linear model).
constexpr uint16_t dutyMsPerCm = 4200;
constexpr uint8_t motorDeadbandPWM = 0;
// From first wide-white reading: 6.6 cm sensor lead, 5.4 cm rear deck, plus margin.
constexpr uint8_t finishTravelCm = 16;
constexpr uint32_t finishTravelMs = (uint32_t(finishTravelCm)*dutyMsPerCm+parkPWM-1)/parkPWM;
constexpr uint8_t nearJunctionCm = 4;                   // base loop-closure tolerance
constexpr uint8_t learnCsPerCm = 3, replayCsPerCm = 2;  // centiseconds/cm for explore & replay planning
constexpr uint8_t quarterTurnCs = 22, aboutTurnCs = 42; // added pivot/acquisition cost
constexpr bool preferShortestDistance = true;           // official shortest-path points
constexpr uint32_t dryPracticeTargetMs = 120000UL;      // timing report, no cutoff
