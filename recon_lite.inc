// Basic-only additions to the stock display and menu. GPL-3.0-or-later.
enum { LITE_PEAKS=8 };
static const uint32_t lite_steps[]={0,5000,10000,12500,25000,100000};
static const char *const lite_step_names[]={"Auto","5 kHz","10 kHz","12.5 kHz","25 kHz","100 kHz"};
static uint8_t lite_step, lite_band[2], lite_peaks, lite_high_mask;
static uint32_t lite_hz[LITE_PEAKS], lite_jog_hz, lite_start, lite_stop;
static int16_t lite_db[LITE_PEAKS];
static int16_t lite_index;
static int8_t lite_marker=-1;

static bool lite_receive(void)
{
  return setting.mode==M_LOW || setting.mode==M_HIGH;
}

static void lite_record(uint32_t hz, int16_t db, uint32_t tolerance, bool high)
{
  unsigned pos=0;
  for (;pos<lite_peaks;++pos) {
    uint32_t old=lite_hz[pos];
    if (((lite_high_mask>>pos)&1)==high && (old>hz?old-hz:hz-old)<=tolerance) {
      if (lite_db[pos]>db) { hz=old; db=lite_db[pos]; }
      break;
    }
  }
  if (pos==lite_peaks && lite_peaks<LITE_PEAKS) ++lite_peaks;
  if (pos==LITE_PEAKS) --pos;
  memmove(lite_hz+1,lite_hz,pos*sizeof lite_hz[0]);
  memmove(lite_db+1,lite_db,pos*sizeof lite_db[0]);
  unsigned mask=(1u<<pos)-1;
  lite_high_mask=(lite_high_mask&~(mask|(1u<<pos)))|((lite_high_mask&mask)<<1)|high;
  lite_hz[0]=hz;
  lite_db[0]=db;
}

void recon_lite_sample(void)
{
  if (!lite_receive() || sweep_points<3 || FREQ_IS_CW() ||
      !IS_TRACES_ENABLED(TRACE_ACTUAL_FLAG) ||
      (sweep_mode&(SWEEP_REMOTE|SWEEP_SELFTEST|SWEEP_CALIBRATE))) return;
  uint32_t min=setting.mode==M_LOW?100000:240000000;
  uint32_t max=setting.mode==M_LOW?350000000:960000000;
  int strongest=-1;
  float sum=0;
  unsigned samples=0;
  for (int i=0;i<sweep_points;++i) {
    if (!(i&7)) { sum+=actual_t[i]; ++samples; }
    uint32_t hz=getFrequency(i);
    if (hz>=min && hz<=max && i>0 && i<sweep_points-1 &&
        actual_t[i]>=actual_t[i-1] && actual_t[i]>actual_t[i+1] &&
        (strongest<0 || actual_t[i]>actual_t[strongest])) strongest=i;
  }
  if (strongest>=0 && actual_t[strongest]>=sum/samples+8)
    lite_record(getFrequency(strongest),actual_t[strongest],
                (getFrequency(sweep_points-1)-getFrequency(0))/(2*(sweep_points-1)),
                setting.mode==M_HIGH);
}

static int lite_move_marker(int status)
{
  int index=markers[active_marker].index;
  int direction=!!(status&EVT_UP)-!!(status&EVT_DOWN);
  if (!direction || sweep_points<2) return index;
  if (!lite_step || !lite_receive()) {
    lite_marker=-1;
    index+=direction;
    return index<0?0:index>=sweep_points?sweep_points-1:index;
  }
  uint32_t start=getFrequency(0), stop=getFrequency(sweep_points-1);
  if (start>=stop) return index;
  if (active_marker!=lite_marker || index!=lite_index || start!=lite_start || stop!=lite_stop)
    lite_jog_hz=getFrequency(index);
  int32_t requested=(int32_t)lite_jog_hz+direction*(int32_t)lite_steps[lite_step];
  lite_jog_hz=requested<(int32_t)start?start:requested>(int32_t)stop?stop:(uint32_t)requested;
  int a=0,b=sweep_points-1;
  while (a<b) {
    int mid=(a+b)/2;
    if (getFrequency(mid)<lite_jog_hz) a=mid+1; else b=mid;
  }
  lite_index=a && lite_jog_hz-getFrequency(a-1)<getFrequency(a)-lite_jog_hz?a-1:a;
  lite_marker=active_marker;
  lite_start=start;
  lite_stop=stop;
  return lite_index;
}

