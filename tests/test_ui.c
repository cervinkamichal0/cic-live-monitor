#include "n57/ui.h"
#include "cicfw/lvgl.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static unsigned char *pixels;static unsigned width,height,presents;
static void flush(lv_disp_drv_t *d,const lv_area_t *a,lv_color_t *c){
 int y;unsigned row=(unsigned)(a->x2-a->x1+1);
 assert(a->x1>=0 && a->y1>=0 && a->x2<(int)width && a->y2<(int)height);
 for(y=a->y1;y<=a->y2;y++)memcpy(pixels+((unsigned)y*width+(unsigned)a->x1)*4,
   c+(y-a->y1)*row,row*4);
 ++presents;lv_disp_flush_ready(d);
}
static int has_text(lv_obj_t *o,const char *wanted){
 unsigned i;if(lv_obj_check_type(o,&lv_label_class) && !strcmp(lv_label_get_text(o),wanted))return 1;
 for(i=0;i<lv_obj_get_child_cnt(o);i++)if(has_text(lv_obj_get_child(o,(int)i),wanted))return 1;
 return 0;
}
static void image(const char *path){
 FILE *f=fopen(path,"wb");unsigned i;assert(f);fprintf(f,"P6\n%u %u\n255\n",width,height);
 for(i=0;i<width*height;i++){unsigned char rgb[3]={pixels[i*4+2],pixels[i*4+1],pixels[i*4]};assert(fwrite(rgb,1,3,f)==3);}
 assert(!fclose(f));
}
int main(int argc,char **argv){
 lv_disp_draw_buf_t buffer;lv_disp_drv_t drv;lv_disp_t *display;lv_color_t *draw;
 N57Ui ui;N57Model m;unsigned i,page;char name[128];
 static const char *names[]={"drive","engine","dpf","charts","diagnosis","settings"};
 assert(!strcmp(cicfw_lvgl_contract(),CICFW_LVGL_CONTRACT));
 width=argc>1?(unsigned)atoi(argv[1]):1280;height=480;
 pixels=calloc(width*height,4);draw=malloc(width*32*sizeof *draw);assert(pixels && draw);
 lv_init();lv_disp_draw_buf_init(&buffer,draw,NULL,width*32);
 lv_disp_drv_init(&drv);drv.hor_res=(lv_coord_t)width;drv.ver_res=(lv_coord_t)height;
 drv.flush_cb=flush;drv.draw_buf=&buffer;display=lv_disp_drv_register(&drv);assert(display);
 assert(n57_ui_init(&ui,(int)width,(int)height)==0);
 n57_init(&m,1);for(i=0;i<150;i++){n57_demo(&m,i*1000u);n57_tick(&m,i*1000u);}
 for(page=0;page<N57_PAGES;page++){
  m.page=page;n57_ui_update(&ui,&m,149000);lv_refr_now(display);
  assert(has_text(ui.screen,"DEMO"));assert(presents);
  if(page==N57_DRIVE)assert(lv_obj_get_style_text_font(ui.values[N57_RPM],0)==&lv_font_montserrat_48);
  if(page==N57_CHARTS){
   unsigned x,y,series_pixels=0;
   assert(lv_obj_get_width(ui.chart)>500 && lv_obj_get_height(ui.chart)>100);
   for(y=140;y<400;y++)for(x=30;x<width-30;x++){
    const unsigned char *p=pixels+(y*width+x)*4;
    if((p[2]==0xff && p[1]==0xb3 && p[0]==0x47) ||
       (p[2]==0x6b && p[1]==0xba && p[0]==0xff) ||
       (p[2]==0x6e && p[1]==0xd6 && p[0]==0xb6))++series_pixels;
   }
   assert(series_pixels>100);
  }
  for(i=0;i<N57_SIGNALS;i++)if(ui.values[i]){
   lv_point_t size;lv_obj_t *o=ui.values[i];
   lv_txt_get_size(&size,lv_label_get_text(o),lv_obj_get_style_text_font(o,0),
     lv_obj_get_style_text_letter_space(o,0),lv_obj_get_style_text_line_space(o,0),LV_COORD_MAX,LV_TEXT_FLAG_NONE);
   assert(size.x<=lv_obj_get_width(o));
  }
  snprintf(name,sizeof name,"out/preview/%s-%u.ppm",names[page],width);image(name);
 }
 m.page=N57_DPF;n57_sample(&m,N57_REGEN,1,149000,N57_DEMO);
 n57_ui_update(&ui,&m,149000);lv_refr_now(display);assert(has_text(ui.screen,"Activa"));
 snprintf(name,sizeof name,"out/preview/dpf-active-%u.ppm",width);image(name);
 n57_sample(&m,N57_REGEN,0,149000,N57_DEMO);n57_ui_update(&ui,&m,149000);
 assert(has_text(ui.screen,"Inactiva"));
 n57_init(&m,0);n57_sample(&m,N57_RPM,3000,0,N57_DIAG);
 n57_ui_update(&ui,&m,0);lv_refr_now(display);assert(has_text(ui.screen,"3000"));
 assert(ui.needle[0]->opa==LV_OPA_COVER);
 n57_ui_update(&ui,&m,3000);lv_refr_now(display);assert(has_text(ui.screen,"--"));
 assert(ui.needle[0]->opa==LV_OPA_TRANSP);
 snprintf(name,sizeof name,"out/preview/missing-%u.ppm",width);image(name);
 m.page=N57_DIAG_PAGE;m.ioc_check=1;
 strcpy(m.identity,"/dev/ipc/ioc/ch3");strcpy(m.status,"Canal 3 visible / entrega a DDE pendiente");
 n57_ui_update(&ui,&m,0);lv_refr_now(display);
 assert(has_text(ui.screen,"PRUEBA IPC / V850"));assert(has_text(ui.screen,m.identity));
 assert(has_text(ui.screen,m.status));assert(!has_text(ui.screen,"Pulsar iDrive: leer averias (solo lectura)"));
 m.ioc_check=2;strcpy(m.identity,"CH3 visible / CH4 visible");
 strcpy(m.status,"Root: ambos canales abiertos");
 n57_ui_update(&ui,&m,0);lv_refr_now(display);
 assert(has_text(ui.screen,"CONEXION V850 / CH3 + CH4"));assert(has_text(ui.screen,m.status));
 assert(has_text(ui.screen,m.identity));
 snprintf(name,sizeof name,"out/preview/link-%u.ppm",width);image(name);
 m.ioc_check=3;strcpy(m.identity,"TCP local conectado y cerrado");
 strcpy(m.status,"Datos recibidos / protocolo sin confirmar");
 n57_ui_update(&ui,&m,0);lv_refr_now(display);
 assert(has_text(ui.screen,"PRUEBA MOIP / TCP LOCAL"));assert(has_text(ui.screen,m.identity));
 assert(has_text(ui.screen,m.status));assert(!has_text(ui.screen,"Pulsar iDrive: leer averias (solo lectura)"));
 snprintf(name,sizeof name,"out/preview/moip-%u.ppm",width);image(name);
 n57_ui_finish(&ui);lv_disp_remove(display);free(draw);free(pixels);
 puts("ui: real LVGL, six views, demo label, current/stale data, bounds OK");return 0;
}
