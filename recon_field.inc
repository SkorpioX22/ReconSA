// Survey history and field controls. Included only by recon.c.
static const char *allocation(freq_t f)
{
  unsigned k=f/1000;
  if(k>=87500 && k<=108000)return "FM";
  if(k>=118000 && k<137000)return "Air";
  if(k>=156000 && k<=162050)return "Marine";
  if(k>=433050 && k<=434790)return "433";
  if(k>=446000 && k<446200 && region==1)return "PMR";
  if(k>=902000 && k<=928000 && region==2)return "ISM";
  if(k>=2400000 && k<=2483500)return "2.4G";
  if(k>=5645000 && k<=5945000)return "5.8G";
  return k<30000?"HF/LF":k<300000?"VHF":k<3000000?"UHF":"SHF";
}

static void waterfall_line(int r)
{
  static const pixel_t map[]={
    0,RGBHEX(0x050e24),RGBHEX(0x0a1b42),RGBHEX(0x0e3066),
    RGBHEX(0x114e98),RGBHEX(0x086bc1),RGBHEX(0x008eda),RGBHEX(0x00afea),
    RGBHEX(0x1ad5ef),RGBHEX(0x75e7e1),RGBHEX(0xdff19c),RGBHEX(0xffdb59),
    RGBHEX(0xffac36),RGBHEX(0xff7832),RGBHEX(0xffdbbd),RGBHEX(0xffffff)
  };
  pixel_t lut[16];
  for(int i=0;i<16;++i){
    int k=limit((i*3)/contrast,0,15);
    if(theme==NIGHT_OPS)lut[i]=RGBHEX((k*16)<<16);
    else if(theme==TERMINAL)lut[i]=RGBHEX(((k*k/2)<<16)|((k*17)<<8)|(k*8));
    else lut[i]=theme==NIGHT?RGBHEX((k*16<<16)|(k*k/2<<8)|k):map[k];
  }
  if(portrait){
    const uint8_t *row=water_row((head+r)%LINES);
    for(int x=0;x<280;x++){
      int lo=x*BINS/280,hi=(x+1)*BINS/280,level=0;
      for(int j=lo;j<hi;j++){
        int v=(row[j/2]>>(4*(j&1)))&15;
        if(v>level)level=v;
      }
      pixels[pixel_offset(LEFT+x,0)]=pixels[pixel_offset(LEFT+x,1)]=lut[level];
    }
    return;
  }
  for(int dy=0;dy<2;dy++){
    const uint8_t *row=water_row((head+r+(fpv || !display?dy:0))%LINES);
    pixel_t *out=pixels+dy*480+LEFT;
    for(int i=0;i<BINS/2;++i){
      *out++=lut[row[i]&15];*out++=lut[row[i]>>4];
    }
  }
}

static int slot(int p)
{
  for(int i=0;i<SLOTS;++i)if(book[i].index==p && book[i].hits)return i;
  return -1;
}

static void journal_record(freq_t hz,int16_t level,freq_t spacing)
{
  uint32_t key=(uint32_t)((hz+2)/4);
  uint32_t tolerance=(uint32_t)(spacing/8);
  unsigned i=0;
  for(;i<journal_count;++i){
    uint32_t saved=journal_frequency[i];
    if((saved>key?saved-key:key-saved)<=tolerance){
      if(journal_peak[i]>level){key=saved;level=journal_peak[i];}
      break;
    }
  }
  if(i==journal_count && journal_count<SLOTS)++journal_count;
  if(i==SLOTS)--i;
  memmove(journal_frequency+1,journal_frequency,i*sizeof journal_frequency[0]);
  memmove(journal_peak+1,journal_peak,i*sizeof journal_peak[0]);
  journal_frequency[0]=key;
  journal_peak[0]=level;
}