typedef struct { const char *name; uint32_t low,high; } lite_band_t;
static const lite_band_t lite_bands[2][4]={
  {{"HF / 1.8-30",1800000,30000000},{"6 m / 50-54",50000000,54000000},
   {"FM / 88-108",88000000,108000000},{"2 m / 144-148",144000000,148000000}},
  {{"UHF / 300-500",300000000,500000000},{"433 MHz",433050000,434790000},
   {"868 MHz",863000000,870000000},{"915 MHz",902000000,928000000}}
};

static UI_FUNCTION_ADV_CALLBACK(lite_band_cb)
{
  (void)item;
  unsigned high=setting.mode==M_HIGH;
  const lite_band_t *band=&lite_bands[high][data];
  if (b) {
    b->param_1.text=band->name;
    b->icon=lite_band[high]==data?BUTTON_ICON_GROUP_CHECKED:BUTTON_ICON_GROUP;
    return;
  }
  if (!lite_receive()) return;
  lite_band[high]=data;
  if (band->low>=get_sweep_frequency(ST_STOP)) {
    set_sweep_frequency(ST_STOP,band->high);
    set_sweep_frequency(ST_START,band->low);
  } else {
    set_sweep_frequency(ST_START,band->low);
    set_sweep_frequency(ST_STOP,band->high);
  }
  ui_mode_normal();
}

static const menuitem_t lite_band_menu[]={
  { MT_ADV_CALLBACK|MT_REPEATS, DATA_STARTS_REPEATS(0,4), "%s", lite_band_cb },
  { MT_CANCEL,0,"BACK",NULL },
  { MT_NONE,0,NULL,NULL }
};

static UI_FUNCTION_CALLBACK(lite_open_bands)
{
  (void)item; (void)data;
  if (!lite_receive()) return;
  menu_push_submenu(lite_band_menu);
  selection=lite_band[setting.mode==M_HIGH];
  draw_menu();
}

static UI_FUNCTION_ADV_CALLBACK(lite_step_cb)
{
  (void)item; (void)data;
  if (b) { b->param_1.text=lite_step_names[lite_step]; return; }
  lite_step=(lite_step+1)%ARRAY_COUNT(lite_steps);
  lite_marker=-1;
}

static UI_FUNCTION_ADV_CALLBACK(lite_peak_cb)
{
  (void)item;
  if (b) {
    if (data<lite_peaks)
      plot_printf(uistat.text,sizeof uistat.text,"%c %.4QHz\n%d dBm",
                  lite_high_mask&(1u<<data)?'H':'L',(freq_t)lite_hz[data],(int)lite_db[data]);
    else strcpy(uistat.text,"--");
    b->param_1.text=uistat.text;
  }
}

static UI_FUNCTION_CALLBACK(lite_clear)
{
  (void)item; (void)data;
  lite_peaks=lite_high_mask=0;
  draw_menu();
}

static const menuitem_t lite_journal[]={
  { MT_ADV_CALLBACK|MT_REPEATS, DATA_STARTS_REPEATS(0,LITE_PEAKS), "%s", lite_peak_cb },
  { MT_CALLBACK,0,"CLEAR",lite_clear },
  { MT_CANCEL,0,"BACK",NULL },
  { MT_NONE,0,NULL,NULL }
};

static const menuitem_t lite_menu[]={
  { MT_ADV_CALLBACK,0,"JOG: %s",lite_step_cb },
  { MT_CALLBACK,0,"BANDS",lite_open_bands },
  { MT_SUBMENU,0,"JOURNAL",lite_journal },
  { MT_CANCEL,0,"BACK",NULL },
  { MT_NONE,0,NULL,NULL }
};
