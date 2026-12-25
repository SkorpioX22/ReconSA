// Touch is calibrated in the LCD's landscape coordinates. Convert portrait
// hit zones to the same actions used by the wheel and landscape renderer.
void recon_map_touch(int *tx,int *ty)
{
  if(!portrait)return;
  int x=config.flip?*ty:319-*ty,y=config.flip?479-*tx:*tx;
  if((unsigned)x>=320 || (unsigned)y>=480){*tx=*ty=-1;return;}
  *tx=x*3/2;
  if(panel==EDIT){
    *ty=y<112?0:88+(y-112)/92*58;return;
  }
  if(panel){
    if(y<64){*tx=x>=240?400:x>=144?270:0;*ty=20;return;}
    int i=(y-64)/52;
    *tx=panel==TUNE?120:(i%2)*240+120;
    *ty=56+(i/2)*66;
    return;
  }
  if(y>=428){*ty=300;return;}
  if(detector!=DET_NONE){*ty=100;return;}
  if(y<64){*ty=12;return;}
  if(y<296 || (!fpv && display>=3)){
    *tx=LEFT+limit(x-LEFT,0,280)*(RIGHT-LEFT)/280;
    *ty=90;return;
  }
  if(y<332){
    *tx=x<106?50:x<212?210:400;*ty=184;return;
  }
  *ty=196+28*((y-332)/32);
  if(!fpv && waterfall)*tx=LEFT+limit(x-LEFT,0,280)*(RIGHT-LEFT)/280;
}

static void portrait_panel(void)
{
  char s[40];
  if(panel==EDIT){
    if(strip<112){
      label(10,6,fields[field],GREEN,1);label(104,6,"/ MHz",DIM,1);
      label(10,36,entry,WHITE,2);label(10+20*digits,36,"_",GREEN,2);
      label(4,84,message?message:"Enter MHz, then Apply",message?AMBER:DIM,1);
      return;
    }
    int r=(strip-112)/92;
    for(int k=0;k<4;k++){
      int i=r*4+k,x=k*80,y=112+r*92;
      rect(x+1,y+1,78,90,choice==i?SELECTED:SURFACE);
      label(x+40-5*strlen(keys[i]),y+36,keys[i],choice==i||i==15?GREEN:WHITE,1);
    }
    return;
  }
  if(strip<64){
    static const char *const titles[]={"","ReconSA v1.0","Bands / MHz","Tune / MHz","","Settings","Signal tools","Favorites","Journal","History","MicroSD","Display","Detectors"};
    label(8,10,titles[panel],WHITE,1);
    if(list_size()){
      rect(144,0,94,34,SURFACE);
      plot_printf(s,sizeof s,"%d-%d %s",list_top+1,list_top+8,list_top+8==list_size()?"Top":">");
      label(151,7,s,GREEN,1);
    }
    rect(240,0,80,34,choice==(panel==TUNE?4:8)?SELECTED:SURFACE);
    label(260,7,"Back",GREEN,1);
    const char *hint=list_size()?list_hint():
      panel==CARD && sd_error?"SD error - logging stopped":"Press to select / Hold to exit";
    label(4,39,message?message:hint,message||sd_error?AMBER:DIM,1);
    return;
  }
  if(panel==TUNE){
    int i=(strip-64)/104,y=64+i*104;
    rect(1,y+1,318,102,i==choice?SELECTED:SURFACE);
    label(14,y+12,fields[i],DIM,1);mhz(s,get_sweep_frequency(i));
    label(14,y+42,s,WHITE,2);label(256,y+54,"Edit",GREEN,1);
  } else if(panel==BANDS){
    int i=(strip-64)/52,y=64+i*52;
    rect(1,y+1,318,50,i==choice?SELECTED:SURFACE);
    if(list_top+i>=30){label(12,y+15,list_top+i==30?"Change region":"Back to top",GREEN,1);return;}
    const recon_band_t *b=band(i);
    label(12,y+4,b->name,i==choice?GREEN:WHITE,1);
    plot_printf(s,sizeof s,"%u.%03u - %u.%03u MHz",b->low/1000,b->low%1000,b->high/1000,b->high%1000);
    label(12,y+26,s,(freq_t)b->high*1000>recon_stop_max()?AMBER:DIM,1);
  } else draw_extra();
}