static void remember(void)
{
  for(int j=0;j<ROWS;++j) rows[j]=-1;
  if(view==HUNT || view==WATCH) {
    // Monitor the selected frequency, not the strongest unrelated channel.
    if(target<start_hz || target>stop_hz || stop_hz<=start_hz) {
      view=SURVEY;advance=false;full=true;return;
    }
    cursor=limit((int)(((target-start_hz)*(count-1)+(stop_hz-start_hz)/2)/(stop_hz-start_hz)),first,count-1);
    locked=true;
    hunt_level=db[cursor];
    if(!trail_len)hunt_base=hunt_peak=hunt_level;
    if(hunt_level>hunt_peak)hunt_peak=hunt_level;
    if(trail_len==116)memmove(trail,trail+1,115);else ++trail_len;
    trail[trail_len-1]=limit((hunt_level+130)/2,1,68);
    if(view==WATCH && ++dwell>=(hunt_level>=floor_db+sensitivity?6:2)) advance=true;
    return;
  }
  for(int i=0;i<SLOTS;++i) {
    signal_t *s=&book[i];
    if(s->index<0 || !s->hits)continue;
    ++s->scans;
    if(s->age<255)++s->age;
    memmove(s->bars,s->bars+1,SAMPLES-1);
    s->bars[SAMPLES-1]=0;
  }
  int used=0;
  for(int j=0;j<ROWS && peaks[j]>=0;++j) {
    int p=peaks[j], id=slot(p);
    freq_t f=getFrequency(p);
    if(view==SURVEY && !fpv)
      journal_record(f,db[p],(stop_hz-start_hz)/(count-1));
    if(id<0) {
      int oldest=-1;
      for(int i=0;i<SLOTS;++i) {
        signal_t *s=&book[i];
        if(!s->hits){id=i;break;}
        if(s->index>=0 && s->age==0)continue;
        int age=s->index<0?256:s->age;
        if(age>oldest){oldest=age;id=i;}
      }
      if(id<0)continue;
      book[id]=(signal_t){.hz=f,.index=p,.scans=1,.peak=db[p]};
    }
    signal_t *s=&book[id];
    ++s->hits;
    s->last=rtc_get_tr_bin();
    s->age=0;
    s->level=db[p];
    if(db[p]>s->peak)s->peak=db[p];
    s->bars[SAMPLES-1]=limit((db[p]+120)/4,1,23);
    rows[used++]=id;
  }
  for(int age=1;age<=5 && used<ROWS;++age)
    for(int i=0;i<SLOTS && used<ROWS;++i)
      if(book[i].index>=0 && book[i].age==age)rows[used++]=i;
}

static void pin(freq_t hz)
{
  for(int j=0;j<npins;++j)if(pins[j]==hz) {
    --npins;
    for(;j<npins;++j)pins[j]=pins[j+1];
    message="Removed from favorites";return;
  }
  if(npins>=FAVORITES){message="All six pins used";return;}
  pins[npins++]=hz;message="Pinned to favorites";
}

static bool hunt_from_fpv;
static void focus(freq_t hz,int mode)
{
  freq_t max=recon_stop_max();
  if(hz<START_MIN || hz>max || max-START_MIN<1000000) {
    message="Outside current input range";return;
  }
  if(view!=WATCH && view!=HUNT) {
    home_a=setting.frequency0;home_b=setting.frequency1;
    home_points=sweep_points;home_rbw=setting.rbw_x10;
  }
  freq_t a=hz>START_MIN+500000?hz-500000:START_MIN;
  if(a>max-1000000)a=max-1000000;
  hunt_from_fpv=fpv;
  set_sweep_points(101);
  tune(a,a+1000000);
  set_RBW(0);
  target=hz;view=mode;trail_len=dwell=0;
  show(LIVE);
}

void recon_before_sweep(void)
{
  if(detector!=DET_NONE){det_before_sweep();return;}
  if(view==WATCH && advance && npins && !panel) {
    advance=false;
    watch_index=(watch_index+1)%npins;
    focus(pins[watch_index],WATCH);
  }
}

