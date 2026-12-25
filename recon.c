// ReconSA survey view for tinySA Ultra+ ZS406. GPL-3.0-or-later.
#include <string.h>
#include <stddef.h>
#include "ch.h"
#include "hal.h"
#include "nanovna.h"
#include "recon_font.h"

static int theme, contrast=3, nav=-1;
static uint8_t jog_step, last_band, last_band_region;
static const uint32_t jog_steps[]={0,1000,5000,10000,12500,25000,100000};
static const char *const jog_labels[]={"Auto","1 kHz","5 kHz","10 kHz","12.5 kHz","25 kHz","100 kHz"};
static bool screen_lock;
static bool portrait;
// Keep the LCD in native orientation, including when returning to stock UI.
// A two-row logical strip becomes two physical columns, in DMA order.
static inline int pixel_offset(int x,int row)
{
  if(!portrait)return row*480+x;
  return config.flip?x*2+1-row:(319-x)*2+row;
}
static int last_choice=-1;
static freq_t previous_a, previous_b;
enum { FIELD, DAYLIGHT, NIGHT, TERMINAL, NIGHT_OPS, THEME_COUNT };
static const char *const theme_names[]={"Field","Daylight","Night","Terminal","Night Ops"};
typedef struct {pixel_t trace,text,dim,grid,surface,marker,selected,focus,alarm;} recon_colors_t;
#define C(v) RGBHEX(v)
static const recon_colors_t colors[THEME_COUNT]={
  {C(0x46d5e5),C(0xf1f6fc),C(0x9cacbd),C(0x213243),C(0x121a22),C(0xffbe55),C(0x123e63),C(0x59acff),C(0xff5252)},
  {C(0x92ffff),C(0xf1f6fc),C(0xf1f6fc),C(0x213243),C(0x121a22),C(0xffbe55),C(0x123e63),C(0x59acff),C(0xff5252)},
  {C(0xff925a),C(0xffba88),C(0xc57656),C(0x391712),C(0x1b0906),C(0xffbe55),C(0x582411),C(0xffbe55),C(0xff5252)},
  {C(0x39ff88),C(0xe4f5eb),C(0x91b9a1),C(0x17382a),C(0x071910),C(0xffb547),C(0x0c3521),C(0x39ff88),C(0xff6555)},
  {C(0xe00000),C(0xff0000),C(0xb00000),C(0x380000),C(0x200000),C(0xf80000),C(0x600000),C(0xff0000),C(0xff0000)}
};
#undef C
#define GREEN colors[theme].trace
#define WHITE colors[theme].text
#define DIM colors[theme].dim
#define GRID colors[theme].grid
#define SURFACE colors[theme].surface
#define AMBER colors[theme].marker
#define SELECTED colors[theme].selected
#define FOCUS colors[theme].focus
#define RF_ALARM colors[theme].alarm
enum { LEFT=36, RIGHT=472, ROWS=3, SAMPLES=24, STRIP=2, BINS=436, LINES=42, FAST_ROWS=24 };
_Static_assert(SPI_BUFFER_SIZE >= 2*480*STRIP, "LCD buffer too small");
enum { LIVE, MENU, BANDS, TUNE, EDIT, OPTIONS, NOTES, PINS, JOURNAL, LIBRARY, CARD, DISPLAY, DETECTORS };
enum { DET_NONE=-1, DET_WIFI, DET_BT, DET_IOT, DET_MIC, DET_RADIO, DET_CELL,
       DET_REMOTE, DET_CAMERA, DET_GNSS, DET_DJI, DET_AUTO, DET_COUNT };
static int detector=DET_NONE;
static void det_sample(void);
static void det_before_sweep(void);
static void det_action(int key);
static void det_enter(int profile, int parent);
static bool det_back(void);
static const char *det_name(int profile);
static void det_strip(void);
enum { SURVEY, DETAIL, HUNT, WATCH };
// STM32F303xC core-coupled RAM is CPU-only. Never pass these arrays to DMA.
#ifdef __arm__
#define CCM __attribute__((section(".ram4")))
#else
#define CCM
#endif
enum { SLOTS=16, FAVORITES=6 };
typedef struct {
  freq_t hz;
  uint32_t last, hits, scans;
  int16_t peak, level;
  int16_t index;
  uint8_t age, bars[SAMPLES];
} signal_t;
static CCM signal_t book[SLOTS];
// Four-Hz units fit every supported sweep in 32 bits.
static CCM uint32_t journal_frequency[SLOTS];
static CCM int16_t journal_peak[SLOTS];
static uint8_t journal_count;
static CCM uint8_t falls[FAST_ROWS][BINS/2];
static uint8_t slow_rows[LINES-FAST_ROWS][BINS/2];
static uint8_t *water_row(int i)
{
  return i<FAST_ROWS?falls[i]:slow_rows[i-FAST_ROWS];
}
static CCM int16_t db[POINTS_COUNT], reference[POINTS_COUNT];
static CCM uint8_t trail[116];
static int view, list_top, floor_db, learn, region, sensitivity=8, display, brightness;
static int watch_index, dwell, trail_len, hunt_peak, hunt_base, hunt_level;
static bool advance, initialized, logging, sd_error;
static freq_t pins[FAVORITES], target, home_a, home_b, ignored[FAVORITES];
static int npins, nignored, home_points;
static uint32_t home_rbw, last_log;
static int rows[ROWS];
static const char *const regions[]={"Global","Europe","N. America","Singapore"};
static unsigned sessions;
static void remember(void);
static void draw_live(void);
static void draw_extra(void);
static void sd_event(void);
static void action(void);
static void return_home(void);
static int panel, choice, field, digits;
static char entry[13];
static const char *message;
static bool waterfall, full;
static int head, first, strongest;
static pixel_t *pixels;
static systime_t previous_tick;
static unsigned cycle_ms;
static bool enabled, repaint, locked, baseline;
static int count, cursor, ceiling, mv;
static freq_t jog_target;
static freq_t start_hz, stop_hz;
static int peaks[ROWS];
static int strip;
static bool fpv, peak_hold;
static int fpv_resume=-1;
static int bank, fpv_match, width_mhz, meters[8], held[8], channel_bin[8];
static void fpv_measure(bool reset);
static void fpv_touch(int x,int y);
static void fpv_enter(void);
static void fpv_strip(void);
static void recon_load_settings(void);

