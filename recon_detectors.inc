// Receive-only sweeps. Profile windows describe spectrum, not transmitter identity.
typedef struct {uint32_t low,high;const char *label;} det_band_t;
typedef struct {const char *name,*metric;det_band_t bands[4];} det_profile_t;
#ifdef RECON_ZS405
#define WIFI_LOW_HIGH 5300000
#else
#define WIFI_LOW_HIGH 5350000
#endif
static const det_profile_t detectors[DET_AUTO]={
  {"Wi-Fi Survey","Sampled occupancy",{{2400000,2483500,"2.4 GHz"},{5150000,WIFI_LOW_HIGH,"5 GHz Lo"},{5470000,5725000,"5 GHz Mid"},{5725000,5850000,"5 GHz Hi"}}},
  {"Bluetooth Activity","Shared 2.4 GHz",{{2400000,2483500,"2.4 GHz"}}},
  {"LoRa / IoT","Sub-GHz activity",{{433050,434790,"433 MHz"},{863000,870000,"868 MHz"},{902000,928000,"915 MHz"},{920000,925000,"AS923"}}},
  {"Wireless Mic","Carrier activity",{{174000,216000,"VHF"},{470000,608000,"UHF Lo"},{614000,698000,"UHF Hi"},{2400000,2483500,"2.4 GHz"}}},
  {"Walkie-Talkie","Channel activity",{{446000,446200,"PMR446"},{462550,462725,"FRS 462"},{467550,467725,"FRS 467"},{26900,27410,"CB 27"}}},
  {"Cellular Survey","Downlink occupancy",{{925000,960000,"B8 900"},{1805000,1880000,"B3 1800"},{2110000,2170000,"B1 2100"},{2620000,2690000,"B7 2600"}}},
  {"Remote Controls","Observed bursts",{{314000,316000,"315 MHz"},{433050,434790,"433 MHz"},{863000,870000,"868 MHz"},{902000,928000,"915 MHz"}}},
  {"Wireless Cameras","Unconfirmed video",{{1200000,1300000,"1.2 GHz"},{2400000,2483500,"2.4 GHz"},{5645000,5945000,"5.8 GHz"}}},
  {"GNSS Monitor","Interference only",{{1565000,1585000,"L1"},{1217500,1237500,"L2"},{1166000,1187000,"L5"}}},
  {"DJI Recon","Signal compatibility",{{2400000,2483500,"2.4 GHz"},{5170000,5250000,"5.1 GHz"},{5725000,5850000,"5.8 GHz"}}},
};
static const char *const dji_profiles[]={"All","OcuSync 2.0","O4 aircraft","O4 Air Unit","O3 Air Unit"};
static const uint8_t dji_bands[]={7,5,7,6,4};
enum { DET_QUIET, DET_LOW, DET_MODERATE, DET_HIGH, DET_INCONCLUSIVE };
static const char *const det_levels[]={"Quiet","Low","Moderate","High","Inconclusive"};
typedef struct {
  int16_t peak, floor, held, background;
  uint16_t center_khz_offset, width_khz_step, bursts;
  uint8_t occupancy, samples, learned, score, logged;
  bool busy, crowded;
} det_stats_t;
static det_stats_t det_stats[4];
static uint8_t det_history[28], det_wifi[3];
static uint8_t det_auto_index,det_band,det_dwell,det_subprofile,det_last,det_last_band;
static uint8_t det_auto_seen[DET_AUTO];
static int det_parent,det_return_points;
static freq_t det_return_a,det_return_b;
static uint32_t det_return_rbw;
static bool det_return_run,det_learning,det_logging,det_have_log_time;
static systime_t det_log_time;

static const char *det_name(int profile)
{
  return profile==DET_AUTO?"Auto Survey":detectors[profile].name;
}

static int det_current(void)
{
  return detector==DET_AUTO?det_auto_index:detector;
}

static bool det_available(int profile,int band)
{
  const det_band_t *b=&detectors[profile].bands[band];
  return b->high && b->low*1000ULL>=START_MIN && b->high*1000ULL<=recon_stop_max() &&
    (profile!=DET_DJI || (dji_bands[det_subprofile]&(1u<<band)));
}