static void portrait_footer(void)
{
  if(screen_lock){label(12,444,"Locked   Hold wheel to unlock",AMBER,1);return;}
  const char *items[]={"Bands","Tune",display==0?"Trace":display==1?"Water":"Hybrid","Menu"};
  if(fpv){items[0]="Band";items[1]=peak_hold?"Clear":"Peak";items[2]="Hunt";items[3]="Back";}
  else if(view==DETAIL){items[0]="Hunt";items[1]="Pin";items[2]="Tools";items[3]="Back";}
  else if(view!=SURVEY){items[0]="Reset";items[1]=view==WATCH?"Next":"Pin";items[2]=sweep_mode&SWEEP_ENABLE?"Hold":"Resume";items[3]="Return";}
  for(int i=0;i<4;i++){
    rect(i*80+1,430,78,50,nav==i?SELECTED:SURFACE);
    if(nav==i)rect(i*80,430,80,3,FOCUS);
    label(i*80+40-5*strlen(items[i]),445,items[i],WHITE,1);
  }
}

static void portrait_detail(void)
{
  char s[40];
  plot_printf(s,sizeof s,"%d",db[cursor]);label(14,78,s,GREEN,5);label(236,134,"dBm",WHITE,2);
  plot_printf(s,sizeof s,"%d dB vs floor",db[cursor]-floor_db);label(14,184,s,DIM,1);
  rect(10,212,300,12,GRID);rect(10,212,limit((db[cursor]+120)*5/2,0,300),12,GREEN);
  if(view==DETAIL){
    int id=slot(cursor);
    if(id<0)label(10,252,"No ranked history",DIM,1);
    else {
      signal_t *p=&book[id];
      plot_printf(s,sizeof s,"Peak %d dBm",p->peak);label(10,234,s,WHITE,1);
      plot_printf(s,sizeof s,"Top 3: %u / %u",p->hits,p->scans);label(10,260,s,DIM,1);
      plot_printf(s,sizeof s,"Last ranked %02u:%02u:%02u",p->last>>16,(p->last>>8)&255,p->last&255);
      label(10,286,s,DIM,1);
      for(int i=0;i<SAMPLES;i++)rect(16+i*12,390-3*p->bars[i],9,3*p->bars[i],GREEN);
    }
  } else {
    plot_printf(s,sizeof s,"Peak %d dBm   Change %d dB",hunt_peak,hunt_level-hunt_base);
    label(10,245,s,WHITE,1);
    if(view==WATCH){plot_printf(s,sizeof s,"Pin %d / %d",watch_index+1,npins);label(10,273,s,DIM,1);}
    for(int i=0;i<trail_len;i++)rect(276-2*(trail_len-i),396-trail[i],2,trail[i],GREEN);
  }
  if(message)label(8,400,message,AMBER,1);
}

static void portrait_channels(void)
{
  char s[36];
  if(strip<332){
    rect(0,296,320,34,nav==5?SELECTED:SURFACE);
    if(fpv_match>=0)plot_printf(s,sizeof s,"~%c%d %u MHz  ~%dM",bank_id[bank],fpv_match+1,channels[bank][fpv_match],width_mhz);
    else plot_printf(s,sizeof s,"Band %c / No match",bank_id[bank]);
    label(8,303,s,WHITE,1);label(246,303,locked?"Follow":"Auto",GREEN,1);return;
  }
  for(int i=0;i<8;i++){
    int x=i*40,d=meters[i]-floor_db,h=limit(d,1,40);
    pixel_t color=d<sensitivity?GREEN:d<sensitivity+20?AMBER:RF_ALARM;
    if(i==fpv_match || nav==i+6)rect(x,332,39,94,SELECTED);
    if(nav==i+6)rect(x,332,40,3,FOCUS);
    plot_printf(s,sizeof s,"%c%d",bank_id[bank],i+1);label(x+10,338,s,color,1);
    rect(x+5,360,30,40,GRID);rect(x+5,400-h,30,h,color);
    if(peak_hold)rect(x+5,400-limit(held[i]-floor_db,1,40),30,1,WHITE);
    plot_printf(s,sizeof s,"%d",meters[i]);label(x+20-5*(int)strlen(s),404,s,WHITE,1);
  }
}