static int limit(int v, int low, int high)
{
  return v < low ? low : v > high ? high : v;
}

// Only the sweep thread uses this buffer after startup. Bulk waits for DMA.
static void rect(int x, int y, int w, int h, pixel_t color)
{
  int end = limit(y+h-strip, 0, STRIP);
  for (int r=limit(y-strip,0,STRIP); r<end; ++r)
    for (int c=limit(x,0,480); c<x+w && c<(portrait?320:480); ++c)
      pixels[pixel_offset(c,r)] = color;
}

static void label(int x, int y, const char *s, pixel_t color, int scale)
{
  if (strip+STRIP<=y || strip>=y+20*scale) return;
  for (; *s && x<480; ++s, x+=10*scale) {
    if (*s<' ' || *s>'~') continue;
    for (int r=0; r<STRIP; ++r) {
      int dy = strip+r-y;
      if (dy<0 || dy>=20*scale) continue;
      unsigned bits = glyph[*s-' '][dy/scale];
      for (int c=0; bits; ++c, bits>>=1)
        if (bits&1)
          for (int i=0; i<scale; ++i) {
            int p=x+c*scale+i;
            if ((unsigned)p<(portrait?320u:480u)) pixels[pixel_offset(p,r)]=color;
          }
    }
  }
}

// Standard six-dot Braille, bits in dot order 1,2,3 | 4,5,6: ⠗ ⠎ ⠁.
static const uint8_t rsa[]={0x17,0x0e,0x01};

static void emblem(int x,int y,int size)
{
  for(int c=0;c<3;++c)
    for(int d=0;d<6;++d)
      if (rsa[c]&(1<<d))
        rect(x+(c*5+d/3*2)*size,y+d%3*size*2,size,size,GREEN);
}

void recon_boot(void)
{
  pixels=spi_buffer;
  ili9341_set_background(LCD_BG_COLOR);
  ili9341_clear_screen();
  for(int pass=0;pass<2;++pass) {
    for(int c=0;c<3;++c) for(int d=0;d<6;++d) {
      if(pass && !(rsa[c]&(1<<d))) continue;
      for(int i=0;i<33*33;++i) {
        int x=i%33-16,y=i/33-16;
        pixels[i]=x*x+y*y<=225 ? (pass?GREEN:RGBHEX(0x101c29)):0;
      }
      ili9341_bulk(89+c*110+d/3*50,56+d%3*50,33,33);
      if(pass) chThdSleepMilliseconds(64);
    }
  }
  for(strip=210;strip<270;strip+=STRIP) {
    memset(pixels,0,480*STRIP*sizeof(pixel_t));
    rect(106,210,268,60,SURFACE);
    rect(106,210,3,60,GREEN);
    label(128,220,"ReconSA",WHITE,2);
    label(282,224,"v1.0",GREEN,1);
#ifdef RECON_ZS407
    label(128,250,"ZS407 / Experimental",DIM,1);
#elif defined(RECON_ZS405)
    label(128,250,"ZS405 / Ultra",DIM,1);
#else
    label(128,250,"ZS406 / Ultra+",DIM,1);
#endif
    ili9341_bulk(0,strip,480,STRIP);
  }
  chThdSleepMilliseconds(420);
  recon_enable(true);
  recon_load_settings();
}

bool recon_target_supported(void)
{
#ifdef RECON_ZS407
  return hwid == 103;
#elif defined(RECON_ZS405)
  return hwid == 1;
#else
  return hwid == 3;
#endif
}

static freq_t recon_stop_max(void)
{
#ifdef RECON_ZS405
  if(STOP_MAX>5300000000ULL)return 5300000000ULL;
#endif
  return STOP_MAX;
}

bool recon_active(void)
{
  return enabled && recon_target_supported() &&
#ifdef RECON_ZS405
    setting.frequency1<=recon_stop_max() &&
#endif
    setting.mode==M_LOW && !setting.multi_band &&
    !setting.waterfall && !setting.level_meter && !setting.listen &&
    setting.measurement==M_OFF && setting.unit==U_DBM &&
    setting.frequency_offset==FREQUENCY_SHIFT && !FREQ_IS_CW() &&
    IS_TRACES_ENABLED(TRACE_ACTUAL_FLAG) && !setting.stored[0] &&
    !setting.subtract[0] && !setting.normalized[0] &&
    !(sweep_mode & (SWEEP_SELFTEST|SWEEP_CALIBRATE|SWEEP_CALIBRATE_HARMONIC|SWEEP_REMOTE));
}

bool recon_detector_active(void)
{
  return detector!=DET_NONE && recon_active();
}

void recon_enable(bool enable)
{
  fpv=false;
  nav=-1;screen_lock=false;
  if(!initialized) {
    memset(book,0,sizeof book);
    initialized=true;
  }
  view=SURVEY;
  advance=false;
  learn=0;
  if(!enable) logging=false;
  enabled=enable;
  repaint=full=true;
  panel=LIVE;
  previous_tick=cycle_ms=0;
  count=0;
  baseline=locked=false;
  redraw_request |= REDRAW_AREA | REDRAW_FREQUENCY | REDRAW_CAL_STATUS;
}