static int det_next_band(int profile,int band)
{
  for(int i=0;i<4;++i){
    band=(band+1)%4;
    if(det_available(profile,band)) return band;
  }
  return -1;
}

static int det_preferred_band(int profile)
{
  // Regional defaults. The other observation bands remain manually selectable.
  if(profile==DET_IOT || profile==DET_REMOTE){
    if(region==3) return profile==DET_IOT?3:1;
    if(region==1) return profile==DET_IOT?1:2;
    if(region==2) return profile==DET_IOT?2:0;
  }
  return 0;
}

static void det_tune(int band)
{
  if(band<0){message="No supported bands";return;}
  const det_band_t *b=&detectors[det_current()].bands[band];
  det_band=band;
  det_dwell=0;
  set_recon_range(b->low*1000ULL,b->high*1000ULL);
}

static void det_enter(int profile,int parent)
{
  int first_profile=profile==DET_AUTO?DET_WIFI:profile;
  int band=det_last==profile?det_last_band:det_preferred_band(first_profile);
  if(!det_available(first_profile,band)) band=det_next_band(first_profile,-1);
  if(band<0){message="No supported bands";return;}
  det_return_a=setting.frequency0;det_return_b=setting.frequency1;
  det_return_points=sweep_points;det_return_rbw=setting.rbw_x10;
  det_return_run=sweep_mode&SWEEP_ENABLE;
  det_parent=parent;
  detector=det_last=profile;
  det_last_band=band;
  det_auto_index=0;
  det_learning=det_logging=false;
  det_have_log_time=false;
  memset(det_stats,0,sizeof det_stats);
  memset(det_history,0,sizeof det_history);
  memset(det_auto_seen,0,sizeof det_auto_seen);
  memset(det_wifi,0,sizeof det_wifi);
  set_sweep_points(145);
  det_tune(band);
  set_RBW(0);
  sweep_mode|=SWEEP_ENABLE;
  show(LIVE);
}

static bool det_back(void)
{
  if(detector==DET_NONE) return false;
  detector=DET_NONE;
  det_logging=false;
  set_recon_range(det_return_a,det_return_b);
  set_sweep_points(det_return_points);
  set_RBW(det_return_rbw);
  recon_enable(true);
  if(!det_return_run) sweep_mode&=~SWEEP_ENABLE;
  show(det_parent);
  return true;
}

static void det_action(int key)
{
  repaint=full=true;
  message=NULL;
  if(key==0){
    if(detector==DET_AUTO){
      det_dwell=2;
      det_before_sweep();
    } else if(detector==DET_DJI){
      int previous=det_subprofile,next=-1;
      for(unsigned i=0;i<sizeof dji_bands && next<0;++i){
        det_subprofile=(det_subprofile+1)%sizeof dji_bands;
        next=det_next_band(DET_DJI,-1);
      }
      if(next<0){det_subprofile=previous;message="No supported bands";return;}
      memset(det_stats,0,sizeof det_stats);
      memset(det_history,0,sizeof det_history);
      det_learning=false;
      det_tune(next);
    } else {
      det_tune(det_next_band(detector,det_band));
    }
    det_last_band=det_band;
  } else if(key==1){
    if(detector==DET_AUTO){
      memset(det_auto_seen,0,sizeof det_auto_seen);
      memset(det_history,0,sizeof det_history);
    } else {
      det_learning=true;
      for(int i=0;i<4;++i)det_stats[i].learned=det_stats[i].score=0;
      memset(det_history,0,sizeof det_history);
      sweep_mode|=SWEEP_ENABLE;
    }
  } else if(key==2)toggle_sweep();
  else if(key==3){
#ifdef __USE_SD_CARD__
    det_logging=!det_logging;
    det_have_log_time=false;
    for(int i=0;i<4;++i)det_stats[i].logged=0;
#else
    message="No SD support";
#endif
  } else if(key==4)det_back();
}