static void return_home(void)
{
  if(view==WATCH || view==HUNT) {
    set_sweep_points(home_points);
    tune(home_a,home_b);
    set_RBW(home_rbw);
    fpv=hunt_from_fpv;
    hunt_from_fpv=false;
  }
  view=SURVEY;show(LIVE);
}

// LCD and FatFs share spi_buffer. Finish the DMA transaction and close each
// file before handing the buffer back to the display. No card I/O in an ISR.
static char recent[6][22];
static int recent_count;
#ifdef __USE_SD_CARD__
static bool open_card(const char *name, BYTE mode)
{
  ili9341_bulk_finish();
  return SD_Inserted() && f_mount(fs_volume,"",1)==FR_OK &&
         f_open(fs_file,name,mode)==FR_OK;
}

static bool write_card(const void *data, UINT n)
{
  UINT wrote=0;
  return f_write(fs_file,data,n,&wrote)==FR_OK && wrote==n;
}

static void sd_event(void)
{
  static const char header[]="date,time,MHz,dBm,floor_dBm\r\n";
  char line[80],freq[20];
  uint32_t tr=rtc_get_tr_bin(),dr=rtc_get_dr_bin();
  mhz(freq,getFrequency(cursor));
  plot_printf(line,sizeof line,"20%02u-%02u-%02u,%02u:%02u:%02u,%s,%d,%d\r\n",
    dr>>16,(dr>>8)&255,dr&255,tr>>16,(tr>>8)&255,tr&255,freq,db[cursor],floor_db);
  bool ok=open_card("RSA1.CSV",FA_OPEN_APPEND|FA_WRITE);
  if(ok) {
    if(f_size(fs_file)==0)ok=write_card(header,sizeof(header)-1);
    if(ok)ok=write_card(line,strlen(line));
    if(f_close(fs_file)!=FR_OK)ok=false;
  }
  sd_error=!ok;
  if(!ok)logging=false;else ++sessions;
}

static void review_card(void)
{
  static char tail[384];
  recent_count=0;
  if(!open_card("RSA1.CSV",FA_READ)){message="No RSA1.CSV on card";return;}
  UINT got=0;
  FSIZE_t len=f_size(fs_file);
  bool cut=len>=sizeof tail;
  bool ok=(!cut || f_lseek(fs_file,len-sizeof(tail)+1)==FR_OK) &&
    f_read(fs_file,tail,sizeof(tail)-1,&got)==FR_OK;
  f_close(fs_file);
  if(!ok){message="SD read failed";return;}
  tail[got]=0;
  char *p=strchr(tail,'\n');
  while(p && *++p) {
    char *end=strchr(p,'\n');
    if(!end)break;
    *end=0;
    if(end-p>=24 && p[10]==',' && p[19]==',') {
      char *f=p+20,*comma=strchr(f,',');
      if(comma && comma-f<=10) {
        *comma=0;p[19]=0;
        memmove(recent+1,recent,sizeof(recent[0])*5);
        plot_printf(recent[0],22,"%s %s",p+11,f);
        if(recent_count<6)++recent_count;
      }
    }
    p=end;
  }
  show(LIBRARY);
}

static void pins_card(bool save)
{
  // Explicit, versioned 8.3 file. Only replace a file bearing our signature.
  struct {uint32_t magic,n;freq_t f[FAVORITES];} data;
  UINT got=0;
  bool exists=open_card("RSA1.PIN",FA_READ);
  if(exists) {
    bool ok=f_read(fs_file,&data,sizeof data,&got)==FR_OK && got==sizeof data &&
            data.magic==0x52534131 && data.n<=FAVORITES;
    f_close(fs_file);
    if(!ok){message="Invalid pin file";return;}
  }
  if(save) {
    data.magic=0x52534131;data.n=npins;memcpy(data.f,pins,sizeof pins);
    if(!open_card("RSA1.PIN",FA_WRITE|(exists?FA_OPEN_EXISTING:FA_CREATE_NEW))) {
      message="Cannot open pin file";return;
    }
    bool ok=write_card(&data,sizeof data);
    if(f_close(fs_file)!=FR_OK)ok=false;
    message=ok?"Pins saved":"SD write failed";
  } else if(exists) {
    for(unsigned i=0;i<data.n;++i)if(data.f[i]<START_MIN || data.f[i]>recon_stop_max()) {
      message="Pin outside input range";return;
    }
    npins=data.n;memcpy(pins,data.f,sizeof pins);message="Pins loaded";
  } else message="No saved pins";
}
#else
static void sd_event(void){logging=false;sd_error=true;}
static void review_card(void){message="No SD support";}
static void pins_card(bool save){(void)save;message="No SD support";}
#endif

