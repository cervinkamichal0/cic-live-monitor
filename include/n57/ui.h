#ifndef N57_UI_H
#define N57_UI_H
#include "core.h"
#include "lvgl.h"
typedef struct {
 lv_obj_t *screen,*status,*values[N57_SIGNALS],*gauge[2],*chart,*detail;
 lv_meter_indicator_t *needle[2];
 lv_chart_series_t *series[3];
 const lv_font_t *value_fonts[N57_SIGNALS];
 unsigned page,detail_id;int width,height;
 unsigned long key,chart_key; /* rebuild / chart refresh only when these change */
 int needle_value[2];
} N57Ui;
int n57_ui_init(N57Ui *ui,int width,int height);
void n57_ui_update(N57Ui *ui,const N57Model *model,uint32_t now);
void n57_ui_finish(N57Ui *ui);
#endif
