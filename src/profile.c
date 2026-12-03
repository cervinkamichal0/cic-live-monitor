#include "n57/diag.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <math.h>
int n57_hex(const char *s,unsigned char *out,unsigned cap)
{
 unsigned n=0,v;size_t len=strlen(s);
 if(!len || len%2 || len/2>cap)return -1;
 while(*s){
  char tmp[3];
  if(!isxdigit((unsigned char)s[0]) || !isxdigit((unsigned char)s[1]))return -1;
  tmp[0]=s[0];tmp[1]=s[1];tmp[2]=0;v=(unsigned)strtoul(tmp,NULL,16);
  out[n++]=(unsigned char)v;s+=2;
 }
 return (int)n;
}
int n57_profile_load(const char *path,N57Profile *p,char *error,size_t cap)
{
 FILE *f;char line[384];unsigned fields=0,seen=0;int bad=0;
 memset(p,0,sizeof *p);if(cap)error[0]=0;
 f=fopen(path,"rb");if(!f){if(cap)snprintf(error,cap,"Perfil no disponible");return -1;}
 while(fgets(line,sizeof line,f)){
  size_t len=strlen(line);unsigned v;char tail;
  if(len && line[len-1]!='\n' && !feof(f)){bad=1;break;}
  line[strcspn(line,"\r\n")]=0;
  if(!*line || line[0]=='#')continue;
  if(!strcmp(line,"N57PROFILE 1")){if(fields&1u){bad=1;break;}fields|=1u;}
  else if(sscanf(line,"target %x %c",&v,&tail)==1){if(fields&2u){bad=1;break;}p->target=v;fields|=2u;}
  else if(sscanf(line,"tester %x %c",&v,&tail)==1){if(fields&4u){bad=1;break;}p->tester=v;fields|=4u;}
  else if(sscanf(line,"verified %u %c",&v,&tail)==1){if(fields&8u){bad=1;break;}p->verified=v;fields|=8u;}
  else if(!strncmp(line,"name ",5)){if(fields&16u || strlen(line+5)>=sizeof p->name){bad=1;break;}strcpy(p->name,line+5);fields|=16u;}
  else if(!strncmp(line,"evidence ",9)){if(fields&32u || strlen(line+9)>=sizeof p->evidence){bad=1;break;}strcpy(p->evidence,line+9);fields|=32u;}
  else if(!strncmp(line,"identity ",9)){
   int n;if(fields&64u){bad=1;break;}n=n57_hex(line+9,p->match,sizeof p->match);
   if(n<4 || memcmp(p->match,"\x62\xf1\x50",3)){bad=1;break;}
   p->match_size=(unsigned)n;fields|=64u;
  } else if(!strncmp(line,"read ",5)){
   N57Read *r;char req[33],pre[33];int used=0,n;
   if(p->count>=N57_PROFILE_READS){bad=1;break;}r=&p->reads[p->count];
   if(sscanf(line,"read %u %32s %32s %u %u %u %u %lf %lf %n",&r->signal,req,pre,
    &r->offset,&r->width,&r->little,&r->is_signed,&r->scale,&r->add,&used)!=9 ||
    !used || line[used] || r->signal>=N57_BOOST || (seen&(1u<<r->signal)) ||
    !r->width || r->width>4 || r->offset+r->width>N57_DIAG_BYTES ||
    r->little>1 || r->is_signed>1 || !isfinite(r->scale) || !isfinite(r->add) || r->scale==0){bad=1;break;}
   n=n57_hex(req,r->request,sizeof r->request);if(n!=3 || r->request[0]!=0x22){bad=1;break;}r->size=(unsigned)n;
   n=n57_hex(pre,r->prefix,sizeof r->prefix);if(n!=3 || r->prefix[0]!=0x62 ||
    memcmp(r->prefix+1,r->request+1,2) || r->offset<3){bad=1;break;}
   r->prefix_size=(unsigned)n;seen|=1u<<r->signal;++p->count;
  }else {bad=1;break;}
 }
 if(ferror(f))bad=1;
 fclose(f);
 if(bad || (fields&31u)!=31u || !p->target || p->target>255 || !p->tester ||
    p->tester>255 || p->target==p->tester || p->verified>1 ||
    (p->verified && (!(fields&32u) || !(fields&64u) || !p->count))){
  memset(p,0,sizeof *p);if(cap)snprintf(error,cap,"Perfil invalido o sin evidencia/identidad");return -1;
 }
 return 0;
}
int n57_decode(const N57Read *r,const unsigned char *bytes,unsigned size,double *value)
{
 uint32_t raw=0;double decoded;unsigned i;
 if(!r->width || r->width>4 || r->offset>size || r->width>size-r->offset ||
    r->prefix_size>size || memcmp(bytes,r->prefix,r->prefix_size))return -1;
 for(i=0;i<r->width;i++)raw=(raw<<8)|bytes[r->offset+(r->little?r->width-1-i:i)];
 decoded=(double)raw;
 if(r->is_signed && (raw&(1u<<(r->width*8-1))))decoded-=pow(2.0,(double)(r->width*8));
 decoded=decoded*r->scale+r->add;
 if(!isfinite(decoded) || r->signal>=N57_BOOST || decoded<n57_definition[r->signal].min ||
    decoded>n57_definition[r->signal].max)return -1;
 *value=decoded;return 0;
}
