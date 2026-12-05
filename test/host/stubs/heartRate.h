#pragma once
#include "Arduino.h"
// Stub: simple peak detector. The real SparkFun checkForBeat() is a different algorithm.
inline bool checkForBeat(long s) {
  static long prev = 0; static bool rising = false; static double mean = 0;
  mean = mean == 0 ? s : mean * 0.98 + s * 0.02;
  bool beat = false;
  if (s > prev) rising = true;
  else if (rising && s < prev) { rising = false; if (prev > mean) beat = true; }
  prev = s; return beat;
}