static int xpos(int index)
{
  return LEFT+index*(portrait?280:RIGHT-LEFT)/(count-1);
}

static int ypos(int level)
{
  if(portrait)return 68+limit(ceiling-level,0,120)*(!fpv && display==3?322:!fpv && display?202:118)/120;
  return 32+limit(ceiling-level,0,120)*(fpv||display==0?76:display==3?218:120)/120;
}

void recon_sample(void)
{
  if(detector!=DET_NONE){det_sample();return;}
  int n=sweep_points;
  if (n<2 || n>POINTS_COUNT) return;
  if (n!=count || start_hz!=getFrequency(0) || stop_hz!=getFrequency(n-1)) {
    jog_target=0;
    start_hz=getFrequency(0);
    stop_hz=getFrequency(n-1);
    count=n;
    cursor=0;
    previous_tick=cycle_ms=0;
    full=true;
    memset(falls,0,sizeof falls);
    memset(slow_rows,0,sizeof slow_rows);
    locked=baseline=false;
    for(int j=0;j<SLOTS;++j)book[j].index=-1;
    for (int j=0; j<ROWS; ++j) peaks[j]=-1;
  }
  systime_t now=chVTGetSystemTimeX();
  if (previous_tick) cycle_ms=sa_ST2US(now-previous_tick)/1000;
  previous_tick=now;
  // A zero-Hz LO feedthrough is not a signal. Ignore the complete
  // range which rounds to 0.000 MHz, including for scaling and alarms.
  first=0;
  freq_t guard=(stop_hz-start_hz)/(2*(n-1));
  if(guard<500)guard=499;
  while (first<n && getFrequency(first)<=guard) ++first;
  if (first==n) {count=0; repaint=true;return;}
  int top=first;
  uint16_t buckets[64]={0};
  for (int i=first; i<n; ++i) {
    float v=actual_t[i];
    db[i]=(v>=-200 && v<=150) ? (int)(v+(v<0?-0.5f:0.5f)) : -200;
    buckets[limit((db[i]+180)/4,0,63)]++;
    if (db[i]>db[top]) top=i;
  }
  for (int i=0;i<first;++i) db[i]=db[first];
  strongest=top;
  if (!locked || cursor<first) cursor=top;
  int rank=(n-first+1)/2;
  for(int b=0;b<64;++b) {
    rank-=buckets[b];
    if(rank<=0){floor_db=b*4-178;break;}
  }
  if(learn) {
    for(int i=0;i<n;i++)reference[i]=learn==8?db[i]:(reference[i]*(8-learn)+db[i])/(9-learn);
    if(!--learn) baseline=true;
  }
  head=(head+LINES-1)%LINES;
  uint8_t *line=water_row(head);
  for(int b=0;b<BINS;b+=2) {
    unsigned pair=0;
    for (int k=0;k<2;++k) {
      // Invert xpos's floor mapping. Keep both endpoints and each bin's peak.
      int x=b+k;
      int a=(x*(n-1)+BINS-1)/BINS;
      int end=x==BINS-1?n:((x+1)*(n-1)+BINS-1)/BINS;
      if(a==end)a=(x*(n-1)+BINS/2)/BINS;
      int level=db[a];
      for(int i=a+1;i<end;++i) if(db[i]>level) level=db[i];
      pair|=limit((level-floor_db+8)/3,0,15)<<(4*k);
    }
    line[b/2]=pair;
  }
  ceiling=limit(((db[top]+219)/10)*10-200,-50,160);
  // Compare local maxima to a robust median estimate of the floor.
  int next[ROWS];
  for (int j=0; j<ROWS; ++j) {
    int best=-1;
    for (int i=first; i<n; ++i) {
      if (db[i]<floor_db+sensitivity || (i>first && db[i]<db[i-1]) ||
          (i+1<n && db[i]<=db[i+1]) || (best>=0 && db[i]<=db[best])) continue;
      freq_t f=getFrequency(i);
      bool skip=false;
      for(int m=0;m<nignored;++m)
        if(f+guard>=ignored[m] && f<=ignored[m]+guard)skip=true;
      if(skip)continue;
      int k=0;
      while (k<j && (i<next[k]-3 || i>next[k]+3)) ++k;
      if (k==j) best=i;
    }
    next[j]=best;
    if (best<0) {
      for (;j<ROWS;++j) next[j]=-1;
      break;
    }
  }
  memcpy(peaks,next,sizeof(next));
  if(fpv && fpv_resume>=0){
    cursor=limit(fpv_resume,first,count-1);
    locked=true;fpv_resume=-1;
  }
  if(!locked && peaks[0]>=0)cursor=peaks[0];
  remember();
  if(fpv)fpv_measure(false);
  if(logging && now-last_log>=S2ST(10)) {
    sd_event();last_log=now;
  }
  mv=adc_vbat_read();
  repaint=true;
}

bool recon_panel(void)
{
  // Freeze the ranked rows while a wheel selection is in progress.
  return (panel!=LIVE || nav>=0) && recon_active();
}

static void recall_band(void);

static void show(int page)
{
  list_top=0;
  nav=-1;
  panel=page;
  choice=digits=0;
  jog_target=0;
  if(page==BANDS)recall_band();
  entry[0]=0;
  message=NULL;
  previous_tick=cycle_ms=0;
  repaint=full=true;
}

