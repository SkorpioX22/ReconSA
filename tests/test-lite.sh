#!/usr/bin/env bash
set -euo pipefail
repo="$(cd "$(dirname "$0")/.." && pwd)"
work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT
{
cat <<'EOF'
#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
enum { M_LOW, M_HIGH, M_GENLOW };
enum { EVT_UP=16, EVT_DOWN=32, SWEEP_REMOTE=4, SWEEP_SELFTEST=8, SWEEP_CALIBRATE=16 };
static struct { int mode; } setting;
static struct { int index; } markers[1];
static int active_marker, sweep_mode, sweep_points=101;
static uint32_t start=7000000, spacing=20000;
static float actual_t[101];
#define FREQ_IS_CW() (spacing==0)
#define IS_TRACES_ENABLED(flags) true
static uint32_t getFrequency(int i) {
  assert(i>=0 && i<sweep_points);
  return start+i*spacing;
}
EOF
sed '/^typedef struct { const char \*name/,$d' "$repo/recon_lite.inc"
cat <<'EOF'
int main(void) {
  assert(!strcmp(lite_step_names[0],"Auto") && !lite_band[0] && !lite_band[1]);
  markers[0].index=50;
  lite_step=1;
  markers[0].index=lite_move_marker(EVT_UP); assert(markers[0].index==50);
  markers[0].index=lite_move_marker(EVT_UP); assert(markers[0].index==51);
  markers[0].index=lite_move_marker(EVT_DOWN); assert(markers[0].index==50);
  markers[0].index=100; assert(lite_move_marker(EVT_UP)==100);
  for (int i=0;i<sweep_points;++i) actual_t[i]=-95;
  actual_t[50]=-45;
  recon_lite_sample(); assert(lite_peaks==1 && lite_hz[0]==8000000 && lite_db[0]==-45);
  actual_t[50]=-50;
  recon_lite_sample(); assert(lite_peaks==1 && lite_db[0]==-45);
  setting.mode=M_HIGH; start=432000000;
  recon_lite_sample(); assert(lite_peaks==2 && lite_hz[0]==433000000 && lite_high_mask==1);
  setting.mode=M_GENLOW; recon_lite_sample(); assert(lite_peaks==2);
  for (int i=0;i<9;++i) lite_record(14000000+1000*i,-61,0,false);
  assert(lite_peaks==8 && !lite_high_mask && lite_hz[7]==14001000);
  lite_record(14008000,-49,0,true);
  assert(lite_hz[0]==lite_hz[1] && lite_high_mask==1);
  puts("PASS: Lite marker step, limits, peak threshold, input isolation, and journal eviction");
}
EOF
} | gcc -Wall -Wextra -fsanitize=address,undefined -no-pie -O1 -x c -o "$work/test-lite" -
"$work/test-lite"