static void portrait_strip(void)
{
  char s[40];
  if(panel){portrait_panel();return;}
  if(detector!=DET_NONE){det_strip();return;}
  if(strip>=428){portrait_footer();return;}
  if(strip<64){
    emblem(6,8,2);
    label(40,4,fpv?"FPV RECON":view==DETAIL?"SIGNAL":view==WATCH?"WATCH":view==HUNT?"HUNT":"SURVEY",GREEN,1);
    if(nav==4)rect(140,0,108,26,SELECTED);
    const char *status=NULL;
    if(nav==4)status=sweep_mode&SWEEP_ENABLE?"Pause":"Resume";
    else if(nav>=0)status="Select";
    else if(!(sweep_mode&SWEEP_ENABLE))status="HOLD";
    else if(sd_error)status="SD ERROR";
    else if(count && db[strongest]-get_attenuation()+setting.external_gain>(setting.extra_lna?-33:-10))status="HIGH RF";
    else if(learn)status="Learning";
    else if(logging)status="SD LOG";
    if(status)label(148,4,status,AMBER,1);
    else if(cycle_ms){plot_printf(s,sizeof s,"%ums",cycle_ms);label(148,4,s,DIM,1);}
    if(mv){plot_printf(s,sizeof s,"%d.%02dV",mv/1000,mv%1000/10);label(260,4,s,mv<3500?AMBER:DIM,1);}
    if(count){
      mhz(s,getFrequency(cursor));label(6,26,s,WHITE,2);label(171,38,"MHz",DIM,1);
      plot_printf(s,sizeof s,"%d dBm",db[cursor]);label(226,38,s,GREEN,1);
    }
    return;
  }
  if(!count){label(70,204,"Waiting for sweep",DIM,1);return;}
  if(view!=SURVEY){portrait_detail();return;}
  int mode=fpv?0:display;
  int axis=mode>=3?398:274;
  if(strip<axis){
    if(mode==4 || (!mode && strip>=190)){
      int r=mode==4?(strip-64)*LINES/334:(strip-190)/2;
      waterfall_line(r);
      if(strip%10==0)rect(xpos(cursor),strip,1,2,AMBER);
    } else {
      for(int i=0;i<=8;i++)rect(LEFT+35*i,68,1,axis-68,GRID);
      for(int i=0;i<120;i+=30){
        int y=ypos(ceiling-i);rect(LEFT,y,281,1,GRID);
        if(strip>=y-4 && strip<y+16){plot_printf(s,sizeof s,"%d",ceiling-i);label(0,y-4,s,DIM,1);}
      }
      if(baseline)curve(reference,DIM);
      curve(db,GREEN);
      int x=xpos(cursor);
      if(strip%8==0)rect(x,68,1,axis-68,AMBER);
      for(int j=0;j<5;j++)rect(x-4+j,68+j,9-2*j,1,AMBER);
    }
    return;
  }
  if(mode>=3 || strip<296){
    mhz(s,start_hz);label(4,axis+1,s,DIM,1);
    plot_printf(s,sizeof s,"Floor %d",floor_db);label(108,axis+1,s,DIM,1);
    mhz(s,stop_hz);label(316-10*strlen(s),axis+1,s,DIM,1);return;
  }
  if(fpv){portrait_channels();return;}
  if(strip<332){
    const char *bar[]={locked||nav==5?"Follow":"Peaks","Inspect",baseline?"Clear ref":learn?"Cancel":"Set ref"};
    for(int i=0;i<3;i++){
      rect(106*i,296,105,34,nav==5+i?SELECTED:SURFACE);
      label(i*106+53-5*strlen(bar[i]),303,bar[i],GREEN,1);
    }
  } else if(waterfall)waterfall_line((strip-332)*LINES/96);
  else {
    int j=(strip-332)/32,id=rows[j],y=332+32*j;
    if(nav==8+j)rect(0,y,320,31,SELECTED);
    if(id<0 || book[id].index<first){if(!j)label(8,338,"No peaks above threshold",DIM,1);return;}
    signal_t *p=&book[id];
    mhz(s,p->hz);label(6,y+6,s,p->index==cursor?GREEN:WHITE,1);
    plot_printf(s,sizeof s,"%d",p->level);label(102,y+6,s,WHITE,1);
    for(int k=0;k<SAMPLES;k++)rect(155+3*k,y+27-p->bars[k],2,p->bars[k],GREEN);
    if(baseline){plot_printf(s,sizeof s,"%d dB",db[p->index]-reference[p->index]);label(236,y+6,s,AMBER,1);}
    else label(236,y+6,p->age?"Recent":allocation(p->hz),DIM,1);
  }
}
