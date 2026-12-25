// ReconSA preferences only. Stock presets and calibration retain their format.
#ifdef __USE_SD_CARD__
enum { PREF_WATERFALL=1, PREF_PORTRAIT=2, PREF_FPV=4 };
#define RECON_PREFS_V1 0x31505352u
static const char *const prefs_files[]={"RSAP0.CFG","RSAP1.CFG"};
typedef struct {
  uint64_t start, stop, pins[FAVORITES], ignored[FAVORITES];
  uint32_t rbw, sweep_time;
  uint16_t points;
  uint8_t theme, contrast, region, sensitivity, brightness, display;
  uint8_t flags, bank, npins, nignored;
  uint32_t reserved;
} recon_prefs_t;
typedef struct {
  uint32_t magic, generation;
  recon_prefs_t prefs;
  uint32_t checksum, reserved;
} recon_prefs_record_t;
_Static_assert(sizeof(recon_prefs_record_t)==152, "ReconSA settings file layout");
static recon_prefs_t saved_prefs;
static bool prefs_ready, prefs_retry;
static systime_t prefs_last_attempt;

static void capture_prefs(recon_prefs_t *p)
{
  memset(p,0,sizeof *p);
  bool tracking=view==HUNT || view==WATCH;
  bool in_fpv=fpv || (tracking && hunt_from_fpv);
  if(detector!=DET_NONE){
    p->start=det_return_a;p->stop=det_return_b;p->points=det_return_points;p->rbw=det_return_rbw;
  } else {
    p->start=in_fpv?survey_a:tracking?home_a:setting.frequency0;
    p->stop=in_fpv?survey_b:tracking?home_b:setting.frequency1;
    p->points=in_fpv?survey_points:tracking?home_points:sweep_points;
    p->rbw=in_fpv?survey_rbw:tracking?home_rbw:setting.rbw_x10;
  }
  p->sweep_time=setting.sweep_time_us;
  p->theme=theme;
  p->contrast=contrast;
  p->region=region;
  p->sensitivity=sensitivity;
  p->brightness=brightness;
  p->display=display;
  p->flags=(waterfall?PREF_WATERFALL:0)|(portrait?PREF_PORTRAIT:0)|(in_fpv?PREF_FPV:0);
  p->bank=bank;
  p->npins=npins;
  p->nignored=nignored;
  // Older settings records have zero here: Wi-Fi, first band, all DJI bands.
  p->reserved=det_last|(det_last_band<<8)|(last_band_region<<10)|(det_subprofile<<16)|
    ((uint32_t)last_band<<24)|((uint32_t)jog_step<<29);
  for(int i=0;i<npins;++i) p->pins[i]=pins[i];
  for(int i=0;i<nignored;++i) p->ignored[i]=ignored[i];
}

static uint32_t prefs_checksum(const recon_prefs_record_t *record)
{
  const uint8_t *bytes=(const uint8_t *)record;
  uint32_t hash=2166136261u;
  for(unsigned i=0;i<offsetof(recon_prefs_record_t,checksum);++i)
    hash=(hash^bytes[i])*16777619u;
  return hash;
}

static bool prefs_valid(const recon_prefs_record_t *record)
{
  const recon_prefs_t *p=&record->prefs;
  return record->magic==RECON_PREFS_V1 && record->checksum==prefs_checksum(record) &&
    p->start<=p->stop && p->points>=20 && p->points<=POINTS_COUNT &&
    p->theme<THEME_COUNT && p->contrast>=2 && p->contrast<=4 &&
    p->region<sizeof regions/sizeof regions[0] &&
    p->sensitivity>=6 && p->sensitivity<=16 && !(p->sensitivity&1) &&
    p->brightness<=2 && p->display<=4 && p->bank<sizeof channels/sizeof channels[0] &&
    p->npins<=FAVORITES && p->nignored<=FAVORITES &&
    !(p->flags&~(PREF_WATERFALL|PREF_PORTRAIT|PREF_FPV));
}