static void action(void)
{
  repaint=true;
  if(panel==LIVE) {
    if(choice==3){return_home();return;}
    if(!count)return;
    if(view==DETAIL) {
      if(choice==0)focus(getFrequency(cursor),HUNT);
      if(choice==1)pin(getFrequency(cursor));
      if(choice==2)show(NOTES);
    } else {
      if(choice==0)trail_len=0;
      if(choice==1) {
        if(view==WATCH){advance=true;sweep_mode|=SWEEP_ENABLE;}
        else pin(target);
      }
      if(choice==2){toggle_sweep();full=true;}
    }
    return;
  }
  if(choice==8){recon_back();return;}
  switch(panel) {
    case MENU:
      switch(list_top+choice) {
        case 0:if(count){locked=true;view=DETAIL;show(LIVE);}else message="Wait for a sweep";break;
        case 1:if(count)focus(getFrequency(cursor),HUNT);else message="Wait for a sweep";break;
        case 2:show(PINS);break;
        case 3:show(JOURNAL);break;
        case 4:baseline=false;learn=8;sweep_mode|=SWEEP_ENABLE;show(LIVE);break;
        case 5:show(CARD);break;
        case 6:show(OPTIONS);break;
        case 7:fpv_enter();break;
        case 8:det_enter(DET_DJI,MENU);break;
        case 9:show(DETECTORS);break;
      }break;
    case DETECTORS:
      if(list_top+choice<DET_COUNT)det_enter(list_top+choice,DETECTORS);
      break;
    case OPTIONS:
      switch(list_top+choice) {
        case 0:set_sweep_points(sweep_points==450?145:sweep_points==145?290:450);
               recon_enable(true);sweep_mode|=SWEEP_ENABLE;break;
        case 1:sensitivity=sensitivity==16?6:sensitivity+2;break;
        case 2:region=(region+1)%4;break;
        case 3:brightness=(brightness+1)%3;lcd_setBrightness(brightness==1?35:brightness==2?65:100);break;
        case 4:nignored=0;message="Exclusions cleared";break;
        case 5:set_RBW(0);set_sweep_time_us(0);show(LIVE);break;
        case 6:recon_enable(false);break;
        case 7:show(DISPLAY);break;
        case 8:jog_step=(jog_step+1)%7;jog_target=0;break;
      }break;
    case DISPLAY:
      if(choice<=2){display=choice==0?0:choice==1?3:4;waterfall=false;show(LIVE);}
      else if(choice==3)contrast=contrast==4?2:contrast+1;
      else if(choice==4){theme=(theme+1)%THEME_COUNT;full=true;}
      else if(choice==5){show(LIVE);screen_lock=true;}
      else if(choice==6){
        if(previous_b>previous_a)tune(previous_a,previous_b);
        else message="No previous range";
      } else {portrait=!portrait;show(LIVE);}
      break;
    case NOTES:
      if(!count){show(LIVE);break;}
      if(choice<3) {
        freq_t span=(stop_hz-start_hz)/(choice==0?2:choice==1?5:10);
        freq_t f=getFrequency(cursor);
        freq_t a=f>=START_MIN+span/2?f-span/2:START_MIN;
        if(a+span>recon_stop_max())a=recon_stop_max()-span;
        tune(a,a+span);
      } else if(choice==3) {
        if(nignored<FAVORITES) {
          ignored[nignored++]=getFrequency(cursor);
          int id=slot(cursor);if(id>=0)book[id].index=-1;
          locked=false;return_home();
        } else message="Clear exclusions in Settings";
      } else if(choice==4)pin(getFrequency(cursor));
      else if(choice==5){locked=false;return_home();}
      else if(choice==6){sd_event();message=sd_error?"SD write failed":"Saved to RSA1.CSV";}
      else return_home();
      break;
    case PINS:
      if(choice<npins)focus(pins[choice],HUNT);
      else if(choice==6 && npins){watch_index=0;focus(pins[0],WATCH);}
      else if(choice==7)show(CARD);
      else message="Inspect a peak, then tap Pin";
      break;
    case JOURNAL:
      if(list_top+choice==SLOTS+1){scroll_to(0);choice=0;}
      else if(list_top+choice==SLOTS){journal_count=0;scroll_to(0);choice=0;message="Journal cleared";}
      else {
        int j=list_top+choice;
        if(j<journal_count)focus(4ULL*journal_frequency[j],HUNT);
      }
      break;
    case CARD:
      if(choice==0) {
        if(logging){logging=false;message="Logging stopped";}
        else if(count){logging=true;sd_event();last_log=chVTGetSystemTimeX();if(logging)show(LIVE);}
        else message="Wait for a sweep";
      } else if(choice==1)review_card();
      else if(choice==2 || choice==3)pins_card(choice==2);
      else if(choice==4 && count){sd_event();message=sd_error?"SD write failed":"Sample saved";}
      else if(choice==5)show(PINS);
      else if(choice==6){sd_error=false;message="Status cleared";}
      else show(MENU);
      break;
    case LIBRARY:if(choice>=6)show(CARD);break;
  }
}

