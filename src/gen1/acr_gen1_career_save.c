/* Explicit wire encoding, little endian. No compiler padding, native
 * pointers, wall time or filesystem dependencies in the core. */
#include "acr_gen1_career.h"
#include <string.h>
#include <stdlib.h>
#include <limits.h>
typedef struct { unsigned char *out; const unsigned char *in; size_t pos,cap; int read,bad; uint32_t hash; } wire;
static void bytes(wire *w,void *data,size_t n){unsigned char *d=data;if(w->bad)return;if(w->pos>SIZE_MAX-n){w->bad=1;return;}if((w->read||w->out)&&w->pos+n>w->cap){w->bad=1;return;}for(size_t i=0;i<n;i++){unsigned char b=w->read?w->in[w->pos+i]:d[i];if(w->read)d[i]=b;else if(w->out)w->out[w->pos+i]=b;w->hash=(w->hash^b)*16777619u;}w->pos+=n;}
static void u32(wire *w,uint32_t *v){unsigned char b[4];if(!w->read)for(int i=0;i<4;i++)b[i]=(unsigned char)(*v>>(8*i));bytes(w,b,4);if(w->read&&!w->bad)*v=(uint32_t)b[0]|(uint32_t)b[1]<<8|(uint32_t)b[2]<<16|(uint32_t)b[3]<<24;}
static void i32(wire *w,int32_t *v){uint32_t x=w->read?0:(uint32_t)*v;u32(w,&x);if(w->read&&!w->bad)*v=x<=INT32_MAX?(int32_t)x:(int32_t)((int64_t)x-4294967296LL);}
static void u16(wire *w,uint16_t *v){uint32_t x=w->read?0:*v;u32(w,&x);if(w->read){if(x>UINT16_MAX)w->bad=1;else *v=(uint16_t)x;}}
static void str(wire *w,char *s,size_t cap){if(w->read){bytes(w,s,cap);if(!memchr(s,0,cap))w->bad=1;}else{size_t n=0;while(n<cap&&s[n])n++;if(n==cap){w->bad=1;return;}bytes(w,s,n);unsigned char z=0;for(;n<cap;n++)bytes(w,&z,1);}}
#define U(o,f) u32(w,&(o)->f)
#define I(o,f) i32(w,&(o)->f)
#define S(o,f) str(w,(o)->f,sizeof (o)->f)
#define B(o,f) bytes(w,&(o)->f,sizeof (o)->f)
static void terms(wire *w,g4_template *t){S(t,id);S(t,mission);S(t,region);S(t,employer);S(t,operation);U(t,opens);U(t,expires);U(t,duration);U(t,reward);U(t,changes_control);U(t,trust_min);I(t,trust_success);I(t,trust_failure);I(t,trust_abort);}
static void facts(wire *w,g4_facts *f){U(f,outcome);U(f,ap_left);U(f,ap_max);U(f,ammo);U(f,addition);U(f,deduction);}
static void report(wire *w,acr_gen1_mission_report *r){I(r,reward);I(r,addition);I(r,ammo);I(r,repair);I(r,deduction);I(r,balance);I(r,credits);I(r,gift_paid);B(r,success);B(r,gift_booked);}
static void hangar(wire *w,acr_gen1_hangar *h){I(h,credits);B(h,owned);B(h,fitted);u16(w,&h->options);S(h,ac_name);S(h,pilot_name);B(h,colours);B(h,paint);B(h,stock);S(h,emblem);}
static void body(wire *w,g4_state *s){
    unsigned char magic[4]={'G','4','C','1'};bytes(w,magic,4);if(memcmp(magic,"G4C1",4)){w->bad=1;return;}
    U(s,schema);U(s,version);S(s,campaign);S(s,profile);U(s,tick);U(s,revision);U(s,rng);U(s,next_action);U(s,pending);U(s,n_org);U(s,n_region);U(s,n_contract);U(s,n_event);U(s,successes);U(s,failures);U(s,aborts);
    if(w->bad||s->n_org>G4_ORGS||s->n_region>G4_REGIONS||s->n_contract>G4_CONTRACTS||s->n_event>G4_EVENTS){w->bad=1;return;}
    hangar(w,&s->hangar);
    for(unsigned j=0;j<s->n_org;j++){g4_org *o=&s->org[j];S(o,id);I(o,trust);I(o,political);}
    for(unsigned j=0;j<s->n_region;j++){g4_region *r=&s->region[j];S(r,id);S(r,controller);}
    for(unsigned j=0;j<s->n_contract;j++){g4_contract *c=&s->contract[j];U(c,id);U(c,status);U(c,created);U(c,variant);U(c,action);U(c,price);U(c,native_map);S(c,native_name);S(c,template_id);terms(w,&c->terms);facts(w,&c->facts);report(w,&c->report);if(s->version>=6){S(c,consort);U(c,consort_fee);U(&c->facts,support);}}
    for(unsigned j=0;j<s->n_event;j++){g4_event *e=&s->event[j];U(e,id);U(e,tick);U(e,kind);U(e,action);U(e,instance);S(e,subject);S(e,actor);S(e,related);I(e,before);I(e,after);}
}
size_t g4_snapshot_write(const g4_state *s,void *buf,size_t cap){if(!s)return 0;g4_state *tmp=malloc(sizeof *tmp);if(!tmp)return 0;*tmp=*s;wire w={.out=buf,.cap=cap,.hash=2166136261u};body(&w,tmp);uint32_t check=w.hash;u32(&w,&check);free(tmp);return w.bad?0:w.pos;}
g4_status g4_snapshot_read(g4_state *dst,const g4_pack *p,const void *buf,size_t n){if(!dst||!buf||n<12)return G4_INVALID;const unsigned char *b=buf;if(memcmp(b,"G4C1",4))return G4_INVALID;uint32_t schema=(uint32_t)b[4]|(uint32_t)b[5]<<8|(uint32_t)b[6]<<16|(uint32_t)b[7]<<24;if(schema!=G4_SCHEMA)return G4_SCHEMA_ERROR;g4_state *tmp=calloc(1,sizeof *tmp);if(!tmp)return G4_CAPACITY;wire w={.in=buf,.cap=n,.read=1,.hash=2166136261u};body(&w,tmp);uint32_t expected=w.hash,actual=0;u32(&w,&actual);g4_status r=w.bad||w.pos!=n||actual!=expected?G4_INVALID:g4_state_validate(p,tmp);if(r==G4_OK)*dst=*tmp;free(tmp);return r;}