// Missing and damaged records are replaceable. I/O errors are not evidence
// that a slot is bad, so do not write to either slot in that case.
static bool newest_prefs(recon_prefs_record_t *latest,int *slot)
{
  *slot=-1;
  ili9341_bulk_finish();
  if(!SD_Inserted() || f_mount(fs_volume,"",1)!=FR_OK) return false;
  for(int i=0;i<2;++i) {
    FRESULT result=f_open(fs_file,prefs_files[i],FA_READ);
    if(result==FR_NO_FILE) continue;
    if(result!=FR_OK) return false;
    recon_prefs_record_t record;
    UINT got=0;
    bool exact=f_size(fs_file)==sizeof record;
    if(exact) result=f_read(fs_file,&record,sizeof record,&got);
    if(f_close(fs_file)!=FR_OK || result!=FR_OK) return false;
    if(!exact || got!=sizeof record || !prefs_valid(&record)) continue;
    if(*slot<0 || record.generation-latest->generation<0x80000000u) {
      *latest=record;
      *slot=i;
    }
  }
  return true;
}

static void recon_load_settings(void)
{
  recon_prefs_record_t record={0};
  int slot;
  if(newest_prefs(&record,&slot) && slot>=0) {
    const recon_prefs_t *p=&record.prefs;
    det_last=(p->reserved&255)<DET_COUNT?(p->reserved&255):DET_WIFI;
    det_last_band=(p->reserved>>8)&3;
    last_band_region=(p->reserved>>10)&3;
    last_band=(p->reserved>>24)&31;
    jog_step=p->reserved>>29;
    if(jog_step>=sizeof jog_steps/sizeof *jog_steps)jog_step=0;
    unsigned subprofile=(p->reserved>>16)&255;
    det_subprofile=subprofile<sizeof dji_bands?subprofile:0;
    theme=p->theme;contrast=p->contrast;region=p->region;sensitivity=p->sensitivity;
    brightness=p->brightness;display=p->display;bank=p->bank;
    waterfall=p->flags&PREF_WATERFALL;
    portrait=p->flags&PREF_PORTRAIT;
    lcd_setBrightness(brightness==1?35:brightness==2?65:100);
    npins=p->npins;nignored=p->nignored;
    for(int i=0;i<npins;++i) pins[i]=p->pins[i];
    for(int i=0;i<nignored;++i) ignored[i]=p->ignored[i];
    if(recon_active() && range_valid(p->start,p->stop)) {
      set_sweep_points(p->points);
      tune(p->start,p->stop);
      set_RBW(p->rbw);
      set_sweep_time_us(p->sweep_time);
      if(p->flags&PREF_FPV) fpv_enter();
    }
  }
  capture_prefs(&saved_prefs);
  prefs_ready=true;
  prefs_retry=false;
}

void recon_save_settings(void)
{
  if(!prefs_ready) return;
  recon_prefs_record_t next={.magic=RECON_PREFS_V1,.generation=1}, latest;
  capture_prefs(&next.prefs);
  if(!memcmp(&next.prefs,&saved_prefs,sizeof saved_prefs)) {
    prefs_retry=false;
    return;
  }
  if(!SD_Inserted()) {
    prefs_retry=false;
    return;
  }
  systime_t now=chVTGetSystemTimeX();
  if(prefs_retry && now-prefs_last_attempt<S2ST(2)) return;
  prefs_last_attempt=now;
  prefs_retry=true;

  int slot;
  bool ok=newest_prefs(&latest,&slot);
  if(ok) {
    if(slot>=0) next.generation=latest.generation+1;
    next.checksum=prefs_checksum(&next);
    ok=f_open(fs_file,prefs_files[slot==0?1:0],FA_CREATE_ALWAYS|FA_WRITE)==FR_OK;
    if(ok) {
      ok=write_card(&next,sizeof next);
      if(f_close(fs_file)!=FR_OK) ok=false;
    }
  }
  if(ok) {
    saved_prefs=next.prefs;
    if(message && !strcmp(message,"Settings save failed")) message=NULL;
    prefs_retry=false;
  } else {
    message="Settings save failed";
  }
  repaint=full=true;
}
#else
static void recon_load_settings(void){}
void recon_save_settings(void){}
#endif