static const char *const fields[]={"Start","Stop","Center","Span"};
static const char *const keys[]={"7","8","9","Delete","4","5","6","Clear","1","2","3","Cancel",".","0","00","Apply"};
typedef struct {const char *name; unsigned low,high;} recon_band_t;
static const recon_band_t ranges[]={
  {"FM   87.5-108",87500,108000},{"Air  118-137",118000,137000},
  {"VHF  136-174",136000,174000},{"UHF  400-500",400000,500000},
  {"ISM  433-435",433000,435000},{"ISM  902-928",902000,928000},
  // Keep the first wide survey bin away from DC, even at 145 points.
  // Narrow manual tuning still covers the lower frequencies.
  {"2.4 GHz",2400000,2483500},
#ifdef RECON_ZS405
  {"Wide  5-800",5000,800000},
#else
  {"Wide  5-900",5000,900000},
#endif
  {"AM broadcast",530,1710},{"Shortwave",2300,26100},
  {"CB / 27 MHz",26900,27410},{"6 m amateur",50000,54000},
  {"2 m amateur",144000,148000},{"Marine VHF",156000,162050},
  {"AIS vicinity",161900,162100},{"ADS-B 1090",1088000,1092000},
  {"RC 2.4 GHz",2400000,2483500},{"FPV 5.8 GHz *",5645000,5945000},
  {"RC 868",863000,870000},{"RC 915",902000,928000},
  {"Wireless 5 GHz",5150000,5350000},{"L1 vicinity",1565000,1585000},
  {"UHF TV",470000,694000},{"DECT vicinity",1880000,1930000}
};
static const recon_band_t local[4][6]={
  {{"315 MHz",314000,316000},{"433 MHz",433050,434790},{"868 MHz",863000,870000},
   {"915 MHz",902000,928000},{"1800 MHz",1710000,1880000},{"2100 MHz",1920000,2170000}},
  {{"PMR446",446000,446200},{"SRD 433",433050,434790},{"SRD 868",863000,870000},
   {"FM Europe",87500,108000},{"2m Europe",144000,146000},{"DECT",1880000,1900000}},
  {{"NOAA WX",162400,162550},{"FRS / GMRS 462",462500,462750},{"GMRS 467",467500,467750},
   {"MURS 151",151800,152000},{"ISM 915",902000,928000},{"70cm US",420000,450000}},
  {{"FM Singapore",87500,108000},{"Air VHF",118000,137000},{"Marine",156000,162050},
   {"920 MHz",920000,925000},{"2m amateur",144000,146000},{"RFID vicinity",920000,925000}}
};

static const recon_band_t *band(int i)
{
  int j=list_top+i;
  return j>=24?&local[region][j-24]:&ranges[j];
}

static bool range_valid(freq_t a,freq_t b)
{
  return a>=START_MIN && b<=recon_stop_max() && b>a && b-a>=1000;
}

static void recall_band(void)
{
  if(!last_band || last_band>30 || (last_band>24 && last_band_region!=region))return;
  const recon_band_t *b=band(last_band-1);
  if(!range_valid(1000ULL*b->low,1000ULL*b->high))return;
  list_top=(last_band-1)&~7;
  choice=last_band-1-list_top;
}

// Eight visible items: four pairs in landscape, eight single rows in portrait.
static int list_size(void)
{
  return panel==BANDS?32:panel==JOURNAL?SLOTS+2:panel==MENU?10:panel==OPTIONS?9:panel==DETECTORS?DET_COUNT:0;
}

static void scroll_to(int top)
{
  list_top=limit(top,0,list_size()-8);
  message=NULL;
  full=repaint=true;
}

int recon_scroll_y(int x,int y)
{
  if(!list_size())return -1;
  return portrait?(config.flip?479-x:x):y;
}

bool recon_swipe(int dy)
{
  if(!list_size() || (dy>-24 && dy<24))return false;
  int h=portrait?52:66;
  int rows=limit(((dy<0?-dy:dy)+h/2)/h,1,8);
  scroll_to(list_top+(dy<0?rows:-rows)*(portrait?1:2));
  if(choice>=8)choice=0;
  return true;
}

static const char *list_hint(void)
{
  if(panel==JOURNAL)return "Swipe / wheel   MHz / peak dBm";
  if(panel==MENU || panel==DETECTORS || panel==OPTIONS)return "Swipe or turn wheel to scroll";
  if(list_top>=24)return regions[region];
  if(list_top<=20 && list_top+7>=17)return "* Reduced accuracy >5.4 GHz";
  return "Swipe or turn wheel to scroll";
}

static void scroll_track(void)
{
  int top=portrait?64:56,h=portrait?416:264,x=portrait?316:476;
  int size=list_size();
  rect(x,top,4,h,GRID);
  rect(x,top+list_top*h/size,4,8*h/size,FOCUS);
}

static void set_recon_range(freq_t a,freq_t b)
{
  if(a>=setting.frequency1) {
    set_sweep_frequency(ST_STOP,b);
    set_sweep_frequency(ST_START,a);
  } else {
    set_sweep_frequency(ST_START,a);
    set_sweep_frequency(ST_STOP,b);
  }
}

static void tune(freq_t a,freq_t b)
{
  if (!range_valid(a,b)) {
    message="Outside range or span below 1 kHz";
    return;
  }
  // Avoid creating a temporary zero span when moving to a disjoint band.
  if(view!=HUNT && view!=WATCH && !fpv && (panel==BANDS || panel==EDIT || panel==NOTES || panel==DISPLAY)){
    previous_a=setting.frequency0;previous_b=setting.frequency1;
  }
  set_recon_range(a,b);
  sweep_mode|=SWEEP_ENABLE;
  recon_enable(true);
}