static void det_before_sweep(void)
{
  if(det_dwell<2) return;
  if(detector==DET_DJI){
    det_tune(det_next_band(DET_DJI,det_band));
  } else if(detector==DET_AUTO){
    for(int i=0;i<DET_AUTO;++i){
      det_auto_index=(det_auto_index+1)%DET_AUTO;
      int band=det_preferred_band(det_auto_index);
      if(!det_available(det_auto_index,band))band=det_next_band(det_auto_index,-1);
      if(band<0)continue;
      memset(det_stats,0,sizeof det_stats);
      det_tune(band);
      return;
    }
  }
}

static int det_level(void)
{
  if(det_learning)return DET_INCONCLUSIVE;
  if(detector!=DET_DJI){
    const det_stats_t *s=&det_stats[det_band];
    return !s->samples || s->crowded?DET_INCONCLUSIVE:s->busy?DET_MODERATE:DET_QUIET;
  }
  bool usable=false,uncertain=false,active=false;
  int score=0;
  for(int i=0;i<4;++i){
    if(!det_available(DET_DJI,i))continue;
    const det_stats_t *s=&det_stats[i];
    if(s->learned<4 || s->crowded){uncertain=true;continue;}
    usable=true;
    active|=s->busy;
    if(s->score>score)score=s->score;
  }
  if(!usable || (!score && uncertain))return DET_INCONCLUSIVE;
  return score>=6?DET_HIGH:score>=3?DET_MODERATE:score || active?DET_LOW:DET_QUIET;
}

static void det_log(int status)
{
#ifdef __USE_SD_CARD__
  det_stats_t *s=&det_stats[det_band];
  if(!det_logging)return;
  if(!s->busy || s->crowded || status==DET_INCONCLUSIVE || status==DET_QUIET){
    s->logged=0;
    return;
  }
  systime_t now=chVTGetSystemTimeX();
  if(s->logged==status || (det_have_log_time && now-det_log_time<S2ST(10)))return;
  static const char header[]="date,time,profile,band,peak_dBm,active_bins_pct,status\r\n";
  uint32_t tr=rtc_get_tr_bin(),dr=rtc_get_dr_bin();
  char line[115];
  plot_printf(line,sizeof line,"20%02u-%02u-%02u,%02u:%02u:%02u,%s,%s,%d,%u,%s\r\n",
    dr>>16,(dr>>8)&255,dr&255,tr>>16,(tr>>8)&255,tr&255,det_name(det_current()),
    detectors[det_current()].bands[det_band].label,s->peak,s->occupancy,det_levels[status]);
  bool ok=open_card("RSADET.CSV",FA_OPEN_APPEND|FA_WRITE);
  if(ok){
    if(!f_size(fs_file))ok=write_card(header,sizeof header-1);
    if(ok)ok=write_card(line,strlen(line));
    if(f_close(fs_file)!=FR_OK)ok=false;
  }
  if(!ok){det_logging=false;message="SD event log failed";}
  s->logged=status;
  det_log_time=now;
  det_have_log_time=true;
#else
  (void)status;
#endif
}

