#include "n57/ui.h"
#include "n57/ipc.h"
#include "n57/storage.h"
#include "n57/control.h"
#include "cicfw/gfx.h"
#include "cicfw/lvgl.h"
#include <dlfcn.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
static volatile sig_atomic_t stopped;
static void stop(int s){(void)s;stopped=1;}
typedef struct {
 const CicFwGfxV1 *api;void *ctx;unsigned char *pixels;unsigned width,height;int error;
 int rect,shown,dirty,x1,y1,x2,y2; /* rect: provider has present_rect (CFW >= 0.8.3) */
 const char *report_frame;
} Frame;
static void flush(lv_disp_drv_t *drv,const lv_area_t *a,lv_color_t *c)
{
 Frame *f=drv->user_data;int y;unsigned row=(unsigned)(a->x2-a->x1+1),i;
 if(a->x1<0 || a->y1<0 || a->x2>=(int)f->width || a->y2>=(int)f->height)f->error=1;
 if(!f->error){
  for(y=a->y1;y<=a->y2;y++){
   unsigned char *d=f->pixels+((unsigned)y*f->width+(unsigned)a->x1)*4;
   memcpy(d,c+(y-a->y1)*row,row*4);
   for(i=0;i<row;i++)d[i*4+3]=0xff; /* overlay is opaque: never let alpha wash out */
  }
  if(!f->dirty){f->x1=a->x1;f->y1=a->y1;f->x2=a->x2;f->y2=a->y2;f->dirty=1;}
  else {if(a->x1<f->x1)f->x1=a->x1;if(a->y1<f->y1)f->y1=a->y1;if(a->x2>f->x2)f->x2=a->x2;if(a->y2>f->y2)f->y2=a->y2;}
  if(lv_disp_flush_is_last(drv)){
   int rc;
   /* Only the changed bounding box travels to the overlay once it is shown. */
   if(f->rect && f->shown)
    rc=f->api->present_rect(f->ctx,f->pixels+((unsigned)f->y1*f->width+(unsigned)f->x1)*4,f->width*4,
                            f->x1,f->y1,f->x2-f->x1+1,f->y2-f->y1+1);
   else rc=f->api->present(f->ctx,f->pixels,f->width*4);
   if(f->report_frame){
    const unsigned char *p=f->pixels;
    fprintf(stderr,"gfx comparison: %s pixel[0,0]=%02X%02X%02X alpha=%02X present=%d\n",
            f->report_frame,p[2],p[1],p[0],p[3],rc);
    f->report_frame=NULL;
   }
   if(rc)f->error=1;else f->shown=1;
   f->dirty=0;
  }
 }
 lv_disp_flush_ready(drv);
}
static void draw_reference(lv_disp_t *display,int width,int height)
{
 lv_obj_t *screen=lv_disp_get_scr_act(display);
 lv_obj_t *label=lv_label_create(screen),*bar=lv_bar_create(screen);
 lv_obj_set_style_bg_color(screen,lv_color_hex(0x101820),0);
 lv_obj_set_style_bg_opa(screen,LV_OPA_COVER,0);
 lv_label_set_text(label,"Prueba de fondo - referencia del instalador");
 lv_obj_set_style_text_color(label,lv_color_hex(0xe4e9ef),0);
 lv_obj_align(label,LV_ALIGN_TOP_MID,0,height/5);
 lv_obj_set_size(bar,width*3/4,height/16);
 lv_obj_align(bar,LV_ALIGN_TOP_MID,0,height/2);
 lv_obj_set_style_bg_color(bar,lv_color_hex(0x263542),LV_PART_MAIN);
 lv_obj_set_style_bg_opa(bar,LV_OPA_COVER,LV_PART_MAIN);
 lv_obj_set_style_bg_color(bar,lv_color_hex(0x21c6ac),LV_PART_INDICATOR);
 lv_obj_set_style_bg_opa(bar,LV_OPA_COVER,LV_PART_INDICATOR);
 lv_bar_set_value(bar,75,LV_ANIM_OFF);
}
static const CicFwGfxV1 *provider(const char *path,void **library)
{
 CicFwGfxQueryFn query;const CicFwGfxV1 *api;
 if(!path || path[0]!='/')return NULL;
 *library=dlopen(path,RTLD_NOW|RTLD_LOCAL);if(!*library)return NULL;
 query=(CicFwGfxQueryFn)dlsym(*library,CICFW_GFX_QUERY_SYMBOL);if(!query)return NULL;
 api=query();if(!api || api->abi_major!=CICFW_GFX_ABI_MAJOR || api->struct_size<CICFW_GFX_BASE_SIZE ||
               !api->open || !api->present || !api->close || !api->restore)return NULL;
 return api;
}
int main(int argc,char **argv)
{
 void *library=NULL;Frame frame;N57Model model;N57Ui ui;const CicFwGfxV1 *api;
 lv_disp_draw_buf_t buffer;lv_disp_drv_t driver;lv_disp_t *display=NULL;lv_color_t *draw=NULL;
 char ui_path[96],ctl[96],super[96],settings[448],packet[N57_WIRE_MAX];
 uint32_t last,now,paint,alive,reference_start=0,dtc_generation=0;N57Pending pending;
 unsigned long parent;char *end;int width=0,height=0,fd=-1,result=1,ui_ready=0,reference,reference_visible=0;
 memset(&frame,0,sizeof frame);
 if(strcmp(cicfw_lvgl_contract(),CICFW_LVGL_CONTRACT)){
  fprintf(stderr,"Actualizar CFW: LVGL incompatible con N57\n");return 78;
 }
 if(argc==2 && !strcmp(argv[1],"--check-lvgl"))return 0;
 if(argc!=6 || strlen(argv[1])>N57_SESSION_MAX || strlen(argv[2])>380 ||
   (strcmp(argv[4],"--demo") && strcmp(argv[4],"--real") && strcmp(argv[4],"--identify") &&
    strcmp(argv[4],"--gfx-reference") && strcmp(argv[4],"--ioc-check") && strcmp(argv[4],"--ioc-link") && strcmp(argv[4],"--moip-check")))return 64;
 reference=!strcmp(argv[4],"--gfx-reference");
 parent=strtoul(argv[5],&end,10);if(!*argv[5] || *end || !parent || parent>0x7fffffffUL)return 64;
 if((unsigned long)getppid()!=parent)return 1;
 fprintf(stderr,"renderer: %s session=%s\n",argv[4],argv[1]);
 memset(&pending,0,sizeof pending);
 signal(SIGTERM,stop);signal(SIGINT,stop);signal(SIGHUP,stop);signal(SIGPIPE,SIG_IGN);
 snprintf(ui_path,sizeof ui_path,"%s/ui",argv[1]);snprintf(ctl,sizeof ctl,"%s/ctl",argv[1]);
 snprintf(super,sizeof super,"%s/super",argv[1]);snprintf(settings,sizeof settings,"%s/settings.ini",argv[2]);
 fd=n57_ipc_open(ui_path);if(fd<0){perror("renderer: abrir IPC");goto finish;}
 api=provider(argv[3],&library);if(!api){fprintf(stderr,"CFW graphics SDK unavailable\n");goto finish;}
 if(api->open(&frame.ctx,&width,&height)){fprintf(stderr,"CFW overlay unavailable\n");goto finish;}
 fprintf(stderr,"renderer: overlay %dx%d\n",width,height);
 frame.api=api;
 frame.rect=!reference && api->struct_size>=CICFW_GFX_RECT_SIZE && api->present_rect;
 if(width<640 || height<400 || width>2048 || height>1024 || sizeof(lv_color_t)!=4)goto finish;
 frame.width=(unsigned)width;frame.height=(unsigned)height;
 frame.pixels=calloc((size_t)width*(unsigned)height,4);draw=malloc((size_t)width*32*sizeof *draw);
 if(!frame.pixels || !draw)goto finish;
 lv_init();lv_disp_draw_buf_init(&buffer,draw,NULL,(unsigned)width*32u);
 lv_disp_drv_init(&driver);driver.hor_res=width;driver.ver_res=height;
 driver.flush_cb=flush;driver.user_data=&frame;driver.draw_buf=&buffer;
 display=lv_disp_drv_register(&driver);if(!display)goto finish;
 if(reference){
  draw_reference(display,width,height);frame.report_frame="installer reference, full frame";
 }else{
  if(n57_ui_init(&ui,width,height))goto finish;
  ui_ready=1;frame.report_frame=argv[4];
 }
 n57_init(&model,reference || !strcmp(argv[4],"--demo"));n57_settings_load(settings,&model);
 model.ioc_check=!strcmp(argv[4],"--moip-check")?3:!strcmp(argv[4],"--ioc-link")?2:!strcmp(argv[4],"--ioc-check");
 if(model.ioc_check || !strcmp(argv[4],"--identify"))model.page=N57_DIAG_PAGE;
 last=paint=alive=n57_now();n57_ipc_send(fd,super,"N57/1 READY");result=0;
 while(!stopped && !frame.error && (unsigned long)getppid()==parent){
  int n;now=n57_now();
  if(!ui_ready && reference_visible && (uint32_t)(now-reference_start)>=6000u){
   if(n57_ui_init(&ui,width,height)){result=1;break;}
   ui_ready=1;frame.report_frame="N57 dashboard, full frame";
   n57_ui_update(&ui,&model,now);paint=now;
  }
  while((n=n57_ipc_recv(fd,packet,sizeof packet))>0){
   unsigned key,steps,pressed;int used=0;
   if(!strncmp(packet,"N57/1 S ",8) || !strncmp(packet,"N57/1 X ",8))n57_wire_read(&model,packet,(size_t)n);
   else if(sscanf(packet,"N57/1 K %u %u %u %n",&key,&steps,&pressed,&used)==3 && used && !packet[used]){
    if(!ui_ready || model.ioc_check)continue;
    int command=n57_key(&model,key,steps,pressed);
    if(command==N57_CMD_EXIT){n57_ipc_send(fd,super,"N57/1 EXIT");stopped=1;}
    else if(command==N57_CMD_DTC || command==N57_CMD_LOG || command==N57_CMD_EXPORT){
     unsigned op=command==N57_CMD_DTC?N57_OP_DTC:(command==N57_CMD_LOG?N57_OP_LOG:N57_OP_EXPORT);
     if(n57_command_begin(&pending,op,!model.logging))strcpy(model.status,"Operacion anterior pendiente de confirmar");
    }
    snprintf(packet,sizeof packet,"N57/1 PAGE %u",model.page);n57_ipc_send(fd,ctl,packet);
    if(n57_settings_save(settings,&model))strcpy(model.status,"No se pudieron guardar ajustes");
   }else if(!strncmp(packet,"N57/1 A ",8))n57_command_ack(&pending,packet);
   else if(!strncmp(packet,"N57/1 T ",8))snprintf(model.status,sizeof model.status,"%.95s",packet+8);
   else if(!strncmp(packet,"N57/1 I ",8))snprintf(model.identity,sizeof model.identity,"%.95s",packet+8);
   else if(!strncmp(packet,"N57/1 D ",8)){
    unsigned long gen;unsigned at,total;int used=0;
    if(sscanf(packet,"N57/1 D %lu %u %u %n",&gen,&at,&total,&used)==3 && used && gen<=0xffffffffUL &&
       gen>=dtc_generation && at<8 && total<=8){
     if(gen!=dtc_generation){memset(model.dtc,0,sizeof model.dtc);dtc_generation=(uint32_t)gen;}
     model.dtc_count=total;
     if(at<total)snprintf(model.dtc[at],64,"%.63s",packet+used);
    }
   }else if(sscanf(packet,"N57/1 LOGSTATE %u %u",&key,&steps)==2){model.logging=key!=0;model.log_error=steps!=0;}
  }
  n57_tick(&model,now);lv_tick_inc((uint32_t)(now-last));last=now;
  if(pending.id && (uint32_t)(now-pending.sent)>=250u){
   if(!n57_ipc_send(fd,ctl,pending.packet))pending.sent=now;
  }
  if(ui_ready && (uint32_t)(now-paint)>=100u){n57_ui_update(&ui,&model,now);paint=now;}
  lv_timer_handler();
  if(reference && !reference_visible && frame.shown){reference_start=n57_now();reference_visible=1;}
  if((uint32_t)(now-alive)>=300u){
   n57_ipc_send(fd,super,"N57/1 ALIVE");
   snprintf(packet,sizeof packet,"N57/1 PAGE %u",model.page);n57_ipc_send(fd,ctl,packet);alive=now;
  }
  n57_sleep(20);
 }
 if(frame.error)result=1;
finish:
 if(ui_ready)n57_ui_finish(&ui);
 if(display)lv_disp_remove(display);
 if(frame.api && frame.ctx && frame.api->close(frame.ctx))result=1;
 free(draw);free(frame.pixels);if(library)dlclose(library);
 fprintf(stderr,"renderer: exit %s result=%d shown=%d error=%d\n",argv[4],result,frame.shown,frame.error);
 n57_ipc_close(fd,ui_path);return result;
}