static void apply_entry(void)
{
  freq_t value=0;
  int fraction=-1;
  for(int i=0;i<digits;++i) {
    if(entry[i]=='.') {fraction=0;continue;}
    value=value*10+entry[i]-'0';
    if(fraction>=0) ++fraction;
  }
  if(fraction<0) fraction=0;
  while(fraction++<6) value*=10;
  if(!digits || (digits==1 && entry[0]=='.') || value>recon_stop_max()) {
    message="Enter a valid frequency in MHz";return;
  }
  freq_t a=setting.frequency0,b=setting.frequency1;
  if(field==ST_START) a=value;
  if(field==ST_STOP) b=value;
  if(field==ST_CENTER || field==ST_SPAN) {
    freq_t c=field==ST_CENTER?value:(a+b)/2;
    freq_t span=field==ST_SPAN?value:b-a;
    if (c<span/2) {message="Range would start below zero";return;}
    a=c-span/2;b=a+span;
  }
  tune(a,b);
}

void recon_touch(int x,int y);

void recon_back(void)
{
  full=repaint=true;
  if(screen_lock){screen_lock=false;return;}
  if(nav>=0){nav=-1;return;}
  if(det_back())return;
  if(panel==EDIT)show(TUNE);
  else if(panel==DISPLAY)show(OPTIONS);
  else if(panel==LIBRARY)show(CARD);
  else if(panel==OPTIONS || panel==PINS || panel==JOURNAL || panel==CARD || panel==DETECTORS)show(MENU);
  else if(panel)show(LIVE);
  else if(fpv)fpv_touch(420,300);
  else if(view!=SURVEY)return_home();
  else {locked=false;show(LIVE);}
}

bool recon_press(void)
{
  if(screen_lock)return false;
  repaint=true;
  message=NULL;
  if(panel==LIVE) {
    full=true;
    if(nav<0){nav=fpv || detector!=DET_NONE || view!=SURVEY?0:3;return false;}
    int key=nav;nav=-1;
    if(detector!=DET_NONE)det_action(key);
    else if(key<4)recon_touch(60+120*key,300);
    else if(key==4)recon_touch(200,12);
    else if(fpv)fpv_touch(key==5?400:30+(key-6)*60,key==5?184:230);
    else if(key<8)recon_touch(key==5?60:key==6?220:400,180);
    else recon_touch(120,210+28*(key-8));
  }
  else if(panel==BANDS) {
    if(choice==8) show(LIVE);
    else if(list_top+choice==31){scroll_to(0);choice=0;}
    else if(list_top+choice==30)region=(region+1)%4;
    else {
      const recon_band_t *b=band(choice);
      if(range_valid(1000ULL*b->low,1000ULL*b->high)){
        last_band=list_top+choice+1;
        last_band_region=region;
      }
      tune(1000ULL*b->low,1000ULL*b->high);
    }
  } else if(panel==TUNE) {
    if(choice==4) show(LIVE);
    else {field=choice;show(EDIT);}
  } else if(panel==EDIT) {
    if(choice==3) {if(digits)entry[--digits]=0;}
    else if(choice==7) entry[digits=0]=0;
    else if(choice==11) show(TUNE);
    else if(choice==15) apply_entry();
    else {
      const char *dot=strchr(entry,'.');
      if((dot && choice==12) || digits+(int)strlen(keys[choice])>11 ||
         (dot && strlen(dot+1)+strlen(keys[choice])>6)) return false;
      for(const char *p=keys[choice];*p;++p) entry[digits++]=*p;
      entry[digits]=0;
    }
  } else action();
  return !enabled;
}

void recon_jog(int step)
{
  if(screen_lock)return;
  if(nav>=0){
    int n=detector!=DET_NONE?5:fpv?14:view!=SURVEY || display>=3?5:waterfall?8:11;
    nav=(nav+n+(step>0?1:-1))%n;
    full=repaint=true;return;
  }
  if(panel) {
    int n=panel==EDIT?16:panel==TUNE?5:9;
    if(list_size()){
      int stride=portrait?1:2;
      if(choice==7 && step>0 && list_top+8<list_size()){
        int next=list_top+8;
        scroll_to(list_top+stride);choice=next-list_top;return;
      }
      if(choice==0 && step<0 && list_top>0){
        int next=list_top-1;
        scroll_to(list_top-stride);choice=next-list_top;return;
      }
      if(choice==8)scroll_to(step>0?0:list_size()-8);
    }
    if(!repaint && !full)last_choice=choice;
    choice=(choice+n+(step>0?1:-1))%n;repaint=true;return;
  }
  if (detector!=DET_NONE || !count || view==WATCH || view==HUNT) return;
  if(jog_step && !fpv && view==SURVEY){
    if(!jog_target || !locked)jog_target=getFrequency(cursor);
    int64_t requested=(int64_t)jog_target+(step>0?1:-1)*(int64_t)jog_steps[jog_step];
    freq_t low=getFrequency(first), high=getFrequency(count-1);
    jog_target=requested<(int64_t)low?low:(freq_t)requested>high?high:(freq_t)requested;
    int a=first,b=count-1;
    while(a<b){
      int mid=(a+b)/2;
      if(getFrequency(mid)<jog_target)a=mid+1;else b=mid;
    }
    cursor=a>first && jog_target-getFrequency(a-1)<getFrequency(a)-jog_target?a-1:a;
  } else cursor=limit(cursor+step,first,count-1);
  locked=repaint=true;
  if(fpv)fpv_measure(false);
}

