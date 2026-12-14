#!/bin/sh
# Satellites: OK on a satellite puts the VFO in FM on its two links, whatever the radio was on (a DMR VFO stayed DMR and
# the split made it a DMR repeater: "Repeater didn't answer" and the two fail tones); leaving the satellite puts back
# what the radio was on. "rfhz" prints the receiver's frequency, the mode (0 FM, 1 DMR) and 1 while transmitting.
# SO-50 is the third row on 14 Dec 2026 18:05 UTC from San Sebastian. Needs build/sim.
sim=${SIM:-build/sim}; fails=0; n=0
P="v0=0,v1=4,x254=3"
SO50="gpsat:43.32,-1.98 utc:261214180500 t:2000 open:208 t:2000 down down ok t:500"
run() { SIM_FLASH=/nonexistent SIM_CODEC=1 SIM_POKE="$P" $sim "$1" /tmp/sat_test.rgb565 2>/dev/null | tr -d '\n'; }
check() { n=$((n+1)); if [ "$2" = "$3" ]; then echo "ok   $1"; else echo "FAIL $1: got $2, want $3"; fails=$((fails+1)); fi; }
check "a DMR VFO: OK on SO-50 is FM, PTT sends FM" "$(run "vfo:438500000 vfomode:1 t:500 $SO50 rfhz ok t:500 rfhz PTT t:500 rfhz PTTUP t:300")" "438500000 1 0|436789974 0 0|436789974 0 1|"
check "Back from the satellite: the DMR VFO again" "$(run "vfo:438500000 vfomode:1 t:500 $SO50 ok t:500 back t:300 rfhz")" "438500000 1 0|"
check "leaving the app: the DMR VFO again" "$(run "vfo:438500000 vfomode:1 t:500 $SO50 ok t:500 back t:300 back t:300 rfhz")" "438500000 1 0|"
check "an FM VFO: back to it, frequency and mode" "$(run "vfo:145500000 vfomode:0 t:500 $SO50 ok t:500 back t:300 rfhz")" "145500000 0 0|"
check "only looking (no OK): the radio isn't touched" "$(run "vfo:438500000 vfomode:1 t:500 $SO50 back t:300 rfhz")" "438500000 1 0|"
echo "$n checks, $fails failed"; [ $fails = 0 ]
