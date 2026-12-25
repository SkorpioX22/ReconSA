// FPV channel centers in MHz, in transmitter channel order (A runs downward).
// Each meter shows measured energy within +/- 10 MHz. Windows may overlap.
static const uint16_t channels[6][8]={
  {5658,5695,5732,5769,5806,5843,5880,5917},
  {5865,5845,5825,5805,5785,5765,5745,5725},
  {5733,5752,5771,5790,5809,5828,5847,5866},
  {5705,5685,5665,5645,5885,5905,5925,5945},
  {5740,5760,5780,5800,5820,5840,5860,5880},
  {5362,5399,5436,5473,5510,5547,5584,5621}
};
static const char bank_id[]="RABEFL";
static freq_t survey_a,survey_b;
static int survey_points;
static uint32_t survey_rbw;

static void fpv_enter(void)
{
  if(recon_stop_max()<6000000000ULL || START_MIN>5300000000ULL){
    message="5.3-6 GHz unavailable in RF mode";return;
  }
  survey_a=setting.frequency0;survey_b=setting.frequency1;
  survey_points=sweep_points;survey_rbw=setting.rbw_x10;
  set_sweep_points(450);
  tune(5300000000ULL,6000000000ULL);
  set_RBW(0);
  fpv=true;peak_hold=false;fpv_resume=-1;
  show(LIVE);
}

static int fpv_index(unsigned mhz_value)
{
  return (int)(((mhz_value-5300)*(count-1)+350)/700);
}

static void fpv_measure(bool reset)
{
  if(start_hz!=5300000000ULL || stop_hz!=6000000000ULL){
    fpv=false;full=true;return;
  }
  unsigned nearest=10000001;
  freq_t f=getFrequency(cursor);
  fpv_match=-1;
  for(int i=0;i<8;i++){
    unsigned center=channels[bank][i];
    freq_t hz=center*1000000ULL;
    unsigned delta=f>hz?f-hz:hz-f;
    if(delta<nearest && db[cursor]>=floor_db+sensitivity){
      fpv_match=i;nearest=delta;
    }
    int p=fpv_index(center);
    int lo=((center-5310)*(count-1)+699)/700;
    int hi=(center-5290)*(count-1)/700;
    for(int j=lo;j<=hi;j++)if(db[j]>db[p])p=j;
    channel_bin[i]=db[p]>=floor_db+sensitivity?p:fpv_index(center);
    meters[i]=db[p];
    if(reset || !peak_hold || meters[i]>held[i])held[i]=meters[i];
  }
  int l=cursor,r=cursor,threshold=floor_db+sensitivity;
  while(l>0 && db[l-1]>=threshold)--l;
  while(r<count-1 && db[r+1]>=threshold)++r;
  width_mhz=db[cursor]<threshold?0:limit(((r-l+1)*700+(count-1)/2)/(count-1),1,700);
}

static void fpv_touch(int x,int y)
{
  if(y>=280 && x>=360){
    set_sweep_points(survey_points);
    tune(survey_a,survey_b);set_RBW(survey_rbw);show(LIVE);return;
  }
  if(!count)return;
  bool reset=false;
  if(y>=280){
    if(x<120){bank=(bank+1)%6;reset=true;}
    else if(x<240){peak_hold=!peak_hold;reset=true;}
    else {fpv_resume=cursor;focus(getFrequency(cursor),HUNT);return;}
    full=true;
  } else if(y<200){
    locked=false;cursor=peaks[0]>=0?peaks[0]:strongest;
  } else {
    locked=true;cursor=channel_bin[x/60];
  }
  fpv_measure(reset);repaint=true;
}

static void fpv_strip(void)
{
  char text[40];
  if(strip>=280){
    const char *buttons[]={"Next band",peak_hold?"Clear hold":"Peak hold","Hunt","Back"};
    for(int i=0;i<4;i++){
      rect(120*i+1,282,118,38,nav==i?SELECTED:SURFACE);
      label(120*i+60-5*strlen(buttons[i]),291,buttons[i],WHITE,1);
    }
  } else if(strip<200){
    rect(0,172,480,26,SELECTED);
    plot_printf(text,sizeof text,"FPV RECON / %c",bank_id[bank]);
    label(6,175,text,GREEN,1);
    if(fpv_match>=0)plot_printf(text,sizeof text,"~%c%d %u MHz",bank_id[bank],fpv_match+1,channels[bank][fpv_match]);
    else plot_printf(text,sizeof text,"No match");
    label(156,175,text,WHITE,1);
    if(width_mhz){plot_printf(text,sizeof text,"~%dM",width_mhz);label(298,175,text,DIM,1);}
    label(395,175,locked?"Follow":"Auto",locked?AMBER:GREEN,1);
  } else for(int i=0;i<8;i++){
    int x=60*i,d=meters[i]-floor_db;
    pixel_t color=d<sensitivity?GREEN:d<sensitivity+20?AMBER:RF_ALARM;
    if(fpv_match==i)rect(x,200,59,79,SELECTED);
    plot_printf(text,sizeof text,"%c%d",bank_id[bank],i+1);
    label(x+20,200,text,color,1);
    plot_printf(text,sizeof text,"%u",channels[bank][i]);
    label(x+10,220,text,DIM,1);
    rect(x+5,242,50,14,GRID);
    int h=limit(d/3,1,14);
    rect(x+5,256-h,50,h,color);
    if(peak_hold)rect(x+5,256-limit((held[i]-floor_db)/3,1,14),50,1,WHITE);
    plot_printf(text,sizeof text,"%d",meters[i]);
    label(x+30-5*strlen(text),258,text,WHITE,1);
  }
}