void recon_touch(int x,int y)
{
  if(screen_lock || x<0 || x>=480 || y<0 || y>=320) return;
  jog_target=0;
  if(nav>=0){nav=-1;full=repaint=true;}
  if(panel) {
    if(panel==EDIT) {
      if(y<88)return;
      choice=(y-88)/58*4+x/120;
    } else if(y<56) {
      if(list_size() && x>=224 && x<354){
        scroll_to(list_top+8>=list_size()?0:list_top+8);choice=0;return;
      }
      if(x<354)return;
      recon_back();return;
    } else choice=panel==TUNE?(y-56)/66:(y-56)/66*2+x/240;
    recon_press();return;
  }
  if(detector!=DET_NONE){
    if(y>=280)det_action(x/96);
    return;
  }
  if(fpv && y>=173){fpv_touch(x,y);return;}
  if(y>=280) {
    if(view!=SURVEY){choice=x/120;action();return;}
    if(x<120)show(BANDS);
    else if(x<240)show(TUNE);
    else if(x<360){display=display>=2?0:display+1;waterfall=display==2;show(LIVE);}
    else show(MENU);
    return;
  }
  if(y<30){toggle_sweep();show(LIVE);return;}
  if(view!=SURVEY)return;
  if (!count) return;
  if (y<173 || (!fpv && display>=3)) {
    cursor=limit((limit(x-LEFT,0,RIGHT-LEFT)*(count-1)+218)/(RIGHT-LEFT),first,count-1);
    locked=true;
    if(fpv)fpv_measure(false);
  } else if (y<196) {
    if (x<170) {locked=false;cursor=peaks[0]>=0?peaks[0]:strongest;}
    else if(x<300){locked=true;view=DETAIL;show(LIVE);return;}
    else {
      baseline=!learn && !baseline;
      learn=0;
      if (baseline) memcpy(reference,db,count*sizeof(*db));
    }
  } else if (waterfall) {
    cursor=limit((limit(x-LEFT,0,RIGHT-LEFT)*(count-1)+218)/(RIGHT-LEFT),first,count-1);
    locked=true;
  } else if (y<280) {
    int id=rows[(y-196)/28];
    if(id>=0 && book[id].index>=first){cursor=book[id].index;locked=true;view=DETAIL;show(LIVE);return;}
  }
  repaint=true;
}

static void mhz(char *s, freq_t f)
{
  unsigned khz=(unsigned)((f+500)/1000);
  plot_printf(s,20,"%u.%03u",khz/1000,khz%1000);
}

static void curve(const int16_t *levels,pixel_t color)
{
  int x=LEFT,y=ypos(levels[0]);
  for (int i=1;i<count;++i) {
    int nx=xpos(i),ny=ypos(levels[i]);
    if ((y<strip+STRIP || ny<strip+STRIP) && (y>=strip || ny>=strip)) {
      int w=nx-x;
      if (w<=1) rect(nx,ny<y?ny:y,1,1+(ny<y?y-ny:ny-y),color);
      else {
        int last=y;
        for(int j=1;j<=w;++j) {
          int v=y+(ny-y)*j/w;
          rect(x+j,v<last?v:last,1,1+(v<last?last-v:v-last),color);
          last=v;
        }
      }
    }
    x=nx;y=ny;
  }
}

static void panel_strip(void)
{
  char s[32];
  if(panel==EDIT) {
    if(strip<88) {
      label(12,6,fields[field],GREEN,1);
      label(100,6,"/ MHz",DIM,1);
      label(12,26,entry,WHITE,2);
      label(12+digits*20,26,"_",GREEN,2);
      label(12,66,message?message:"Enter MHz, then Apply",message?AMBER:DIM,1);
      return;
    }
    int r=(strip-88)/58;
    for(int k=0;k<4;++k) {
      int i=r*4+k,x=k*120,y=88+r*58;
      rect(x+1,y+1,118,56,i==choice?SELECTED:SURFACE);
      if(i==choice)rect(x+1,y+54,118,3,FOCUS);
      label(x+60-5*strlen(keys[i]),y+19,keys[i],i==choice||i==15?GREEN:WHITE,1);
    }
    return;
  }
  if(strip<56) {
    const char *title=panel==MENU?"ReconSA v1.0":panel==DETECTORS?"Detectors":panel==DISPLAY?"Display":panel==TUNE?"Tune / MHz":panel==OPTIONS?"Settings":
      panel==PINS?"Favorites":panel==JOURNAL?"Journal":panel==CARD?"MicroSD":
      panel==NOTES?"Signal tools":panel==LIBRARY?"History":"Bands / MHz";
    emblem(10,7,3);label(62,4,title,GREEN,1);
    if(list_size()) {
      rect(225,2,124,28,SURFACE);
      plot_printf(s,sizeof s,"%d-%d %s",list_top+1,list_top+8,list_top+8==list_size()?"Top":"Next");
      label(236,6,s,GREEN,1);
    }
    const char *hint=list_size()?list_hint():
      panel==PINS?"Tap a pin to hunt":
      panel==CARD?(sd_error?"SD error - logging stopped":"CSV at 10 s intervals"):
      panel==LIBRARY?"Last SD samples / MHz":"Press to select   Hold to return";
    label(12,30,message?message:hint,message||sd_error?AMBER:DIM,1);
    rect(354,2,124,52,choice==(panel==TUNE?4:8)?SELECTED:SURFACE);
    label(395,18,"Back",GREEN,1);
    return;
  }
  int row=(strip-56)/66,y=56+row*66;
  if(panel==TUNE) {
    rect(2,y+1,476,64,choice==row?SELECTED:SURFACE);
    if(choice==row)rect(2,y+62,476,3,FOCUS);
    label(14,y+22,fields[row],choice==row?GREEN:WHITE,1);
    mhz(s,get_sweep_frequency(row));
    label(365-10*strlen(s),y+22,s,WHITE,1);
    label(390,y+22,"Edit",GREEN,1);
    return;
  }
  if(panel!=BANDS){draw_extra();return;}
  for(int k=0;k<2;k++) {
    int i=row*2+k,x=k*240;
    rect(x+1,y+1,238,64,i==choice?SELECTED:SURFACE);
    if(i==choice)rect(x+1,y+62,238,3,FOCUS);
    if(list_top+i>=30) {
      label(x+14,y+22,list_top+i==30?"Change region":"Back to top",GREEN,1);
    } else {
      const recon_band_t *b=band(i);
      label(x+14,y+9,b->name,choice==i?GREEN:WHITE,1);
      plot_printf(s,sizeof s,"%u.%03u - %u.%03u",b->low/1000,b->low%1000,b->high/1000,b->high%1000);
      label(x+14,y+35,s,(freq_t)b->high*1000>recon_stop_max()?AMBER:DIM,1);
    }
  }
}

