#!/usr/bin/env bash
set -euo pipefail
repo=$(cd "$(dirname "$0")/.." && pwd)
output=${1:-}
if [[ -n "$output" ]]; then
  mkdir -p "$output"
  output=$(cd "$output" && pwd)
fi
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
cd "$work"
{
cat <<'EOF'
#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
typedef uint16_t pixel_t;
typedef uint64_t freq_t;
typedef unsigned systime_t;
enum {ST_START,ST_STOP,ST_CENTER,ST_SPAN};
#define START_MIN ((freq_t)1)
static freq_t test_max=6400000000ULL;
#define STOP_MAX test_max
#define sa_ST2US(n) (n)
static unsigned ticks;
#define chVTGetSystemTimeX() (ticks+=333000)
#define S2ST(t) ((t)*1000000u)
#define rtc_get_tr_bin() 0x000c1e00u
#define rtc_get_dr_bin() 0x001a0c11u
#define lcd_setBrightness(b) ((void)(b))
#define set_sweep_time_us(n) (setting.sweep_time_us=(n))
#define set_RBW(n) (setting.rbw_x10=(n))
#define __USE_SD_CARD__
typedef unsigned UINT,FSIZE_t,BYTE,FRESULT;
enum {FR_OK,FA_READ,FA_WRITE,FA_OPEN_APPEND=4,FA_OPEN_EXISTING=8,FA_CREATE_NEW=16,FR_NO_FILE=32,FA_CREATE_ALWAYS=64};
static int inserted;
static FILE *media[5],*handle;
static int cut_next_write;
static int card_slot(const char *name){
  if(!strcmp(name,"RSAP0.CFG"))return 2;
  if(!strcmp(name,"RSAP1.CFG"))return 3;
  if(!strcmp(name,"RSADET.CSV"))return 4;
  return strstr(name,"PIN")!=NULL;
}
#define SD_Inserted() inserted
#define f_mount(v,p,n) 0
#define fs_file handle
static int cardopen(const char *name,unsigned flags){
  int id=card_slot(name);
  if(media[id] && (flags&FA_CREATE_ALWAYS)){fclose(media[id]);media[id]=NULL;}
  if(!media[id] && (flags&FA_WRITE))media[id]=tmpfile();
  handle=media[id];if(!handle)return FR_NO_FILE;
  return fseek(handle,0,flags&FA_OPEN_APPEND?SEEK_END:SEEK_SET);
}
#define f_open(f,n,mode) cardopen(n,mode)
#define f_close(f) fflush(f)
#define f_lseek(f,n) fseek(f,n,SEEK_SET)
static int cardwrite(FILE *f,const void *s,UINT n,UINT *p){
  if(cut_next_write){n/=2;cut_next_write=0;}
  *p=fwrite(s,1,n,f);
  return ferror(f);
}
#define f_write(f,s,n,p) cardwrite(f,s,n,p)
#define f_read(f,s,n,p) ((*(p)=fread(s,1,n,f)),ferror(f))
static unsigned size_of_file(FILE *f){long x=ftell(f);fseek(f,0,SEEK_END);unsigned n=ftell(f);fseek(f,x,SEEK_SET);return n;}
#define f_size(f) size_of_file(f)
#define POINTS_COUNT 450
#define SPI_BUFFER_SIZE 2048
#define RGBHEX(v) ((((v)>>8)&0xf800)|(((v)>>5)&0x7e0)|(((v)>>3)&31))
#define LCD_BG_COLOR 0
#define REDRAW_AREA 1
#define REDRAW_FREQUENCY 2
#define REDRAW_CAL_STATUS 4
#define SWEEP_ENABLE 1
#define SWEEP_SELFTEST 8
#define SWEEP_REMOTE 16
#define SWEEP_CALIBRATE 4
#define SWEEP_CALIBRATE_HARMONIC 64
#define M_LOW 0
#define M_OFF 0
#define U_DBM 0
#define FREQUENCY_SHIFT 0
#define FREQ_IS_CW() false
#define IS_TRACES_ENABLED(t) true
#define plot_printf snprintf
#define get_attenuation() 0
#define adc_vbat_read() 4100
#define ili9341_set_background(x)
#define ili9341_clear_screen()
#define ili9341_bulk_finish()
#define ili9341_get_cell_buffer() spi_buffer
#define ili9341_bulk_continue ili9341_bulk
#define chThdSleepMilliseconds(ms) ((void)(ms))
int hwid=3, sweep_mode=1, sweep_points=450, redraw_request;
static struct {bool flip;} config;
static uint16_t actual_rbw_x10=8500;
struct {freq_t frequency0,frequency1;uint32_t rbw_x10;int mode,multi_band,waterfall,level_meter,listen,measurement,unit,frequency_offset,
 stored[4],subtract[4],normalized[4],external_gain,extra_lna,actual_sweep_time_us,sweep_time_us;} setting;
float actual_t[450];
uint16_t spi_buffer[2048], frame[320][480];
void set_sweep_points(int n){sweep_points=n;}
void recon_enable(bool enable);
void toggle_sweep(void){sweep_mode^=SWEEP_ENABLE;}
void set_sweep_frequency(int k,freq_t v){if(k==0)setting.frequency0=v;else setting.frequency1=v;}
freq_t get_sweep_frequency(int k){return k==0?setting.frequency0:setting.frequency1;}
freq_t getFrequency(int i){assert(i>=0 && i<sweep_points);return setting.frequency0+i*(setting.frequency1-setting.frequency0)/(sweep_points-1);}
void ili9341_bulk(int x,int y,int w,int h){
  assert(x>=0 && y>=0 && x+w<=480 && y+h<=320 && w*h<=2048);
  for(int r=0;r<h;r++)memcpy(&frame[y+r][x],spi_buffer+r*w,2*w);
}
EOF
sed '/^#include "\(ch\|hal\|nanovna\).h"/d' "$repo/recon.c"
cat <<'EOF'
#define TINYSA4
#define REDRAW_BATTERY 8
static int stock_frames;
static void draw_all(bool flush){assert(flush);++stock_frames;}
void
EOF
sed -n '/^plot_init(void)/,/^}/p' "$repo/plot.c"
cat <<'EOF'
static int push_event,release_event;
#define btn_check() push_event
#define btn_wait_release() release_event
#define READ_PORT() 0
#define BIT_PUSH 2
#define BUTTON_MASK 14
#define recon_menu() ((void)0)
static unsigned last_button,last_button_down_ticks;
EOF
sed -n '/^#define EVT_BUTTON_SINGLE_CLICK /,/^#define EVT_REPEAT /p' "$repo/ui.c"
echo 'static void'
sed -n '/^ui_process_normal_lever(void)/,/^  if (status != 0) {/p' "$repo/ui.c" | sed '$d'
echo '}'
cat <<'EOF'
static void snapshot(const char *name){
  FILE *file=fopen(name,"wb");assert(file);fwrite(frame,1,sizeof frame,file);fclose(file);
}
extern void recon_save_settings(void) __attribute__((weak));
static void (*volatile save_settings)(void)=recon_save_settings;

static void settings_power_cycle(void){
  portrait=false;theme=FIELD;contrast=3;display=0;waterfall=false;
  brightness=0;sensitivity=8;region=0;npins=nignored=0;bank=0;
  jog_step=last_band=last_band_region=journal_count=0;
  setting.frequency0=5000000;setting.frequency1=900000000;
  sweep_points=450;setting.rbw_x10=0;
  recon_boot();
}

int main(void) {
#ifdef RECON_ZS407
  hwid=103;
#elif defined(RECON_ZS405)
  hwid=1;
#endif
  setting.frequency1=900000000;
#ifdef RECON_ZS405
  setting.frequency1=800000000;
#endif
  setting.actual_sweep_time_us=702000;
  plot_init();assert(stock_frames==1);
  stock_frames=0;
  recon_boot();recon_enable(true);
  plot_init();assert(stock_frames==0);
#ifdef RECON_ZS407
  hwid=3;assert(!recon_active());
  hwid=1;assert(!recon_active());
  hwid=0;assert(!recon_active());
  hwid=103;assert(recon_active());
#endif
  snapshot("logo.raw");
  int dots[]={23,14,1};
  for(int c=0;c<3;c++)for(int d=0;d<6;d++)
    assert((frame[72+50*(d%3)][105+110*c+50*(d/3)]==GREEN)==!!(dots[c]&(1<<d)));
  setting.frequency0=14000000;setting.frequency1=14450000;sweep_points=450;
  for(int i=0;i<sweep_points;i++)actual_t[i]=-95;
  actual_t[30]=-45;actual_t[50]=-52;recon_sample();
  assert(journal_count==2);
  recon_sample();assert(journal_count==2);
  freq_t old_peak=getFrequency(30);
  setting.frequency0=7000000;setting.frequency1=7900000;
  recon_sample();assert(journal_count==4);
  unsigned old_index=0;
  while(old_index<journal_count && journal_frequency[old_index]!=(old_peak+2)/4)++old_index;
  assert(old_index<journal_count && journal_peak[old_index]==-45);
  show(JOURNAL);choice=old_index;recon_press();
  assert(view==HUNT && target==((old_peak+2)/4)*4);
  return_home();recon_sample();
  show(JOURNAL);scroll_to(SLOTS-7);choice=7;recon_press();assert(!journal_count);
  show(OPTIONS);scroll_to(1);choice=7;recon_press();assert(jog_step==1);
  show(LIVE);cursor=20;locked=true;
  recon_jog(1);assert(cursor==20);
  recon_jog(1);assert(cursor==21);
  recon_jog(-1);recon_jog(-1);assert(cursor==20);
  show(BANDS);scroll_to(8);choice=4;recon_press();
  show(BANDS);assert(list_top+choice==12);
  inserted=1;
  if(save_settings)save_settings();
  settings_power_cycle();
  assert(jog_step==1 && last_band==13 && journal_count==0);
  for(int i=2;i<=3;++i)if(media[i]){fclose(media[i]);media[i]=NULL;}
  inserted=0;jog_step=last_band=0;
  show(LIVE);setting.frequency0=0;setting.frequency1=900000000;
#ifdef RECON_ZS405
  assert(recon_stop_max()==5300000000ULL);
  hwid=3;assert(!recon_target_supported());hwid=1;assert(recon_target_supported());
  setting.frequency1=800000000;
  show(BANDS);choice=7;recon_press();assert(setting.frequency1==800000000);
  fpv_enter();assert(!fpv);
  assert(det_available(DET_WIFI,1) && !det_available(DET_WIFI,2));
  puts("PASS: ZS405 band limit, revision gate, jog step, band recall and peak journal");
  return 0;
#endif
  int sizes[]={51,101,145,290,450};
  for(int k=0;k<5;k++){
    sweep_points=sizes[k];
    for(int i=0;i<sweep_points;i++)actual_t[i]=-95;
    actual_t[0]=6;
    recon_sample();assert(peaks[0]==-1);
    if(k==0){assert(recon_draw() && frame[72][105]!=GREEN && stock_frames==0);}
    actual_t[10]=-50;actual_t[15]=-45;actual_t[18]=-60;actual_t[45]=-71;
    recon_sample();assert(cursor==15 && peaks[0]==15 && peaks[1]==10 && peaks[2]==45);
    recon_touch(50,235);assert(cursor==10 && view==DETAIL);recon_draw();snapshot("inspect.raw");
    recon_touch(405,303);assert(view==SURVEY);
    recon_touch(400,180);assert(baseline && reference[10]==-50);
    actual_t[10]=-20;recon_sample();assert(peaks[0]==10 && reference[10]==-50);
    for(int i=0;i<500;i++)recon_jog(1);
    assert(cursor==sweep_points-1 && recon_draw());
    for(int y=30;y<173;y++){recon_touch(y*3-100,y);assert(recon_draw());}
    assert(cursor>0 && strongest==10 && ceiling<0);
  }
  recon_touch(60,180);recon_touch(400,180);
  for(int i=0;i<48;i++){
    for(int j=0;j<450;j++)actual_t[j]=-95+(i*17+j*37+i*j)%7;
    actual_t[92]=-52+i%7;actual_t[210+i/4]=-60;actual_t[379]=i%12<6?-72:-92;
    recon_sample();
  }
  assert(cycle_ms==333);recon_draw();snapshot("hybrid.raw");
  push_event=EVT_BUTTON_SINGLE_CLICK;release_event=EVT_BUTTON_SINGLE_CLICK;
  ui_process_normal_lever();assert(nav==3 && recon_panel());
  ui_process_normal_lever();assert(panel==MENU);
  push_event=EVT_UP;release_event=0;
  ui_process_normal_lever();assert(choice==1);
  push_event=EVT_BUTTON_SINGLE_CLICK;release_event=EVT_BUTTON_DOWN_LONG;
  ui_process_normal_lever();assert(!panel && nav==-1);
  assert(BINS==436 && LINES>=42);
  assert(frame[110][LEFT+89]!=frame[110][LEFT+88]);
  show(DISPLAY);assert(recon_draw());snapshot("display.raw");
  choice=2;recon_press();assert(display==4 && recon_draw());snapshot("water.raw");
  recon_touch(300,310);assert(display==0);
  show(DISPLAY);choice=1;recon_press();assert(display==3 && recon_draw());snapshot("trace.raw");
  recon_touch(300,310);assert(display==0);
  show(DISPLAY);choice=5;recon_press();assert(screen_lock);
  recon_press();recon_touch(60,300);assert(!panel && nav==-1);
  recon_back();assert(!screen_lock);
  show(DISPLAY);
  for(int t=0;t<5;t++){
    choice=4;recon_press();assert(recon_draw());
    if(theme==3 || theme==4){
      show(LIVE);recon_draw();snapshot(theme==3?"terminal.raw":"ops.raw");
      if(theme==4)for(int y=0;y<320;y++)for(int x=0;x<480;x++)assert(!(frame[y][x]&0x7ff));
      show(DISPLAY);
    }
  }
  assert(!theme);show(LIVE);
  recon_press();assert(nav==3);recon_jog(-1);recon_press();assert(display==1);
  recon_press();recon_jog(-1);recon_press();assert(display==2);
  recon_press();recon_jog(-1);recon_press();assert(display==0);
  recon_press();recon_jog(-1);recon_jog(-1);recon_press();assert(panel==TUNE && recon_draw());
  recon_press();assert(panel==EDIT);recon_back();assert(panel==TUNE);recon_back();assert(!panel);
  recon_press();recon_jog(1);recon_press();assert(!(sweep_mode&SWEEP_ENABLE));
  recon_press();recon_jog(1);recon_press();assert(sweep_mode&SWEEP_ENABLE);
  recon_touch(285,310);assert(display==1);
  recon_touch(285,310);assert(waterfall && recon_draw());
  for(int j=0;j<85;++j){recon_sample();assert(recon_draw());}
  recon_touch(400,302);assert(panel==MENU && recon_draw());
  recon_touch(420,24);recon_touch(55,310);assert(panel==BANDS && recon_draw());
  recon_touch(310,280);assert(panel==LIVE && setting.frequency0==5000000 && setting.frequency1==900000000);
  recon_touch(80,302);recon_touch(310,152);assert(panel==LIVE && setting.frequency0==400000000 && setting.frequency1==500000000);
  recon_touch(170,302);assert(panel==TUNE && recon_draw());
  recon_touch(130,75);assert(panel==EDIT && recon_draw());
  recon_touch(65,166);recon_touch(310,234);recon_touch(310,234);recon_touch(430,285);
  assert(!panel && setting.frequency0==433000000);
  recon_touch(170,302);recon_touch(130,150);recon_touch(60,240);recon_touch(440,293);
  assert(panel==EDIT && message && setting.frequency1==500000000);
  recon_touch(440,218);assert(panel==TUNE);
  recon_touch(410,20);assert(!panel);
  recon_sample();recon_press();recon_press();choice=4;recon_press();
  recon_sample();recon_touch(400,180);assert(!learn && !baseline);
  recon_press();recon_press();choice=4;recon_press();
  for(int i=0;i<8;i++)recon_sample();
  assert(baseline && !learn);
  recon_touch(202,180);assert(view==DETAIL);
  recon_touch(160,303);assert(npins==1);
  recon_touch(33,303);assert(view==HUNT && sweep_points==101);
  recon_sample();recon_draw();snapshot("hunt.raw");
  recon_touch(290,300);assert(!(sweep_mode&SWEEP_ENABLE) && full);
  recon_touch(290,300);assert(sweep_mode&SWEEP_ENABLE);
  recon_touch(405,303);assert(view==SURVEY && sweep_points==450 && setting.frequency0==433000000);
  pin(445000000);show(PINS);choice=6;recon_press();assert(view==WATCH);
  for(int i=0;i<7;i++){recon_before_sweep();recon_sample();recon_draw();}
  assert(npins==2 && watch_index==1);return_home();
  recon_sample();sd_event();assert(sd_error && !logging);
  inserted=1;for(int i=0;i<14;i++)sd_event();
  review_card();assert(panel==LIBRARY && recent_count==6 && strstr(recent[0],"12:30:00"));
  pins_card(true);npins=0;pins_card(false);assert(npins==2 && pins[1]==445000000);
  for(int p=MENU;p<=CARD;p++) {
    show(p);assert(recon_draw());
    if(p==MENU)snapshot("menu.raw");
    if(p==BANDS)snapshot("bands.raw");
    if(p==OPTIONS)snapshot("settings.raw");
    if(p==BANDS || p==JOURNAL){
      scroll_to(0);choice=0;
      for(int j=0;j<list_size()-1;j++){recon_jog(1);assert(recon_draw());}
      assert(list_top==list_size()-8 && choice==7);
      if(p==BANDS)snapshot("scroll.raw");
      assert(recon_swipe(240) && list_top<list_size()-8);
      assert(!recon_swipe(4));
    }
  }
  freq_t saved=setting.frequency0,stop=setting.frequency1;
  test_max=5400000000ULL;
  show(MENU);recon_touch(380,290);assert(!fpv && message && setting.frequency0==saved);
  test_max=6400000000ULL;
  show(MENU);recon_touch(380,290);
  assert(fpv && setting.frequency0==5300000000ULL && setting.frequency1==6000000000ULL);
  for(int i=0;i<450;i++)actual_t[i]=-92;
  recon_sample();assert(fpv_match==-1);
  for(int i=272;i<=282;i++)actual_t[i]=-60;
  actual_t[277]=-37;
  for(int j=0;j<24;j++){actual_t[348]=j%5?-68:-92;recon_sample();}
  assert(fpv_match==2 && meters[2]==-37 && width_mhz==17);
  recon_draw();snapshot("fpv.raw");
  theme=4;full=repaint=true;recon_draw();
  for(int r=0;r<320;r++)for(int c=0;c<480;c++)assert(!(frame[r][c]&0x7ff));
  theme=0;full=repaint=true;
  recon_press();for(int i=0;i<8;i++)recon_jog(1);
  recon_press();assert(locked && cursor==277);
  recon_touch(160,310);actual_t[277]=-70;recon_sample();
  assert(held[2]==-37 && meters[2]==-60);
  recon_touch(150,245);assert(locked && cursor>=272 && cursor<=282);
  int selected=cursor;
  recon_touch(290,302);assert(view==HUNT);recon_sample();
  recon_touch(440,302);assert(fpv && sweep_points==450);
  actual_t[345]=-32;recon_sample();assert(locked && cursor==selected && held[2]==-37);
  for(int k=0;k<6;k++){
    recon_touch(50,300);assert(recon_draw());
    if(bank==1)assert(meters[1]==-32 && channels[bank][0]>channels[bank][7]);
    if(bank==2)assert(meters[5]==-32 && meters[6]==-32);
    for(int i=0;i<8;i++){recon_touch(60*i+30,230);assert(cursor>=0 && cursor<count);}
  }
  assert(bank==0);recon_touch(410,180);assert(!locked && fpv_match==5);
  recon_touch(410,300);
  assert(!fpv && setting.frequency0==saved && setting.frequency1==stop);
  recon_sample();
  recon_press();recon_jog(-1);recon_jog(-1);recon_press();recon_press();
  assert(panel==EDIT && recon_draw());
  // Enter 434 MHz through the wheel keypad only, including row changes.
  int seq[]={4,10,4,15};
  for(int i=0;i<4;i++){
    while(choice!=seq[i]){recon_jog(1);assert(recon_draw());}
    recon_press();assert(recon_draw());
  }
  assert(!panel && setting.frequency0==434000000);
  recon_press();recon_press();assert(panel==MENU);
  for(int i=0;i<6;i++)recon_jog(1);
  recon_press();assert(panel==OPTIONS);
  choice=7;recon_press();assert(panel==DISPLAY);
  for(int i=0;i<6;i++)recon_jog(1);
  recon_press();assert(!panel && setting.frequency0==saved);
  for(int i=0;i<42;i++){
    for(int j=0;j<450;j++)actual_t[j]=-94+(i*23+j*13+i*j)%6;
    actual_t[100]=-53;actual_t[250+i/4]=-62;actual_t[389]=-70;recon_sample();
  }
  show(DISPLAY);choice=7;recon_press();assert(portrait && !panel);
  assert(recon_draw());snapshot("portrait.raw");
  static pixel_t unflipped[320][480];
  memcpy(unflipped,frame,sizeof frame);
  config.flip=true;full=repaint=true;assert(recon_draw());
  for(int r=0;r<320;r++)for(int c=0;c<480;c++)assert(frame[319-r][479-c]==unflipped[r][c]);
  config.flip=false;full=repaint=true;
  // Physical left edge is top; visual left is the original bottom edge.
  int tx=15,ty=300;recon_map_touch(&tx,&ty);assert(ty<30);
  tx=454;ty=279;recon_map_touch(&tx,&ty);recon_touch(tx,ty);
  assert(panel==BANDS && recon_draw());snapshot("portrait-bands.raw");
  scroll_to(0);choice=0;
  assert(recon_scroll_y(212,80)==212);
  assert(recon_swipe(-104) && list_top==2 && recon_draw());
  theme=4;full=repaint=true;recon_draw();snapshot("ops-bands.raw");
  for(int r=0;r<320;r++)for(int c=0;c<480;c++)assert(!(frame[r][c]&0x7ff));
  theme=0;full=repaint=true;
  assert(recon_swipe(104) && list_top==0);
  tx=142;ty=150;recon_map_touch(&tx,&ty);recon_touch(tx,ty);
  assert(!panel && setting.frequency0==118000000);
  show(BANDS);
  assert(list_top+choice==1);
  show(JOURNAL);
  for(int j=0;j<15;j++)recon_jog(1);
  assert(list_top==8 && choice==7 && recon_draw());
  recon_swipe(-200);assert(list_top==10 && recon_draw());
  recon_back();recon_back();
  recon_sample();
  for(int p=MENU;p<=DISPLAY;p++){show(p);assert(recon_draw());}
  show(EDIT);tx=132;ty=290;recon_map_touch(&tx,&ty);recon_touch(tx,ty);
  assert(!strcmp(entry,"7"));recon_back();recon_back();
  for(display=0;display<5;display++){waterfall=display==2;show(LIVE);assert(recon_draw());}
  display=0;waterfall=false;
  for(view=DETAIL;view<=WATCH;view++){show(LIVE);assert(recon_draw());}
  view=SURVEY;fpv_enter();
  for(int j=0;j<450;j++)actual_t[j]=-92;
  for(int j=272;j<=282;j++)actual_t[j]=-60;
  actual_t[277]=-37;
  for(int i=0;i<42;i++){actual_t[348]=i%5?-66:-92;recon_sample();}
  recon_draw();snapshot("portrait-fpv.raw");
  tx=387;ty=219;recon_map_touch(&tx,&ty);recon_touch(tx,ty);assert(cursor==channel_bin[2]);
  recon_back();show(DISPLAY);recon_jog(-1);recon_jog(-1);recon_press();
  assert(!portrait && !panel);
  show(OPTIONS);choice=6;assert(recon_press() && !enabled);
  recon_enable(true);
  setting.waterfall=1;assert(!recon_draw());
  setting.waterfall=0;
  inserted=1;
  settings_power_cycle();
  show(DISPLAY);choice=4;recon_press();
  choice=3;recon_press();
  choice=7;recon_press();
  show(OPTIONS);choice=0;recon_press();
  show(OPTIONS);
  choice=1;recon_press();
  choice=2;recon_press();
  choice=3;recon_press();
  tune(430000000,450000000);
  pin(433920000);
  if(save_settings)save_settings();
  settings_power_cycle();
  assert(theme==DAYLIGHT && portrait && contrast==4);
  assert(brightness==1 && sensitivity==10 && region==1);
  assert(npins==1 && pins[0]==433920000);
  assert(setting.frequency0==430000000 && setting.frequency1==450000000 && sweep_points==145);
  focus(pins[0],HUNT);
  if(save_settings)save_settings();
  settings_power_cycle();
  assert(view==SURVEY && setting.frequency0==430000000 && setting.frequency1==450000000);
  theme=NIGHT_OPS;
  cut_next_write=1;
  if(save_settings)save_settings();
  settings_power_cycle();
  assert(theme==DAYLIGHT);
  theme=TERMINAL;
  if(save_settings)save_settings();
  settings_power_cycle();
  assert(theme==TERMINAL);
  fpv_enter();
  recon_sample();
  fpv_touch(30,300);
  if(save_settings)save_settings();
  settings_power_cycle();
  assert(fpv && bank==1 && setting.frequency0==5300000000ULL);
  fpv_touch(420,300);
  assert(!fpv && setting.frequency0==430000000 && sweep_points==145);
  inserted=0;
  settings_power_cycle();
  assert(theme==FIELD && !portrait);
  theme=NIGHT;
  if(save_settings)save_settings();
  inserted=1;
  if(save_settings)save_settings();
  settings_power_cycle();
  assert(theme==NIGHT && !fpv);
  puts("PASS: SD settings cold boot, no-card boot, Hunt isolation, and short-write recovery");
  theme=FIELD;
  inserted=1;
  show(MENU);scroll_to(2);choice=6;recon_press();
  assert(detector==DET_DJI && panel==LIVE);
  assert(det_level()==DET_INCONCLUSIVE);
  det_action(0); // All bands -> OcuSync 2.0.
  det_action(1); // Learn the local background.
  for(int i=0;i<24;i++){
    recon_before_sweep();
    for(int j=0;j<sweep_points;j++)actual_t[j]=-95;
    recon_sample();
  }
  assert(det_level()==DET_QUIET && recon_draw());
  for(int i=0;i<12;i++){
    recon_before_sweep();
    for(int j=0;j<sweep_points;j++)actual_t[j]=-95;
    actual_t[50]=-45; // A strong single-bin carrier does not score high.
    recon_sample();
  }
  assert(det_level()==DET_LOW);
  det_action(3); // Enable SD event logging.
  for(int i=0;i<24;i++){
    recon_before_sweep();
    for(int j=40;j<90;j++)actual_t[j]=-55;
    recon_sample();
  }
  assert(det_level()==DET_HIGH && recon_draw());
  assert(media[4] && size_of_file(media[4])>30);
  portrait=true;full=repaint=true;assert(recon_draw());
  snapshot("dji-portrait.raw");
  portrait=false;full=repaint=true;assert(recon_draw());
  snapshot("dji.raw");
  unsigned first_event_size=size_of_file(media[4]);
  for(int i=0;i<16;i++){
    recon_before_sweep();
    for(int j=0;j<sweep_points;j++)actual_t[j]=-95;
    recon_sample();
  }
  assert(det_level()==DET_QUIET);
  ticks+=S2ST(11);
  for(int i=0;i<24;i++){
    recon_before_sweep();
    for(int j=40;j<90;j++)actual_t[j]=-55;
    recon_sample();
  }
  assert(size_of_file(media[4])>first_event_size);
  for(int i=0;i<12;i++){
    recon_before_sweep();
    for(int j=0;j<sweep_points;j++)actual_t[j]=-18;
    recon_sample();
  }
  assert(det_level()==DET_INCONCLUSIVE);
  recon_back();assert(detector==DET_NONE && panel==MENU);
  test_max=5400000000ULL;
  scroll_to(2);choice=6;recon_press();
  assert(detector==DET_DJI && !det_available(DET_DJI,2));
  for(int i=0;i<8;i++)det_action(0);
  assert(det_band<2);
  recon_back();test_max=6400000000ULL;
  scroll_to(2);choice=7;recon_press();assert(panel==DETECTORS);
  assert(recon_draw());snapshot("detectors.raw");
  for(int i=0;i<DET_DJI;i++){
    scroll_to(i);choice=i-list_top;recon_press();
    assert(detector==i);
    if(i==DET_WIFI){
      for(int sweep=0;sweep<16;sweep++){
        recon_before_sweep();
        for(int j=0;j<sweep_points;j++){
          freq_t hz=getFrequency(j);
          bool primary=hz>=2405000000ULL && hz<=2419000000ULL;
          bool secondary=hz>=2457000000ULL && hz<=2466000000ULL && sweep%4!=0;
          actual_t[j]=primary?-49-sweep%9:secondary?-65:-96;
        }
        recon_sample();
      }
      assert(det_wifi[0]>det_wifi[2] && det_wifi[2]>det_wifi[1] && recon_draw());
      snapshot("wifi.raw");
    } else {
      recon_before_sweep();recon_sample();assert(recon_draw());
    }
    recon_back();assert(panel==DETECTORS);
  }
  scroll_to(3);choice=7;recon_press();assert(detector==DET_AUTO);
  for(int i=0;i<30;i++){recon_before_sweep();recon_sample();}
  assert(det_auto_index>0);
  recon_back();
  assert(detector==DET_NONE && setting.frequency0==5000000 && setting.frequency1==900000000);
  puts("PASS: detector navigation, DJI baseline/likelihood, overloaded input, logging, portrait and auto survey");
  puts("PASS: Braille, bounds, DC rejection, 5 sweep sizes, peaks, timing, baseline, marker, waterfall wrap, menu, band, tune, invalid entry, jog, advanced, inspect, hunt, adaptive watch, simulated SD, CSV review, pin restore");
}
EOF
} | gcc ${RECON_ZS405:+-DRECON_ZS405} ${RECON_ZS407:+-DRECON_ZS407} -Wall -Wextra -fsanitize=address,undefined -no-pie -O1 -g -I"$repo" -x c -o test-survey -
./test-survey
if [[ -n "$output" ]]; then
  cp -- ./*.raw "$output/"
fi