static void det_sample(void)
{
  const int profile=det_current(),n=sweep_points;
  const det_band_t *b=&detectors[profile].bands[det_band];
  if(n<20 || n>POINTS_COUNT || getFrequency(0)!=b->low*1000ULL ||
     getFrequency(n-1)!=b->high*1000ULL)return;
  det_stats_t *s=&det_stats[det_band];
  uint16_t buckets[64]={0};
  int peak=-200,index=0,valid=0;
  for(int i=0;i<n;++i){
    float v=actual_t[i];
    db[i]=v>=-200 && v<=150?(int)v:-201;
    if(db[i]<-200)continue;
    ++valid;
    buckets[limit((db[i]+200)/5,0,63)]++;
    if(db[i]>peak){peak=db[i];index=i;}
  }
  if(det_dwell<2)++det_dwell;
  if(valid<n*3/4){s->samples=0;s->score=0;full=repaint=true;return;}
  int rank=(valid+1)/2,floor=-200;
  for(int i=0;i<64;++i){
    if((rank-=buckets[i])<=0){floor=i*5-198;break;}
  }
  int threshold=floor+sensitivity,baseline_threshold=s->background+sensitivity;
  if(s->learned>=4 && baseline_threshold>threshold)threshold=baseline_threshold;
  int hits=0,lo=index,hi=index;
  for(int i=0;i<n;++i)hits+=db[i]>=threshold;
  while(lo>0 && db[lo-1]>=threshold)--lo;
  while(hi+1<n && db[hi+1]>=threshold)++hi;
  uint32_t span=b->high-b->low;
  uint32_t width=peak>=threshold?(hi-lo+1)*span/(n-1):0;
  s->width_khz_step=width/10;
  s->center_khz_offset=index*span/(n-1)/10;
  s->peak=peak;
  s->floor=floor;
  if(!s->samples || peak>s->held)s->held=peak;
  if(s->samples<255)++s->samples;
  s->occupancy=hits*100/valid;
  s->crowded=s->occupancy>60 || peak-get_attenuation()+setting.external_gain>(setting.extra_lna?-33:-20);
  if(profile==DET_GNSS && s->learned>=4 && floor>=s->background+sensitivity)hits=1;
  if(hits && !s->busy && s->bursts<UINT16_MAX)++s->bursts;
  s->busy=hits!=0;
  if(det_learning && s->learned<4 && !s->crowded){
    int level=profile==DET_GNSS?floor:peak;
    if(!s->learned || level>s->background)s->background=level;
    ++s->learned;
    if(detector!=DET_DJI)det_learning=s->learned<4;
    else {
      det_learning=false;
      for(int i=0;i<4;++i)
        if(det_available(DET_DJI,i) && det_stats[i].learned<4)det_learning=true;
    }
  }
  if(profile==DET_DJI){
    bool candidate=s->learned>=4 && !det_learning && !s->crowded && width>=6000 && width<=45000;
    s->score=limit(s->score+(candidate?2:-2),0,8);
  }
  if(profile==DET_WIFI && det_band==0){
    for(int c=0;c<3;++c){
      int channel=2412000+25000*c,total=0,active=0;
      for(int i=0;i<n;++i){
        int khz=b->low+i*span/(n-1);
        if(khz<channel-10000 || khz>channel+10000)continue;
        ++total;active+=db[i]>=threshold;
      }
      det_wifi[c]=total?active*100/total:0;
    }
  }
  if(detector==DET_AUTO)det_auto_seen[profile]=s->crowded?3:s->busy?2:1;
  memmove(det_history,det_history+1,sizeof det_history-1);
  det_history[sizeof det_history-1]=limit(peak-floor,0,60);
  int status=det_level();
  det_log(status);
  full=repaint=true;
}