#include "recon_field.inc"
#include "recon_fpv.inc"
#include "recon_detectors.inc"
#include "recon_settings.inc"
#include "recon_portrait.inc"

static void wheel_overlay(void)
{
  if(screen_lock){
    rect(0,280,480,40,SURFACE);
    label(65,290,"Locked   Hold wheel to unlock",AMBER,1);
    return;
  }
  if(nav<0 || panel)return;
  if(nav!=4){
    rect(257,0,129,26,SELECTED);
    label(264,4,"Select",WHITE,1);
  }
  int x=0,y=0,w=480,h=28;
  if(nav<4){x=120*nav;y=282;w=120;h=38;}
  else if(nav==4){
    rect(256,0,130,26,SELECTED);
    label(262,4,sweep_mode&SWEEP_ENABLE?"Pause":"Resume",WHITE,1);
  } else if(fpv){
    if(nav==5){y=172;h=28;}
    else {x=(nav-6)*60;w=60;y=200;h=80;}
  } else if(nav<8){
    x=nav==5?0:nav==6?170:300;w=nav==5?170:nav==6?130:180;y=172;h=24;
  } else {y=196+(nav-8)*28;h=28;}
  rect(x,y,w,2,FOCUS);rect(x,y+h-2,w,2,FOCUS);
  rect(x,y,2,h,FOCUS);rect(x+w-2,y,2,h,FOCUS);
}

