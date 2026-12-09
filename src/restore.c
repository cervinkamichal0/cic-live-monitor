/* Recovery must work even when LVGL cannot be loaded. Never open an overlay. */
#include "cicfw/gfx.h"
#include <dlfcn.h>
#include <string.h>
#include <stdio.h>
int main(int argc,char **argv)
{
 void *library;CicFwGfxQueryFn query;const CicFwGfxV1 *api;int result=1;
 if(argc!=2 || argv[1][0]!='/')return 64;
 library=dlopen(argv[1],RTLD_NOW|RTLD_LOCAL);
 if(!library){fprintf(stderr,"CFW graphics recovery unavailable\n");return 1;}
 query=(CicFwGfxQueryFn)dlsym(library,CICFW_GFX_QUERY_SYMBOL);
 api=query?query():NULL;
 if(api && api->abi_major==CICFW_GFX_ABI_MAJOR && api->struct_size>=CICFW_GFX_BASE_SIZE && api->restore)
  result=api->restore()?1:0;
 dlclose(library);return result;
}