static void det_strip(void)
{
  int width=portrait?320:480, bottom=portrait?428:280;
  const det_profile_t *p=&detectors[det_current()];
  const det_band_t *b=&p->bands[det_band];
  const det_stats_t *s=&det_stats[det_band];
  int status=det_level();
  pixel_t accent=status==DET_HIGH?AMBER:GREEN;
  char text[42];
  if(strip>=bottom){
    const char *keys[]={detector==DET_AUTO?"Next":detector==DET_DJI?(portrait?"Mode":"Profile"):"Band",
      detector==DET_AUTO?"Reset":"Learn",sweep_mode&SWEEP_ENABLE?"Hold":"Resume",det_logging?"Stop":"Log","Back"};
    for(int i=0;i<5;++i){
      int w=width/5;
      rect(i*w+1,bottom+2,w-2,portrait?48:36,nav==i?SELECTED:SURFACE);
      if(nav==i)rect(i*w,bottom+2,w,3,FOCUS);
      label(i*w+w/2-5*(int)strlen(keys[i]),bottom+11,keys[i],WHITE,1);
    }
    return;
  }
  if(strip<44){
    emblem(6,8,2);
    label(39,4,det_name(detector),WHITE,1);
    label(width-42,4,(sweep_mode&SWEEP_ENABLE)?"LIVE":"HOLD",GREEN,1);
    rect(0,25,width,1,GRID);
    label(8,26,message?message:detector==DET_AUTO?p->name:detector==DET_DJI?dji_profiles[det_subprofile]:b->label,DIM,1);
    return;
  }
  if(detector==DET_DJI){
    label(8,47,"RF likelihood",DIM,1);
    label(8,70,det_learning?"Learning":det_levels[status],accent,2);
    int strength=status==DET_INCONCLUSIVE?0:status;
    for(int i=0;i<12;++i)
      rect(8+i*(width-16)/12,116,(width-16)/12-2,12,i<4*strength?accent:GRID);
    for(int i=0;i<3;++i){
      const det_stats_t *band=&det_stats[i];
      int y=136+i*25;
      label(8,y,p->bands[i].label,DIM,1);
      rect(88,y+5,width-171,8,GRID);
      if(band->samples){
        rect(88,y+5,limit(band->peak-band->floor,0,60)*(width-171)/60,8,GREEN);
        plot_printf(text,sizeof text,"%d dBm",band->peak);
        label(width-77,y,text,WHITE,1);
      } else label(width-77,y,det_available(DET_DJI,i)?"...":"--",DIM,1);
    }
    label(8,212,"Identity unconfirmed",DIM,1);
  } else {
    label(8,49,p->metric,DIM,1);
    if(!s->samples)label(8,78,"Waiting for sweep",GREEN,1);
    else {
      plot_printf(text,sizeof text,"%d dBm",s->peak);label(8,70,text,WHITE,2);
      mhz(text,(b->low+s->center_khz_offset*10)*1000ULL);
      label(8,115,text,GREEN,1);label(115,115,"MHz",DIM,1);
      plot_printf(text,sizeof text,"Floor %d   Hold %d",s->floor,s->held);label(8,141,text,DIM,1);
      if(detector==DET_REMOTE || detector==DET_BT)
        plot_printf(text,sizeof text,"%u observed bursts",s->bursts);
      else if(detector==DET_CAMERA)
        plot_printf(text,sizeof text,"Approx. width %u kHz",s->width_khz_step*10);
      else if(detector==DET_GNSS && s->learned>=4)
        plot_printf(text,sizeof text,"Floor change %+d dB",s->floor-s->background);
      else plot_printf(text,sizeof text,"%u%% active bins",s->occupancy);
      label(8,167,text,det_learning?AMBER:WHITE,1);
      if(det_learning)label(8,193,"Learning background",AMBER,1);
      else if(detector==DET_WIFI && det_band==0){
        plot_printf(text,sizeof text,"Ch1 %u%%  Ch6 %u%%  Ch11 %u%%",det_wifi[0],det_wifi[1],det_wifi[2]);
        label(8,193,text,GREEN,1);
      } else if(detector==DET_GNSS || s->crowded){
        label(8,193,s->crowded?"Crowded / high input":s->learned<4?"Learn local floor":s->busy?"Elevated energy":"At background",DIM,1);
      }
    }
  }
  if(detector==DET_AUTO){
    static const char *const abbreviations[]={"Wi","BT","Io","Mi","Ra","Ce","Re","Ca","GN","DJ"};
    for(int i=0;i<DET_AUTO;++i){
      int w=(width-16)/DET_AUTO,x=8+i*w;
      rect(x,224,w-2,14,det_auto_seen[i]==2?GREEN:det_auto_seen[i]==3?AMBER:GRID);
      label(x+3,243,abbreviations[i],i==det_auto_index?GREEN:DIM,1);
    }
  } else {
    int y=portrait?396:272,height=portrait?144:34,step=(width-16)/(int)sizeof det_history;
    rect(8,y,width-16,1,GRID);
    for(unsigned i=0;i<sizeof det_history;++i){
      int h=det_history[i]*height/60;
      rect(8+i*step,y-h,step-2,h,accent);
    }
  }
}