static void draw_extra(void)
{
  int r=portrait?(strip-64)/52:(strip-56)/66,y=portrait?64+r*52:56+r*66;
  const char *menu[]={"Inspect marker","Hunt marker","Pins / Watch","Journal","Learn 8 sweeps","MicroSD","Settings","FPV Recon","DJI Recon","Detectors"};
  const char *tools[]={"Zoom 2x","Zoom 5x","Zoom 10x","Ignore peak","Pin / unpin","Follow peak","Save sample","Survey"};
  const char *storage[]={logging?"Stop logging":"Log every 10s","Review CSV","Save pins","Load pins","Save sample","Favorites","Clear SD error","Menu"};
  const char *opts[]={"Points","Threshold","Region","Brightness","Clear ignores","Auto RBW / time","Advanced (stock)","Display / range","Jog step"};
  for(int k=0;k<(portrait?1:2);++k) {
    int i=portrait?r:r*2+k,x=k*240;
    char s[40],f[20];
    const char *t="";
    if(panel==MENU)t=menu[list_top+i];
    else if(panel==DETECTORS)t=det_name(list_top+i);
    else if(panel==NOTES)t=tools[i];
    else if(panel==DISPLAY){
      const char *items[]={"Hybrid","Full spectrum","Full waterfall",contrast==2?"Contrast: high":contrast==3?"Contrast: normal":"Contrast: low",
        s,"Lock controls","Previous range",portrait?"Use landscape":"Portrait: left up"};
      if(i==4)plot_printf(s,sizeof s,"Theme: %s",theme_names[theme]);
      t=items[i];
    } else if(panel==OPTIONS) {
      int j=list_top+i;
      t=opts[j];
      if(j==0){plot_printf(s,sizeof s,"Points: %d",sweep_points);t=s;}
      if(j==1){plot_printf(s,sizeof s,"Floor + %d dB",sensitivity);t=s;}
      if(j==2)t=regions[region];
      if(j==3 && brightness){plot_printf(s,sizeof s,"Light: %d/100",brightness==1?35:65);t=s;}
      if(j==8){plot_printf(s,sizeof s,"Jog step: %s",jog_labels[jog_step]);t=s;}
    } else if(panel==CARD)t=storage[i];
    else if(panel==PINS) {
      if(i<npins){mhz(f,pins[i]);plot_printf(s,sizeof s,"%d  %s MHz",i+1,f);t=s;}
      else t=i==6?"Adaptive watch":i==7?"Save / load":"Empty";
    } else if(panel==JOURNAL) {
      int j=list_top+i;
      if(j==SLOTS+1)t="Back to top";
      else if(j==SLOTS)t="Clear history";
      else if(j<journal_count){
        mhz(f,4ULL*journal_frequency[j]);plot_printf(s,sizeof s,"%s  %d dBm",f,journal_peak[j]);t=s;
      } else t="--";
    } else if(panel==LIBRARY)t=i<recent_count?recent[i]:i<6?"--":"Card menu";
    rect(x+1,y+1,portrait?318:238,portrait?50:64,i==choice?SELECTED:SURFACE);
    if(i==choice)rect(x+1,y+(portrait?48:62),portrait?318:238,3,FOCUS);
    label(x+16,y+(portrait?16:22),t,WHITE,1);
  }
}

