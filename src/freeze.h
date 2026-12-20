/* Private data generated locally from the matching PRG. */
typedef struct {unsigned width;double scale,offset;const char *name,*unit;} Condition;
typedef struct {unsigned code;const char *name,*symptom[8];unsigned short env[24];} Fault;
#ifdef N57_DTC_TABLE
#include "../private/diagnosis/dtc.h"
#else
static const Condition conditions[]={{0,0,0,0,0}};
static const Fault faults[]={{0,"",{0},{0}}};
#endif
static unsigned listed[170],listed_count;
static const Fault *lookup_fault(unsigned code)
{
 unsigned i;
 for(i=0;i<sizeof faults/sizeof faults[0];i++)if(code && faults[i].code==code)return faults+i;
 return NULL;
}
static int matching_dde(const N57Profile *p)
{
 return p->version==3 && !strcmp(p->provenance,"b9772cfebd0a5919f6a8017e827bbee6f40980ba049d59049ee27b72661a506f")
  && p->dtc.size==4 && !memcmp(p->dtc.request,"\x18\x02\xff\xff",4);
}
static void fault_title(char *line,unsigned code,unsigned state)
{
 const Fault *f=lookup_fault(code);
 snprintf(line,64,"%04X %s%s%s %.34s",code,state&64?"Presente":"Ausente",state&32?" guardado":"",state&128?" MIL":"",f?f->name:"");
}
static void decode_freeze(N57Model *m,const N57Response *r)
{
 const unsigned char *b=r->bytes;
 unsigned code=b[2]*256u+b[3],i,pos=12;
 const Fault *f=lookup_fault(code);
 m->dtc_count=1;
 fault_title(m->dtc[0],code,b[4]);
 if(f)for(i=0;i<4;i++){
  const char *s=f->symptom[2*i+((b[4]>>i)&1)];
  if(*s)snprintf(m->dtc[m->dtc_count++],64,"%.63s",s);
 }
 snprintf(m->dtc[m->dtc_count++],64,"Testigo %s | %u veces | %lu km",b[4]&128?"si":"no",b[8],(unsigned long)(256u*b[10]+b[11])*8);
 snprintf(m->dtc[m->dtc_count++],64,"%c%02X%02X | LZ %u","PCBU"[b[6]>>6],b[6]&63,b[7],b[9]);
 if(!f){strcpy(m->dtc[m->dtc_count++],"Sin tabla de condiciones");return;}
 for(i=0;i<24;i++)pos+=conditions[f->env[i]].width;
 if(pos!=r->size){strcpy(m->dtc[m->dtc_count++],"Longitud de condiciones inesperada");return;}
 pos=12;
 for(i=0;i<24;i++){
  const Condition *u=conditions+f->env[i];
  unsigned j;unsigned long raw=0;
  if(!u->width)continue;
  for(j=0;j<u->width;j++)raw=raw*256+b[pos++];
  if(!strcmp(u->name,"Estado regeneracion"))snprintf(m->dtc[m->dtc_count++],64,"%s 0x%08lX",u->name,raw);
  else snprintf(m->dtc[m->dtc_count++],64,"%.39s  %.2f %.9s",u->name,raw*u->scale+u->offset,u->unit);
 }
}
static void read_freeze(N57Session *s,N57Model *m,const N57Profile *p,unsigned index,int allowed)
{
 unsigned char q[3]={0x17,0,0},prefix[4]={0x57,1,0,0};
 N57Response r;
 m->dtc_count=1;strcpy(m->dtc[0],"Detalle no disponible");
 if(!allowed || !s->opened || !matching_dde(p) || !index || index>listed_count)return;
 q[1]=prefix[2]=(unsigned char)(listed[index-1]>>8);
 q[2]=prefix[3]=(unsigned char)listed[index-1];
 if(!n57_session_query(s,q,3,prefix,4,&r) && r.size>=12 && !memcmp(r.bytes,prefix,4))decode_freeze(m,&r);
}