static void render_strip(void)
{
  char s[24];
  if(panel){panel_strip();return;}
  if(detector!=DET_NONE){det_strip();return;}
  if(fpv && (strip>=280 || (count && strip>=172))){fpv_strip();return;}
  if (strip>=280) {
    const char *buttons[]={"Bands","Tune",display==0?"Spectrum":display==1?"Waterfall":"Hybrid","Menu"};
    if(view==DETAIL){buttons[0]="Hunt";buttons[1]="Pin";buttons[2]="Tools";buttons[3]="Back";}
    if(view==HUNT || view==WATCH){buttons[0]="Reset";buttons[1]=view==HUNT?"Pin":"Next";buttons[2]=(sweep_mode&SWEEP_ENABLE)?"Hold":"Resume";buttons[3]="Return";}
    for (int i=0;i<4;++i) {
      rect(120*i+1,282,118,38,nav==i?SELECTED:SURFACE);
      label(120*i+60-5*strlen(buttons[i]),291,buttons[i],WHITE,1);
    }
    return;
  }
  if (!count) {
    label(155,128,(sweep_mode&SWEEP_ENABLE)?"Scanning...":"Sweep paused",GREEN,1);
    return;
  }
  if(view!=SURVEY){draw_live();return;}
  if (strip<28) {
    emblem(5,8,2);
    mhz(s,getFrequency(cursor));
    label(39,4,s,GREEN,1);
    label(122,4,"MHz",DIM,1);
    plot_printf(s,sizeof s,"%d dBm",db[cursor]);
    label(166,4,s,WHITE,1);
    int input=db[strongest]-get_attenuation()+setting.external_gain;
    if (!(sweep_mode&SWEEP_ENABLE)) label(260,4,"HOLD",AMBER,1);
    else if (input>(setting.extra_lna?-33:-10)) label(260,4,"HIGH RF",RF_ALARM,1);
    else if(sd_error)label(260,4,"SD ERROR",AMBER,1);
    else if(learn){plot_printf(s,sizeof s,"Learn %d/8",9-learn);label(260,4,s,AMBER,1);}
    else if(!cycle_ms && !setting.actual_sweep_time_us){
      label(260,4,"Await sweep",DIM,1);
    } else {
      plot_printf(s,sizeof s,"%ums %s",cycle_ms?cycle_ms:(unsigned)(setting.actual_sweep_time_us/1000),cycle_ms?"loop":"RF");
      label(260,4,s,DIM,1);
    }
    if(logging)label(390,4,"SD",GREEN,1);
    if (mv>0) {
      plot_printf(s,sizeof s,"%d.%02dV",mv/1000,mv%1000/10);
      label(419,4,s,mv<3500?AMBER:DIM,1);
    }
    rect(0,27,480,1,GRID);
  } else if(!fpv && display==4 && strip<252){
    int r=(strip-28)*LINES/224;
    waterfall_line(r);
    int mark=(strip-28)/54;
    if(mark<4){
      plot_printf(s,sizeof s,"%d",-mark*10);
      label(0,28+mark*54,s,DIM,1);
    }
    if(strip%10==0)rect(xpos(cursor),strip,1,2,AMBER);
  } else if(!fpv && display>=3 && strip>=252){
    mhz(s,start_hz);label(LEFT,255,s,DIM,1);
    plot_printf(s,sizeof s,"Floor %d dBm",floor_db);label(165,255,s,DIM,1);
    mhz(s,stop_hz);label(472-10*strlen(s),255,s,DIM,1);
  } else if (strip<(!fpv && display?(display==3?252:172):110)) {
    int h=!fpv && display?(display==3?219:121):77;
    for(int i=0;i<=10;++i) rect(LEFT+i*436/10,32,1,h,GRID);
    for(int i=0;i<120;i+=30) {
      int line=ypos(ceiling-i);
      rect(LEFT,line,437,1,GRID);
      if(strip>=line-6 && strip<line+16) {
        plot_printf(s,sizeof s,"%d",ceiling-i);
        label(0,line-4,s,DIM,1);
      }
    }
    if (baseline) curve(reference,DIM);
    curve(db,GREEN);
    int x=xpos(cursor);
    // Keep a single-bin peak visible through the marker.
    if(strip%8==0)rect(x,32,1,h,AMBER);
    for (int j=0;j<6;++j) rect(x-5+j,32+j,11-2*j,1,AMBER);
    if(strip>=152 && display!=3) {
      mhz(s,start_hz);label(LEFT,153,s,DIM,1);
      plot_printf(s,sizeof s,"RBW %u.%u kHz",actual_rbw_x10/10,actual_rbw_x10%10);
      label(166,153,s,DIM,1);
      mhz(s,stop_hz);label(472-10*strlen(s),153,s,DIM,1);
    }
  } else if((fpv || !display) && strip<152) {
    waterfall_line(strip-110);
  } else if(strip<172) {
    mhz(s,start_hz);label(LEFT,152,s,DIM,1);
    plot_printf(s,sizeof s,"Floor %d dBm",floor_db);label(165,152,s,DIM,1);
    mhz(s,stop_hz);label(472-10*strlen(s),152,s,DIM,1);
  } else if (strip<196) {
    rect(0,173,480,22,SURFACE);
    label(8,174,locked || nav==5?"Follow peak":waterfall?"Waterfall":"Peaks / MHz",locked?AMBER:DIM,1);
    label(180,174,"Inspect",GREEN,1);
    label(307,174,baseline?"Clear baseline":learn?"Cancel learn":"Set baseline",GREEN,1);
  } else if(waterfall) {
    int r=(strip-196)/2;
    waterfall_line(r);
    if(r<40) {
      plot_printf(s,sizeof s,"%d",-(r/10)*10);
      label(0,196+(r/10)*20,s,DIM,1);
    }
  } else {
    int j=(strip-196)/28, id=rows[j], y=196+28*j;
    if (id<0 || book[id].index<first) {
      if (!j) label(12,200,"No peaks above threshold",DIM,1);
      return;
    }
    signal_t *sig=&book[id];
    int p=sig->index;
    if (p==cursor) {
      rect(0,y,480,27,SELECTED);
      label(5,y+4,">",GREEN,1);
    }
    mhz(s,getFrequency(p));label(23,y+4,s,p==cursor?GREEN:WHITE,1);
    plot_printf(s,sizeof s,"%d dBm",sig->age?sig->level:db[p]);label(123,y+4,s,WHITE,1);
    label(213,y+4,allocation(sig->hz),DIM,1);
    for(int k=0;k<SAMPLES;++k) {
      int h=sig->bars[k];
      rect(285+4*k,y+25-h,3,h,GREEN);
    }
    if (baseline) {
      int delta=db[p]-reference[p];
      plot_printf(s,sizeof s,"%s%d dB",delta>0?"+":"",delta);
      label(395,y+4,s,delta>=10?AMBER:DIM,1);
    } else label(395,y+4,sig->age?"Recent":sig->hits<=3?"New":"Live",sig->age?DIM:sig->hits<=3?AMBER:GREEN,1);
  }
}

static int control_row(int key)
{
  if(panel==EDIT)return key/4;
  if(panel==TUNE)return key==4?-1:key;
  return key>=8?-1:key/2;
}

bool recon_draw(void)
{
  if (!recon_active()) return false;
  if (detector==DET_NONE && count && (count!=sweep_points || start_hz!=getFrequency(0) ||
                stop_hz!=getFrequency(count-1))) recon_enable(true);
  if (repaint || (redraw_request&REDRAW_AREA)) {
    ili9341_bulk_finish();
    int end=portrait?(full||panel?480:428):(full||panel?320:280);
    for(strip=0;strip<end;strip+=STRIP) {
      if(!portrait && panel && last_choice>=0 && !full && !(redraw_request&REDRAW_AREA)){
        int top=panel==EDIT?88:56;
        int row=strip<top?-1:(strip-top)/(panel==EDIT?58:66);
        if(row!=control_row(choice) && row!=control_row(last_choice))continue;
      }
      pixels=ili9341_get_cell_buffer();
      pixel_t bg=theme?0:RGBHEX(0x080c10);
      for(int p=0;p<(portrait?320:480)*STRIP;p++)pixels[p]=bg;
      if(portrait){
        portrait_strip();
        if(list_size())scroll_track();
        ili9341_bulk_continue(config.flip?478-strip:strip,0,STRIP,320);
        continue;
      }
      render_strip();
      if(list_size())scroll_track();
      if(detector==DET_NONE || panel)wheel_overlay();
      ili9341_bulk_continue(0,strip,480,STRIP);
    }
    ili9341_bulk_finish();
    last_choice=-1;
    full=repaint=false;
  }
  redraw_request=0;
  return true;
}