static void draw_live(void)
{
  char s[40],f[20];
  bool detail=view==DETAIL;
  if(strip<32) {
    emblem(8,6,3);
    label(62,4,detail?"Signal":view==WATCH?"Watch":"Hunt",GREEN,1);
    mhz(f,getFrequency(cursor));label(153,4,f,WHITE,1);label(238,4,"MHz",DIM,1);
    if(!(sweep_mode&SWEEP_ENABLE))label(390,4,"HOLD",AMBER,1);
    else if(sd_error)label(370,4,"SD ERROR",AMBER,1);
    else if(view==WATCH){plot_printf(s,sizeof s,"Pin %d/%d",watch_index+1,npins);label(361,4,s,AMBER,1);}
    else label(380,4,allocation(getFrequency(cursor)),DIM,1);
    rect(0,28,480,1,GRID);
    return;
  }
  if(strip<120) {
    plot_printf(s,sizeof s,"%d",db[cursor]);
    label(10,34,s,GREEN,4);label(186,71,"dBm",DIM,1);
    plot_printf(s,sizeof s,"%d dB",db[cursor]-floor_db);
    label(297,43,s,WHITE,2);label(297,86,"vs floor",DIM,1);
    return;
  }
  if(strip<136) {
    int w=limit((db[cursor]+120)*4,0,460);
    rect(10,120,460,10,GRID);rect(10,120,w,10,GREEN);
    for(int i=0;i<46;++i)rect(10+i*10,120,2,10,0);
    return;
  }
  if(strip>=252){label(12,254,message?message:detail?"Rank history / last 24 sweeps":"Relative strength, not distance",message?AMBER:DIM,1);return;}
  if(detail) {
    int id=slot(cursor);
    if(id<0){label(14,166,"Marker has no ranked history",DIM,1);return;}
    const signal_t *sig=&book[id];
    plot_printf(s,sizeof s,"Peak %d dBm    Top 3: %u / %u",sig->peak,sig->hits,sig->scans);
    label(12,140,s,WHITE,1);
    uint32_t tr=sig->last;
    plot_printf(s,sizeof s,"Last ranked %02u:%02u:%02u   %s",tr>>16,(tr>>8)&255,tr&255,sig->age?"Recent":"Live");
    label(12,167,s,DIM,1);
    for(int i=0;i<SAMPLES;++i)rect(12+i*19,244-2*sig->bars[i],15,2*sig->bars[i],GREEN);
  } else {
    int d=hunt_level-hunt_base;
    plot_printf(s,sizeof s,"Peak %d dBm    Change %s%d dB",hunt_peak,d>0?"+":"",d);
    label(12,139,s,WHITE,1);
    for(int i=0;i<trail_len;++i)rect(470-(trail_len-i)*4,246-trail[i],3,trail[i],GREEN);
  }
}
