#include "n57/ui.h"
#include <stdio.h>
#include <string.h>
#include "text.h"
/* The renderer owns one LVGL display on its UI thread. */
static unsigned spanish;
#ifdef N57_PRODUCTION
#define SOURCE_LABEL(model,live) (live)
#else
#define SOURCE_LABEL(model,live) ((model)->demo?"DEMO":(live))
#endif
#define BG 0x0b1017
#define PANEL 0x141d29
#define LINE 0x2a3645
#define TEXT 0xecf1f7
#define MUTED 0x8293a8
#define AMBER 0xffb347
static const char *pages[]={"Conduccion","Motor","DPF","Graficas","Diagnosis","Ajustes"};
static void boost_ticks(lv_event_t *event)
{
 lv_obj_draw_part_dsc_t *d=lv_event_get_draw_part_dsc(event);
 if(d && d->type==LV_METER_DRAW_PART_TICK && d->text){
  double value=(double)d->value/100.0;
  /* LVGL 8.3 meter owns a 16-byte local label buffer. */
  snprintf(d->text,16,"%.1f",value);
 }
}
static lv_obj_t *label(lv_obj_t *p,const char *s,int x,int y,int w,const lv_font_t *font,unsigned color)
{
 char text[192];lv_obj_t *o=lv_label_create(p);lv_label_set_text(o,display_text(s,spanish,text,sizeof text));lv_obj_set_pos(o,x,y);
 lv_obj_set_width(o,w);lv_label_set_long_mode(o,LV_LABEL_LONG_CLIP);
 lv_obj_set_style_text_font(o,font,0);lv_obj_set_style_text_color(o,lv_color_hex(color),0);return o;
}
static lv_obj_t *panel(lv_obj_t *p,int x,int y,int w,int h)
{
 lv_obj_t *o=lv_obj_create(p);lv_obj_remove_style_all(o);lv_obj_set_pos(o,x,y);lv_obj_set_size(o,w,h);
 lv_obj_set_style_bg_color(o,lv_color_hex(PANEL),0);lv_obj_set_style_bg_opa(o,LV_OPA_COVER,0);
 lv_obj_set_style_radius(o,10,0);lv_obj_clear_flag(o,LV_OBJ_FLAG_SCROLLABLE);return o;
}
static void card(N57Ui *u,unsigned id,int x,int y,int w,int h)
{
 lv_obj_t *p=panel(u->screen,x,y,w,h);
 label(p,n57_definition[id].name,14,9,w-28,&lv_font_montserrat_14,MUTED);
 u->values[id]=label(p,"--",14,h<90?29:(h>130?h/2-12:38),w-28,
                      h<90?&lv_font_montserrat_28:&lv_font_montserrat_40,TEXT);
 u->value_fonts[id]=h<90?&lv_font_montserrat_28:&lv_font_montserrat_40;
}
static void meter(N57Ui *u,unsigned index,unsigned signal,int x,int y,int size,int max)
{
 lv_meter_scale_t *scale;lv_obj_t *o=lv_meter_create(u->screen);u->gauge[index]=o;
 lv_obj_set_pos(o,x,y);lv_obj_set_size(o,size,size);
 lv_obj_set_style_bg_opa(o,LV_OPA_TRANSP,0);lv_obj_set_style_border_width(o,0,0);
 lv_obj_set_style_pad_all(o,10,0);lv_obj_set_style_text_color(o,lv_color_hex(MUTED),0);
 lv_obj_set_style_text_font(o,&lv_font_montserrat_14,0);
 scale=lv_meter_add_scale(o);lv_meter_set_scale_ticks(o,scale,31,2,7,lv_color_hex(LINE));
 lv_meter_set_scale_major_ticks(o,scale,5,2,12,lv_color_hex(MUTED),10);
 lv_meter_set_scale_range(o,scale,0,max,250,145);
 if(signal==N57_BOOST)lv_obj_add_event_cb(o,boost_ticks,LV_EVENT_DRAW_PART_BEGIN,NULL);
 {
  lv_meter_indicator_t *arc=lv_meter_add_arc(o,scale,4,lv_color_hex(AMBER),0);
  lv_meter_set_indicator_start_value(o,arc,0);lv_meter_set_indicator_end_value(o,arc,max);
 }
 u->needle[index]=lv_meter_add_needle_line(o,scale,3,lv_color_hex(TEXT),-18);
 u->values[signal]=label(u->screen,"--",x+10,y+size*3/5,size-20,&lv_font_montserrat_48,TEXT);
 u->value_fonts[signal]=&lv_font_montserrat_48;
 lv_obj_set_style_text_align(u->values[signal],LV_TEXT_ALIGN_CENTER,0);
 {lv_obj_t *l=label(u->screen,signal==N57_RPM?"RPM":"TURBO / BAR",x+10,y+size*3/5+49,size-20,&lv_font_montserrat_14,MUTED);
 lv_obj_set_style_text_align(l,LV_TEXT_ALIGN_CENTER,0);}
}
static void build(N57Ui *u,const N57Model *m)
{
 int w=u->width,h=u->height,top=86,bottom=h-61;unsigned i,tabs=0,tab=0;
 lv_obj_clean(u->screen);memset(u->values,0,sizeof u->values);memset(u->gauge,0,sizeof u->gauge);
 memset(u->value_fonts,0,sizeof u->value_fonts);
 memset(u->series,0,sizeof u->series);u->chart=NULL;u->detail=NULL;u->page=m->page;u->detail_id=m->detail;
 label(u->screen,"BMW CIC Live Monitor",24,19,250,&lv_font_montserrat_20,TEXT);
 label(u->screen,m->identity,288,24,w-450,&lv_font_montserrat_14,MUTED);
 {lv_obj_t *badge=label(u->screen,SOURCE_LABEL(m,"ECU"),w-145,18,120,&lv_font_montserrat_20,m->demo?AMBER:MUTED);
 lv_obj_set_style_text_align(badge,LV_TEXT_ALIGN_RIGHT,0);}
 for(i=0;i<N57_PAGES;i++)tabs+=n57_visible(m,i);
 for(i=0;i<N57_PAGES;i++)if(n57_visible(m,i)){
  int x=(int)tab++*w/(int)tabs;lv_obj_t *p=panel(u->screen,x+3,h-43,w/(int)tabs-6,39);
  lv_obj_set_style_bg_color(p,lv_color_hex(m->page==i?0x293342:BG),0);
  {lv_obj_t *t=label(p,pages[i],2,10,w/(int)tabs-10,&lv_font_montserrat_14,m->page==i?AMBER:MUTED);
   lv_obj_set_style_text_align(t,LV_TEXT_ALIGN_CENTER,0);}
 }
 u->status=label(u->screen,m->status,24,58,w-48,&lv_font_montserrat_14,MUTED);
 if(m->page==N57_DRIVE && (m->available&N57_DRIVE_MASK)==N57_DRIVE_MASK){
  int size=(h-142)*3/4;if(size>w*34/100)size=w*34/100;
  meter(u,0,N57_RPM,w*4/100,top,size,!strncmp(m->identity,"DME / ",6)?10000:6000);
  meter(u,1,N57_BOOST,w*38/100,top,size,300);
  card(u,N57_POWER,w*73/100,top,w*24/100,(bottom-top-14)/2);
  card(u,N57_TORQUE,w*73/100,top+(bottom-top)/2,w*24/100,(bottom-top-14)/2);
  card(u,N57_OIL,w*4/100,bottom-72,w*30/100,68);
  card(u,N57_COOLANT,w*38/100,bottom-72,w*30/100,68);
 }else if(m->page<=N57_DPF){
  static const unsigned drive[]={N57_RPM,N57_BOOST,N57_POWER,N57_TORQUE,N57_OIL,N57_COOLANT};
  static const unsigned engine[]={N57_MAP,N57_BOOST_TARGET,N57_RAIL,N57_RAIL_TARGET,N57_IAT,N57_MAF,N57_INJECTION,N57_PEDAL,N57_CORR1,N57_CORR2,N57_CORR3,N57_CORR4,N57_CORR5,N57_CORR6};
  static const unsigned dpf[]={N57_REGEN,N57_SOOT,N57_ASH,N57_DPF_DIFF,N57_EGT,N57_EGT_DPF,N57_REGEN_DISTANCE};
  const unsigned *list=m->page==N57_DRIVE?drive:m->page==N57_ENGINE?engine:dpf;
  unsigned ids[14],count=0,n=m->page==N57_DRIVE?6u:m->page==N57_ENGINE?14u:7u;
  for(i=0;i<n;i++)if(m->available>>list[i]&1u)ids[count++]=list[i];
  if(!count)return;
  {
   unsigned cols=count<=6?3u:(w>=1100?5u:4u),rows=(count+cols-1)/cols;
   int ch=(bottom-top)/(int)rows;
   for(i=0;i<count;i++){
    unsigned left=count-(i/cols)*cols;
    int cw=(w-48)/(int)(left<cols?left:cols);
    card(u,ids[i],24+(int)(i%cols)*cw,top+(int)(i/cols)*ch,cw-8,ch-8);
   }
  }
 }else if(m->page==N57_CHARTS){
  static const unsigned colors[]={AMBER,0x6bbaff,0x6ed6b6};
  u->chart=lv_chart_create(u->screen);lv_obj_set_pos(u->chart,26,top+45);lv_obj_set_size(u->chart,w-52,bottom-top-55);
  lv_obj_set_style_bg_color(u->chart,lv_color_hex(PANEL),0);lv_obj_set_style_border_width(u->chart,0,0);
  /* Explicit styles: this app does not load LVGL's default theme. */
  lv_obj_set_style_bg_opa(u->chart,LV_OPA_COVER,LV_PART_MAIN);
  lv_obj_set_style_line_width(u->chart,1,LV_PART_MAIN);
  lv_obj_set_style_line_opa(u->chart,LV_OPA_COVER,LV_PART_MAIN);
  lv_obj_set_style_line_width(u->chart,2,LV_PART_ITEMS);
  lv_obj_set_style_line_opa(u->chart,LV_OPA_COVER,LV_PART_ITEMS);
  lv_obj_set_style_line_color(u->chart,lv_color_hex(LINE),LV_PART_MAIN);
  lv_obj_set_style_size(u->chart,0,LV_PART_INDICATOR);
  lv_chart_set_point_count(u->chart,N57_HISTORY);lv_chart_set_range(u->chart,LV_CHART_AXIS_PRIMARY_Y,0,1000);
  lv_chart_set_div_line_count(u->chart,5,6);
  for(i=0;i<3;i++){
   if((i && m->favorites[i]==m->favorites[0]) || (i==2 && m->favorites[i]==m->favorites[1]))continue;
   label(u->screen,n57_definition[m->favorites[i]].name,26+(int)i*(w-52)/3,top,(w-52)/3,&lv_font_montserrat_14,colors[i]);
   u->series[i]=lv_chart_add_series(u->chart,lv_color_hex(colors[i]),LV_CHART_AXIS_PRIMARY_Y);
  }
  label(u->screen,"Escala normalizada 0-100%  /  ventana de 5 minutos",26,top+23,w-52,&lv_font_montserrat_14,MUTED);
 }else if(m->page==N57_DIAG_PAGE){
  lv_obj_t *p=panel(u->screen,24,top,w-48,bottom-top-8);
  label(p,"CENTRALITA MOTOR",18,15,w-84,&lv_font_montserrat_14,AMBER);
  label(p,m->identity,18,43,w-84,&lv_font_montserrat_20,TEXT);
  if(m->live_only){
   if(m->available){
    unsigned count=0;
    for(i=0;i<N57_BOOST;i++)if(m->available & N57_BIT(i))count++;
    {char summary[96];
     snprintf(summary,sizeof summary,spanish?"Datos en vivo   /   %u indicadores":"Live data   /   %u signals",count);
     label(p,summary,18,102,w-84,&lv_font_montserrat_20,AMBER);}
   }
   label(p,spanish?"Izq/der: cambiar de pagina":"Left/right: change page",18,152,w-84,&lv_font_montserrat_14,MUTED);
   return;
  }
  {
   unsigned at=m->opened_fault?m->scroll:m->fault_index;
   unsigned total=m->opened_fault?m->freeze_count:m->dtc_count+1;
   unsigned start=at>7?at-7:0;
   char hint[96];
   snprintf(hint,sizeof hint,"%s   %u/%u",m->opened_fault?"Girar: condiciones   Pulsar: volver":"Girar: seleccionar   Pulsar: abrir   Izq/der: pagina",total?at+1:0,total);
   label(p,hint,18,81,w-84,&lv_font_montserrat_14,MUTED);
   if(!total)label(p,"Leyendo detalle...",18,108,w-84,&lv_font_montserrat_20,MUTED);
   for(i=start;i<total && i<start+8;i++){
    const char *row=m->opened_fault?m->freeze[i]:(i?m->dtc[i-1]:"Leer averias");
    label(p,row,18,108+(int)(i-start)*25,w-84,&lv_font_montserrat_20,i==at?AMBER:TEXT);
   }
  }
 }else {
  const char *items[8];char limits[3][96];items[0]=m->units_cv?"Potencia: CV":"Potencia: kW";
  items[7]=m->secondary?(spanish?"Centralita secundaria (13)":"Secondary ECU (13)"):(spanish?"Centralita principal (12)":"Primary ECU (12)");
  items[1]=m->logging?"Registro CSV: activado":"Registro CSV: desactivado";
  items[2]="Exportar registros a USB";items[3]="Reiniciar maximos de sesion";
  for(i=0;i<3;i++){
   static const char *names[]={"Aviso personal refrigerante","Aviso personal aceite","Aviso personal turbo"};
   if(m->limits[i]>0)snprintf(limits[i],sizeof limits[i],"%s: %.1f %s",names[i],m->limits[i],i==2?"bar":"C");
   else snprintf(limits[i],sizeof limits[i],"%s: desactivado",names[i]);
   items[4+i]=limits[i];
  }
  tab=0;
  for(i=0;i<8;i++)if(n57_setting_visible(m,i)){
   lv_obj_t *p=panel(u->screen,24,top+(int)tab++*41,w-48,38);
   lv_obj_set_style_bg_color(p,lv_color_hex(m->selected==i?0x293342:PANEL),0);
   label(p,items[i],18,9,w-84,&lv_font_montserrat_20,m->selected==i?AMBER:TEXT);
  }
 }
 if(m->detail){
  lv_obj_t *p=panel(u->screen,24,top,w-48,bottom-top-8);u->detail=p;
  char meta[128];
  label(p,n57_definition[m->selected].name,20,20,w-88,&lv_font_montserrat_28,AMBER);
  u->values[m->selected]=label(p,"--",20,78,w-88,&lv_font_montserrat_48,TEXT);
  u->value_fonts[m->selected]=&lv_font_montserrat_48;
  if(m->peak_valid[m->selected])snprintf(meta,sizeof meta,"Maximo de sesion: %.2f %s",m->peaks[m->selected]*
   (m->selected==N57_POWER && m->units_cv?1.3596216173:1.0),n57_display_unit(m,m->selected));
  else strcpy(meta,"Sin maximo registrado");
  label(p,meta,20,144,w-88,&lv_font_montserrat_20,MUTED);
  snprintf(meta,sizeof meta,"Origen: %s  /  favorito %u de 3",SOURCE_LABEL(m,m->sample[m->selected].source==N57_CIC?"CIC":"Diagnosis"),m->favorite_slot+1);
  label(p,meta,20,182,w-88,&lv_font_montserrat_14,MUTED);
  label(p,"Arriba/abajo: indicador   Der: asignar favorito   Izq: cambiar hueco",20,bottom-top-67,w-88,&lv_font_montserrat_14,MUTED);
 }
}
/* FNV-1a over everything build() draws that is not refreshed in place. */
static unsigned long mix(unsigned long h,const void *p,size_t n)
{const unsigned char *b=p;while(n--){h^=*b++;h*=16777619UL;h&=0xffffffffUL;}return h;}
static unsigned long build_key(const N57Model *m)
{
 unsigned long h=2166136261UL;unsigned i;
 h=mix(h,&m->live_only,sizeof m->live_only);
 h=mix(h,&m->secondary,sizeof m->secondary);
 h=mix(h,&m->available,sizeof m->available);
 h=mix(h,&m->spanish,sizeof m->spanish);
 h=mix(h,&m->page,sizeof m->page);h=mix(h,&m->detail,sizeof m->detail);
 h=mix(h,&m->selected,sizeof m->selected);h=mix(h,&m->demo,sizeof m->demo);
 h=mix(h,m->favorites,sizeof m->favorites);h=mix(h,&m->favorite_slot,sizeof m->favorite_slot);
 h=mix(h,&m->units_cv,sizeof m->units_cv);h=mix(h,&m->logging,sizeof m->logging);
 h=mix(h,m->limits,sizeof m->limits);h=mix(h,m->identity,strlen(m->identity));
 h=mix(h,&m->fault_index,sizeof m->fault_index);
 h=mix(h,&m->scroll,sizeof m->scroll);
 h=mix(h,&m->opened_fault,sizeof m->opened_fault);
 h=mix(h,&m->freeze_count,sizeof m->freeze_count);
 for(i=0;i<m->freeze_count;i++)h=mix(h,m->freeze[i],strlen(m->freeze[i]));
 h=mix(h,&m->dtc_count,sizeof m->dtc_count);
 for(i=0;i<m->dtc_count;i++)h=mix(h,m->dtc[i],strlen(m->dtc[i]));
 if(m->detail && m->selected<N57_SIGNALS){
  h=mix(h,&m->peak_valid[m->selected],sizeof(unsigned));h=mix(h,&m->peaks[m->selected],sizeof(double));
  h=mix(h,&m->sample[m->selected].source,sizeof(unsigned));
 }
 return h;
}
static void set_text(lv_obj_t *o,const char *s){char text[192];s=display_text(s,spanish,text,sizeof text);if(strcmp(lv_label_get_text(o),s))lv_label_set_text(o,s);}
static void set_color(lv_obj_t *o,unsigned rgb)
{lv_color_t c=lv_color_hex(rgb);if(lv_obj_get_style_text_color(o,0).full!=c.full)lv_obj_set_style_text_color(o,c,0);}
int n57_ui_init(N57Ui *u,int w,int h)
{
 memset(u,0,sizeof *u);if(w<640 || h<400 || w>2048 || h>1024)return -1;
 u->width=w;u->height=h;u->page=999;u->detail_id=999;
 u->screen=lv_obj_create(NULL);lv_obj_set_style_bg_color(u->screen,lv_color_hex(BG),0);
 lv_obj_set_style_bg_opa(u->screen,LV_OPA_COVER,0);lv_obj_clear_flag(u->screen,LV_OBJ_FLAG_SCROLLABLE);
 lv_scr_load(u->screen);return 0;
}
void n57_ui_update(N57Ui *u,const N57Model *m,uint32_t now)
{
 unsigned i;char b[128];
 spanish=m->spanish;
 /* Settings, diagnosis and detail contain selection/identity text: rebuild on update. */
 {
  /* Rebuilding repaints the whole 1280x480 overlay: only when its content changed. */
  unsigned long key=build_key(m);
  if(u->page!=m->page || u->detail_id!=m->detail || u->key!=key){
   build(u,m);u->key=key;u->chart_key=0;u->needle_value[0]=u->needle_value[1]=-1;
   /* Resolve newly built geometry before fitting text or updating chart points. */
   lv_obj_update_layout(u->screen);
  }
 }
 {
  unsigned alert=n57_alert(m,now);
  set_text(u->status,alert?(alert&1u?"AVISO PERSONAL / refrigerante":(alert&2u?"AVISO PERSONAL / aceite":"AVISO PERSONAL / turbo")):m->status);
  set_color(u->status,alert?0xff6464:MUTED);
 }
 for(i=0;i<N57_SIGNALS;i++)if(u->values[i]){
  if(n57_valid(m,i,now)){
   double value=n57_display_value(m,i);
   if(u->gauge[0] && (i==N57_RPM || i==N57_BOOST))
    snprintf(b,sizeof b,i==N57_RPM?"%.0f":"%.2f",value);
   else if(i==N57_REGEN)snprintf(b,sizeof b,"%s",value>=0.5?(spanish?"Activa":"Active"):(spanish?"Inactiva":"Inactive"));
   else snprintf(b,sizeof b,(i==N57_BOOST || i==N57_CORR1 || (i>=N57_CORR2 && i<=N57_CORR6))?"%.2f %s":"%.0f %s",value,!spanish && i==N57_POWER && m->units_cv?"PS":!spanish && !strcmp(n57_display_unit(m,i),"mg/ciclo")?"mg/cycle":n57_display_unit(m,i));
   set_color(u->values[i],i==N57_POWER?AMBER:TEXT);
  }else {strcpy(b,"--");set_color(u->values[i],MUTED);}
  if(!strcmp(lv_label_get_text(u->values[i]),b))continue; /* unchanged: no repaint, no refit */
  lv_label_set_text(u->values[i],b);
  {
   const lv_font_t *font=u->value_fonts[i];lv_point_t size;unsigned f;
   static const lv_font_t *const smaller[]={&lv_font_montserrat_40,&lv_font_montserrat_28,&lv_font_montserrat_20,&lv_font_montserrat_14};
   for(f=0;;f++){
    lv_txt_get_size(&size,b,font,0,0,LV_COORD_MAX,LV_TEXT_FLAG_NONE);
    if(size.x<=lv_obj_get_width(u->values[i]) || f==4)break;
    if(smaller[f]->line_height<font->line_height)font=smaller[f];
   }
   if(lv_obj_get_style_text_font(u->values[i],0)!=font)lv_obj_set_style_text_font(u->values[i],font,0);
  }
 }
 if(u->gauge[0]){
  unsigned g;
  for(g=0;g<2;g++){
   unsigned id=g?N57_BOOST:N57_RPM;int valid=n57_valid(m,id,now);
   int value=valid?(g?(int)(m->sample[id].value*100):(int)m->sample[id].value):0;
   lv_opa_t opa=valid?LV_OPA_COVER:LV_OPA_TRANSP;
   /* encode visibility in the cache so hiding a needle also repaints */
   int cached=valid?value:-2;
   if(u->needle_value[g]==cached)continue;
   u->needle_value[g]=cached;u->needle[g]->opa=opa;
   lv_meter_set_indicator_value(u->gauge[g],u->needle[g],value);
   lv_obj_invalidate(u->gauge[g]);
  }
 }
 if(u->chart){
  unsigned long ck=mix(mix(2166136261UL,&m->history_stamp,sizeof m->history_stamp),&m->history_count,sizeof m->history_count);
  ck=mix(ck,m->favorites,sizeof m->favorites);
  if(ck==u->chart_key)return;
  u->chart_key=ck;
 }
 if(u->chart){
  unsigned series,j;
  for(series=0;series<3;series++){
   const N57Definition *def=&n57_definition[m->favorites[series]];
   lv_coord_t *points;
   if(!u->series[series])continue;
   points=lv_chart_get_y_array(u->chart,u->series[series]);
   for(j=0;j<N57_HISTORY;j++){
    if(j<N57_HISTORY-m->history_count)points[j]=LV_CHART_POINT_NONE;
    else {
     unsigned index=(m->history_head+N57_HISTORY-m->history_count+j-(N57_HISTORY-m->history_count))%N57_HISTORY;
     const N57Point *p=&m->history[index];
     points[j]=(p->valid&(1u<<series))?(lv_coord_t)((p->value[series]-def->min)*1000.0/(def->max-def->min)):LV_CHART_POINT_NONE;
    }
   }
  }
  lv_chart_refresh(u->chart);
 }
}
void n57_ui_finish(N57Ui *u)
{
 if(u->screen){
  if(lv_scr_act()==u->screen)lv_scr_load(lv_obj_create(NULL));
  lv_obj_del(u->screen);u->screen=NULL;
 }
}
