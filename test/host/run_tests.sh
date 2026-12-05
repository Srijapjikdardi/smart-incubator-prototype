#!/usr/bin/env bash
# Dry run of the sketch on a PC with simulated sensors. Requires g++.
set -u
cd "$(dirname "$0")"
g++ -std=c++17 -Wall -Wextra -Wno-unused-parameter -g -fsanitize=address,undefined \
    -I stubs -o sim sim.cpp || exit 1
pass=0; fail=0
for s in normal body_high body_low airt_high airt_low hum_high hum_low hr_low hr_high spo2_low ds_fail dht_fail \
         no_finger hx_missing overweight max_missing hx_garbage priority pulse72 air_warmup air_spike; do
  if ./sim "$s"; then pass=$((pass+1)); else fail=$((fail+1)); fi
done
echo "== $pass passed, $fail failed =="
[ "$fail" -eq 0 ]
