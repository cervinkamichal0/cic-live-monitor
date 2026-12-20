#ifndef N57_LINK_CHECK_H
#define N57_LINK_CHECK_H
#include <string.h>
/* Only count complete device names, never ch30 or paths inside a backup. */
static unsigned n57_link_paths(const char *text)
{
 unsigned mask=0;
 const char *p=text;
 while((p=strstr(p,"/dev/ipc/ioc/ch"))!=NULL){
  const char *q=p+strlen("/dev/ipc/ioc/ch");
  if((p==text || strchr(" \t\r\n:'\"",p[-1])) && (*q=='3' || *q=='4') &&
     (!q[1] || strchr(" \t\r\n)'\",",q[1])))mask|=1u<<(*q-'3');
  p=q;
 }
 return mask;
}
#endif
