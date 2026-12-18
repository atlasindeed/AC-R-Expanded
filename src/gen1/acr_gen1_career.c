#include "acr_gen1_career.h"
#include "acr_gen1_battle.h"
#include "acr_gen1_custom.h"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <limits.h>
#include <errno.h>

static int id_ok(const char *s, size_t n) {
    size_t i=0;
    for (; i<n && s[i]; ++i) if (!((s[i]>='a'&&s[i]<='z')||(s[i]>='A'&&s[i]<='Z')||(s[i]>='0'&&s[i]<='9')||s[i]=='.'||s[i]=='_'||s[i]=='-')) return 0;
    return i>0 && i<n;
}
static int org_ix(const g4_pack *p,const char *id) { for(unsigned i=0;i<p->orgs;i++) if(!strncmp(p->org[i].id,id,G4_ID))return (int)i; return -1; }
static int reg_ix(const g4_pack *p,const char *id) { for(unsigned i=0;i<p->regions;i++) if(!strncmp(p->region[i].id,id,G4_ID))return (int)i; return -1; }
static int job_ix(const g4_pack *p,const char *id) { for(unsigned i=0;i<p->templates;i++) if(!strncmp(p->job[i].id,id,G4_ID))return (int)i; return -1; }
static int rule_ix(const g4_pack *p,const char *id) { for(unsigned i=0;i<p->rules;i++)if(!strncmp(p->rule[i].id,id,G4_ID))return (int)i;return -1; }
static int raven_ix(const g4_pack *p,const char *id){for(unsigned i=0;i<p->ravens;i++)if(!strncmp(p->raven[i].id,id,G4_ID))return (int)i;return -1;}
static int agreement_ix(const g4_pack *p,const char *id){for(unsigned i=0;i<p->agreements;i++)if(!strncmp(p->agreement[i].id,id,G4_ID))return (int)i;return -1;}
static int product_ix(const g4_pack *p,const char *id){for(unsigned i=0;i<p->products;i++)if(!strncmp(p->product[i].id,id,G4_ID))return (int)i;return -1;}
static int agreement_job(const g4_pack *p,const char *id){for(unsigned i=0;i<p->agreements;i++)if(!strcmp(p->agreement[i].job,id))return (int)i;return -1;}
static int product_part(const g4_pack *p,unsigned cat,unsigned part){for(unsigned i=0;i<p->products;i++)if(p->product[i].category==cat&&p->product[i].part==part)return (int)i;return -1;}
static uint32_t agreement_at(const g4_state *s,const char *id,unsigned end){for(unsigned i=end;i>0;i--)if(s->event[i-1].kind==G4_EV_AGREEMENT&&!strcmp(s->event[i-1].subject,id))return (uint32_t)s->event[i-1].after;return G4_AGREEMENT_AVAILABLE;}
static int product_at(const g4_state *s,const g4_product_def *d,unsigned end){for(unsigned i=end;i>0;i--)if(s->event[i-1].kind==G4_EV_PRODUCT&&!strcmp(s->event[i-1].subject,d->id))return s->event[i-1].after;return (int)d->initial;}
int g4_product_available(const g4_state *s,const g4_pack *p,const char *id){int i=s&&p&&id?product_ix(p,id):-1;return i<0?0:product_at(s,&p->product[i],s->n_event);}
/* Apply the imported hand variant to a fresh player load only. */
int g4_bind_equipment(const g4_pack *p,const acr_gen1_hangar *h,acr_gen1_weapon *w,int count){
    if(!p||!h||!w||count<0||count>ACR_GEN1_MAX_WEAPONS)return 0;
    unsigned part=h->fitted[ACR_GEN1_SLOT_HAND];
    int i=product_part(p,ACR_GEN1_CAT_HAND,part);
    if(i<0||!p->product[i].family[0])return 1;
    if(part>=ACR_GEN1_PART_MAX||!h->owned[ACR_GEN1_CAT_HAND][part])return 0;
    for(int j=0;j<count;j++){
        if(w[j].slot!=ACR_GEN1_SLOT_HAND||w[j].part!=part)continue;
        w[j].interval=(uint16_t)p->product[i].interval;
        return 1;
    }
    return 0;
}

static int compatible(const g4_product_def *d,const acr_gen1_catalog *cat){
    const acr_gen1_catalog_part *a=&cat->part[d->category][d->part];
    return a->present && a->stats.present && a->price<=9999999 &&
        (!d->family[0] || (a->stats.weight<=d->max_weight && a->stats.energy_drain<=d->max_drain));
}

/* Cap resale at the lowest possible purchase price even after termination. */
uint32_t g4_quote(const g4_state *s,const g4_pack *p,const acr_gen1_catalog *cat,
                  unsigned category,unsigned part,int selling){
    if(!s||!p||!cat||category>=ACR_GEN1_CAT_COUNT||part>=ACR_GEN1_PART_MAX)return 0;
    uint32_t base=cat->part[category][part].price;
    uint32_t sale=(uint32_t)((uint64_t)base*cat->sell_percent/100);
    int i=product_part(p,category,part);
    if(i<0||!p->product[i].discount)return selling?sale:base;
    const g4_product_def *d=&p->product[i];
    uint32_t reduced=base-(uint32_t)((uint64_t)base*d->discount/100);
    if(selling)return sale<reduced?sale:reduced;
    return agreement_at(s,d->agreement,s->n_event)==G4_AGREEMENT_ACTIVE?reduced:base;
}
int g4_market_offers(const g4_state *s,const g4_pack *p,const acr_gen1_catalog *cat,unsigned category,unsigned part){if(!s||!p||!cat||category>=ACR_GEN1_CAT_COUNT||part>=ACR_GEN1_PART_MAX||!cat->part[category][part].present)return 0;int i=product_part(p,category,part);return i<0?acr_gen1_shop_offers(&s->hangar,cat,(acr_gen1_category)category,part):(compatible(&p->product[i],cat)&&g4_product_available(s,p,p->product[i].id));}
g4_status g4_catalog_validate(const g4_pack *p,const acr_gen1_catalog *cat){if(!cat||g4_pack_validate(p,NULL)!=G4_OK)return G4_INVALID;for(unsigned i=0;i<p->products;i++){const g4_product_def *d=&p->product[i];if(!compatible(d,cat))return G4_UNAVAILABLE;}return G4_OK;}
int g4_agreement_get(const g4_state *s,const g4_pack *p,const char *id,g4_agreement_view *v){int a=s&&p&&id?agreement_ix(p,id):-1;if(a<0||!v)return 0;memset(v,0,sizeof *v);v->status=agreement_at(s,id,s->n_event);for(unsigned i=0;i<s->n_event;i++)if(s->event[i].kind==G4_EV_AGREEMENT_RESULT&&!strcmp(s->event[i].subject,id)){if(s->event[i].after==G4_SUCCEEDED)v->fulfilled++;else v->breaches++;}for(unsigned i=0;i<s->n_contract;i++){const g4_contract *c=&s->contract[i];if(c->status<=G4_IN_PROGRESS&&!strcmp(c->template_id,p->agreement[a].job)){v->offer=c->id;v->due=c->terms.expires;}}return 1;}
int g4_agreement_eligible(const g4_state *s,const g4_pack *p,const char *id){int a=s&&p&&id?agreement_ix(p,id):-1;if(a<0||agreement_at(s,id,s->n_event)!=G4_AGREEMENT_AVAILABLE)return 0;const g4_agreement_def *d=&p->agreement[a];int j=job_ix(p,d->job);return j>=0&&s->org[org_ix(p,p->job[j].employer)].trust>=(int32_t)d->trust&&g4_license(s,p)>=d->license;}
int32_t g4_agreement_payment(const g4_state *s,uint32_t instance){if(s&&instance)for(unsigned i=0;i<s->n_event;i++)if(s->event[i].kind==G4_EV_AGREEMENT_PAY&&s->event[i].instance==instance)return s->event[i].after-s->event[i].before;return 0;}
const char *g4_activity_raven(const g4_pack *p,const char *id,int arena){int i=p&&id?job_ix(p,id):-1;return i<0?"":arena?p->arena_raven[i]:p->field_raven[i];}
static int is_arena(const g4_pack *p,const char *id){return *g4_activity_raven(p,id,1)!=0;}
/* Qualification is distinct-template evidence: repeated work earns money,
 * but does not manufacture professional credentials. Arena is independent. */
uint32_t g4_qualifications(const g4_state *s,const g4_pack *p,const char *tag){
    if(!s||!p)return 0;
    unsigned char counted[G4_TEMPLATES]={0};uint32_t n=0;
    for(unsigned i=0;i<s->n_contract;i++){const g4_contract *c=&s->contract[i];if(c->status!=G4_SUCCEEDED)continue;int j=job_ix(p,c->template_id);if(j<0||counted[j]||p->arena_raven[j][0]||(tag&&strcmp(tag,p->specialty[j])))continue;counted[j]=1;n++;}return n;
}
uint32_t g4_license(const g4_state *s,const g4_pack *p){if(!s||!p)return 0;uint32_t n=g4_qualifications(s,p,NULL),tier=1;for(unsigned i=2;i<=5;i++){if(!p->promotion[i]||n<p->promotion[i])break;tier=i;}return tier;}
static uint32_t raven_fate(const g4_state *,const char *);
static int eligible(const g4_state *s,const g4_pack *p,unsigned i){const g4_template *t=&p->job[i];int a=agreement_job(p,t->id);return (a<0||agreement_at(s,p->agreement[a].id,s->n_event)==G4_AGREEMENT_ACTIVE)&&(!p->gate[i][0]||g4_flag(s,p->gate[i]))&&(!t->trust_min||s->org[org_ix(p,t->employer)].trust>=(int32_t)t->trust_min)&&(!p->license_min[i]||g4_license(s,p)>=p->license_min[i])&&(!p->field_raven[i][0]||raven_fate(s,p->field_raven[i])==G4_RAVEN_ACTIVE);}
static int fate_transition(uint32_t from,uint32_t to){return from!=to&&from!=G4_RAVEN_DEAD&&from!=G4_RAVEN_RETIRED&&to>=G4_RAVEN_ACTIVE&&to<=G4_RAVEN_RETIRED;}
static uint32_t raven_fate(const g4_state *s,const char *id){for(unsigned i=s->n_event;i>0;i--)if(s->event[i-1].kind==G4_EV_RAVEN_FATE&&!strcmp(s->event[i-1].subject,id))return (uint32_t)s->event[i-1].after;return G4_RAVEN_ACTIVE;}
static void raven_stats(const g4_state *s,const char *id,g4_raven_view *v){memset(v,0,sizeof *v);v->fate=raven_fate(s,id);for(unsigned i=0;i<s->n_event;i++){const g4_event *e=&s->event[i];if(strcmp(e->subject,id))continue;if(e->kind==G4_EV_ARENA_RESULT){v->wins+=e->after==G4_SUCCEEDED;v->losses+=e->after==G4_FAILED;v->aborts+=e->after==G4_ABORTED;}else if(e->kind==G4_EV_RAVEN_FIELD)v->field++;else if(e->kind==G4_EV_RAVEN_WORK)v->work++;else if(e->kind==G4_EV_CONSORT_RESULT){v->consort_jobs++;v->consort_downed+=e->after==G4_SUPPORT_DOWNED;}}}
uint32_t g4_arena_rank(const g4_state *s,const g4_pack *p){if(!s||!p)return 0;uint32_t rank=1;for(unsigned i=0;i<p->ravens;i++){g4_raven_view v;raven_stats(s,p->raven[i].id,&v);if(p->raven[i].order&&v.fate==G4_RAVEN_ACTIVE&&!v.wins)rank++;}return rank;}
int g4_raven_get(const g4_state *s,const g4_pack *p,const char *id,g4_raven_view *v){if(!s||!p||!id||!v)return 0;int ix=raven_ix(p,id);if(ix<0)return 0;raven_stats(s,id,v);const g4_raven_def *r=&p->raven[ix];if(!r->order||v->fate!=G4_RAVEN_ACTIVE)return 1;v->rank=v->wins?g4_arena_rank(s,p)+1:1;for(unsigned i=0;i<p->ravens;i++){g4_raven_view o;raven_stats(s,p->raven[i].id,&o);if(p->raven[i].order&&p->raven[i].order<r->order&&o.fate==G4_RAVEN_ACTIVE&&!!o.wins==!!v->wins)v->rank++;}return 1;}
const g4_template *g4_arena_quote(const g4_state *s,const g4_pack *p,const char *id,uint32_t *prize){g4_raven_view v;if(prize)*prize=0;if(!g4_raven_get(s,p,id,&v)||v.fate!=G4_RAVEN_ACTIVE)return NULL;for(unsigned i=0;i<p->templates;i++)if(!strcmp(p->arena_raven[i],id)){const g4_template *t=&p->job[i];if(s->tick<t->opens||s->tick>=t->expires||!eligible(s,p,i))return NULL;if(prize&&!v.wins)*prize=t->reward;return t;}return NULL;}
/* The current native adapter binds one fully articulated opponent. Reject
 * identity/assembly drift between its sanctioned and field scenarios. */
static int bindings_ok(const g4_pack *p,const acr_gen1_mission_list *l){
    for(unsigned i=0;i<p->templates;i++){
        const char *id=p->arena_raven[i][0]?p->arena_raven[i]:p->field_raven[i][0]?p->field_raven[i]:p->consort_raven[i];if(!*id)continue;
        int r=raven_ix(p,id);const acr_gen1_mission_info *m=NULL;
        for(int j=0;j<l->count;j++)if(!strcmp(l->m[j].id,p->job[i].mission))m=&l->m[j];
        if(r<0||!m||m->squad!=1||strcmp(m->squad_pilot[0],p->raven[r].callsign))return 0;
        for(unsigned k=0;k<i;k++)if(!strcmp(p->arena_raven[k],id)||!strcmp(p->field_raven[k],id)||!strcmp(p->consort_raven[k],id)){
            const acr_gen1_mission_info *n=NULL;for(int j=0;j<l->count;j++)if(!strcmp(l->m[j].id,p->job[k].mission))n=&l->m[j];
            if(!n||memcmp(m->squad_parts[0],n->squad_parts[0],sizeof m->squad_parts[0])||m->squad_options!=n->squad_options||strcmp(m->squad_ac[0],n->squad_ac[0])||memcmp(m->squad_colours,n->squad_colours,sizeof m->squad_colours)||m->squad_ai[0]!=n->squad_ai[0])return 0;
        }
    }return 1;
}
static int declared(const g4_pack *p,uint32_t op,const char *id){
    for(unsigned i=0;i<p->rules;i++)for(unsigned j=0;j<p->rule[i].n_effect;j++)if(p->rule[i].effect[j].op==op&&!strcmp(p->rule[i].effect[j].subject,id))return 1;
    return 0;
}
static int term_ok(const g4_pack *p,const g4_rule_term *t,int effect){
    if(!id_ok(t->subject,G4_ID)||!id_ok(t->value,G4_ID))return 0;
    if(effect){switch(t->op){
        case G4_EFFECT_FLAG:case G4_EFFECT_PHASE:case G4_EFFECT_ENDING:case G4_EFFECT_NOTICE:return !strcmp(t->value,"-")&&strcmp(t->subject,"-");
        case G4_EFFECT_TRUST:case G4_EFFECT_POLITICAL:return org_ix(p,t->subject)>=0&&t->number>=-100&&t->number<=100;
        case G4_EFFECT_PRODUCT:return product_ix(p,t->subject)>=0&&(t->number==0||t->number==1);
        case G4_EFFECT_RAVEN_FATE:return raven_ix(p,t->subject)>=0&&t->number>=G4_RAVEN_ACTIVE&&t->number<=G4_RAVEN_RETIRED;
        case G4_EFFECT_CONTROL:return reg_ix(p,t->subject)>=0&&org_ix(p,t->value)>=0;
        default:return 0;}}
    switch(t->op){
        case G4_WHEN_AGREEMENT:return agreement_ix(p,t->subject)>=0&&t->number>=0&&t->number<=G4_AGREEMENT_ENDED;
        case G4_WHEN_CONSORT_RESULT:return raven_ix(p,t->subject)>=0&&t->number>=G4_SUPPORT_SURVIVED&&t->number<=G4_SUPPORT_DOWNED;
        case G4_WHEN_PRODUCT:return product_ix(p,t->subject)>=0&&(t->number==0||t->number==1);
        case G4_WHEN_LICENSE:return !strcmp(t->subject,"-")&&t->number>=1&&t->number<=5;
        case G4_WHEN_SPECIALTY:for(unsigned i=0;i<p->templates;i++)if(!strcmp(p->specialty[i],t->subject))return t->number>=1;return 0;
        case G4_WHEN_TICK:case G4_WHEN_WINS:case G4_WHEN_CREDITS:return !strcmp(t->subject,"-")&&t->number>=0;
        case G4_WHEN_TRUST:case G4_WHEN_POLITICAL:return org_ix(p,t->subject)>=0&&t->number>=-100&&t->number<=100;
        case G4_WHEN_CONTROL:return reg_ix(p,t->subject)>=0&&org_ix(p,t->value)>=0;
        case G4_WHEN_CONTRACT:return job_ix(p,t->subject)>=0&&!is_arena(p,t->subject)&&t->number>=G4_OFFERED&&t->number<=G4_WITHDRAWN;
        case G4_WHEN_FLAG:return !strcmp(t->value,"-")&&declared(p,G4_EFFECT_FLAG,t->subject);
        case G4_WHEN_PHASE:case G4_WHEN_ENDING:return !strcmp(t->value,"-")&&(!strcmp(t->subject,"-")||declared(p,t->op==G4_WHEN_PHASE?G4_EFFECT_PHASE:G4_EFFECT_ENDING,t->subject));
        case G4_WHEN_RAVEN_FATE:return raven_ix(p,t->subject)>=0&&t->number>=G4_RAVEN_ACTIVE&&t->number<=G4_RAVEN_RETIRED;
        case G4_WHEN_ARENA_WINS:return raven_ix(p,t->subject)>=0&&t->number>=0;
        case G4_WHEN_EVENT:return t->number>=G4_EV_OFFER&&t->number<=G4_EV_PROTOTYPE&&t->number!=G4_EV_MESSAGE_READ;
        default:return 0;
    }
}
static const acr_gen1_mission_info *mission(const acr_gen1_mission_list *l,const char *id) { if(l)for(int i=0;i<l->count;i++)if(!strcmp(l->m[i].id,id))return &l->m[i]; return NULL; }
static int same_terms(const g4_template *a,const g4_template *b) {
    return !strncmp(a->id,b->id,sizeof a->id)&&!strncmp(a->mission,b->mission,sizeof a->mission)&&!strncmp(a->region,b->region,sizeof a->region)&&!strncmp(a->employer,b->employer,sizeof a->employer)&&!strncmp(a->operation,b->operation,sizeof a->operation)&&a->opens==b->opens&&a->expires==b->expires&&a->duration==b->duration&&a->reward==b->reward&&a->changes_control==b->changes_control&&a->trust_min==b->trust_min&&a->trust_success==b->trust_success&&a->trust_failure==b->trust_failure&&a->trust_abort==b->trust_abort;
}
g4_status g4_pack_validate(const g4_pack *p,const acr_gen1_mission_list *l) {
    if(!p||!id_ok(p->id,G4_ID)||!p->version||!p->orgs||p->orgs>G4_ORGS||!p->regions||p->regions>G4_REGIONS||!p->templates||p->templates>G4_TEMPLATES)return G4_INVALID;
    for(unsigned i=0;i<p->orgs;i++)if(!id_ok(p->org[i].id,G4_ID)||!p->org[i].strength||p->org[i].strength>100||org_ix(p,p->org[i].id)!=(int)i)return G4_INVALID;
    for(unsigned i=0;i<p->regions;i++)if(!id_ok(p->region[i].id,G4_ID)||!id_ok(p->region[i].owner,G4_ID)||reg_ix(p,p->region[i].id)!=(int)i||org_ix(p,p->region[i].owner)<0)return G4_INVALID;
    for(unsigned i=0;i<p->templates;i++){
        const g4_template *t=&p->job[i];
        if(!id_ok(t->id,G4_ID)||!id_ok(t->mission,sizeof t->mission)||!id_ok(t->region,G4_ID)||!id_ok(t->employer,G4_ID)||!id_ok(t->operation,G4_ID)||job_ix(p,t->id)!=(int)i||reg_ix(p,t->region)<0||org_ix(p,t->employer)<0||t->opens>=t->expires||!t->duration||t->duration>30||t->reward>9999999||t->changes_control>1||t->trust_min>100||t->trust_success < -100||t->trust_success>100||t->trust_failure < -100||t->trust_failure>100||t->trust_abort < -100||t->trust_abort>100)return G4_INVALID;
        if(l){const acr_gen1_mission_info *m=mission(l,t->mission); if(!m||!m->playable||!m->custom)return G4_UNAVAILABLE;}
        for(unsigned j=0;j<i;j++)if(!strcmp(t->operation,p->job[j].operation)&& (strcmp(t->region,p->job[j].region)||t->expires!=p->job[j].expires||t->opens!=p->job[j].opens))return G4_INVALID;
    }
    if(p->agreements>G4_AGREEMENTS||p->products>G4_PRODUCTS||p->ravens>G4_RAVENS||p->rules>G4_RULES)return G4_INVALID;
    for(unsigned i=2;i<=5;i++)if(p->promotion[i]&&(p->promotion[i]>p->templates||(i>2&&(!p->promotion[i-1]||p->promotion[i]<=p->promotion[i-1]))))return G4_INVALID;
    for(unsigned i=0;i<p->templates;i++){
        if(p->license_min[i]>5||(p->license_min[i]>1&&!p->promotion[p->license_min[i]])||(p->specialty[i][0]&&(!id_ok(p->specialty[i],G4_ID)||p->arena_raven[i][0])))return G4_INVALID;
        if(p->repeat_window[i]){if(!p->repeat_cooldown[i]||p->repeat_window[i]>365||p->repeat_cooldown[i]>365||p->job[i].changes_control||p->arena_raven[i][0]||p->field_raven[i][0])return G4_INVALID;
            for(unsigned j=0;j<p->templates;j++)if(j!=i&&!strcmp(p->job[i].operation,p->job[j].operation))return G4_INVALID;
        }else if(p->repeat_cooldown[i])return G4_INVALID;
    }
    for(unsigned i=0;i<p->ravens;i++){
        const g4_raven_def *r=&p->raven[i];if(!id_ok(r->id,G4_ID)||!id_ok(r->callsign,sizeof r->callsign)||!id_ok(r->affiliation,G4_ID)||raven_ix(p,r->id)!=(int)i||org_ix(p,r->affiliation)<0||r->order>G4_RAVENS)return G4_INVALID;
        for(unsigned j=0;j<i;j++)if(!strcmp(r->callsign,p->raven[j].callsign)||(r->order&&r->order==p->raven[j].order))return G4_INVALID;
        unsigned bouts=0;for(unsigned j=0;j<p->templates;j++)bouts+=!strcmp(p->arena_raven[j],r->id);if(bouts!=(r->order?1u:0u))return G4_INVALID;
    }
    for(unsigned i=0;i<p->templates;i++){
        const g4_template *t=&p->job[i];if(p->consort_raven[i][0]){
            if(p->version<6||!id_ok(p->consort_raven[i],G4_ID)||raven_ix(p,p->consort_raven[i])<0||p->arena_raven[i][0]||p->field_raven[i][0]||p->consort_fee[i]>9999999)return G4_INVALID;
            if(l){const acr_gen1_mission_info *m=mission(l,t->mission);acr_gen1_custom custom; if(!m||m->squad!=1||m->squad_intro||!acr_gen1_custom_find(t->mission,&custom)||custom.win!=ACR_GEN1_CUSTOM_WIN_ALL||!custom.adds||custom.acus)return G4_UNAVAILABLE;}
        }else if(p->consort_fee[i])return G4_INVALID;
        if(p->arena_raven[i][0]){
            if(!id_ok(p->arena_raven[i],G4_ID)||raven_ix(p,p->arena_raven[i])<0||p->field_raven[i][0]||t->changes_control||t->trust_success||t->trust_failure||t->trust_abort||t->duration!=1)return G4_INVALID;
            for(unsigned j=0;j<p->templates;j++)if(j!=i&&!strcmp(t->operation,p->job[j].operation))return G4_INVALID;
        }if(p->field_raven[i][0]&&(!id_ok(p->field_raven[i],G4_ID)||raven_ix(p,p->field_raven[i])<0))return G4_INVALID;
    }
    for(unsigned i=0;i<p->agreements;i++){const g4_agreement_def *d=&p->agreement[i];int j=job_ix(p,d->job);
        if(!id_ok(d->id,G4_ID)||!id_ok(d->job,G4_ID)||agreement_ix(p,d->id)!=(int)i||agreement_job(p,d->job)!=(int)i||j<0||!p->repeat_window[j]||p->job[j].opens||p->job[j].expires!=UINT32_MAX||p->job[j].trust_min||p->gate[j][0]||p->license_min[j]||!d->license||d->license>5||(d->license>1&&!p->promotion[d->license])||d->trust>100||d->bonus>9999999||d->breach>100)return G4_INVALID;}
    for(unsigned i=0;i<p->products;i++){
        const g4_product_def *d=&p->product[i];
        if(!d->family[0]&&!d->agreement[0]&&!d->discount&&!d->award[0])continue;
        if(p->version<7||!id_ok(d->id,G4_ID)||!strchr(d->id,'.')||
           !id_ok(d->family,G4_ID)||!id_ok(d->model,G4_ID)||!id_ok(d->texture,G4_ID)||
           !id_ok(d->mount,G4_ID)||strcmp(d->mount,"hand.rigid")||d->category!=ACR_GEN1_CAT_HAND||
           !d->max_weight||d->max_weight>65535||d->max_drain>65535||!d->interval||d->interval>255)return G4_INVALID;
        char asset[G4_ID];
        snprintf(asset,sizeof asset,"moa.hand.%u",d->part);
        if(strcmp(asset,d->model)||strcmp(asset,d->texture))return G4_INVALID;
        if(!d->agreement[0]&&!d->award[0]&&!d->discount)continue;
        if(!id_ok(d->agreement,G4_ID)||agreement_ix(p,d->agreement)<0||
           !id_ok(d->award,G4_ID)||!strchr(d->award,'.')||!d->discount||d->discount>90)return G4_INVALID;
        for(unsigned k=0;k<i;k++)if(!strcmp(d->award,p->product[k].award)||
            !strcmp(d->agreement,p->product[k].agreement))return G4_INVALID;
    }
    for(unsigned i=0;i<p->products;i++){const g4_product_def *d=&p->product[i];if(!id_ok(d->id,G4_ID)||!id_ok(d->manufacturer,G4_ID)||product_ix(p,d->id)!=(int)i||org_ix(p,d->manufacturer)<0||d->category>=ACR_GEN1_CAT_COUNT||d->part>=ACR_GEN1_PART_MAX||(d->category==ACR_GEN1_CAT_OPTION&&d->part>=ACR_GEN1_OPTION_MAX)||d->initial>1||product_part(p,d->category,d->part)!=(int)i)return G4_INVALID;}
    if(l&&!bindings_ok(p,l))return G4_UNAVAILABLE;
    /* Validate all bounds before resolving cross-rule references. */
    for(unsigned i=0;i<p->rules;i++){
        const g4_rule *r=&p->rule[i];if(!id_ok(r->id,G4_ID)||rule_ix(p,r->id)!=(int)i||r->priority>10000||!r->n_when||r->n_when>G4_RULE_TERMS||!r->n_effect||r->n_effect>G4_RULE_TERMS)return G4_INVALID;
        for(unsigned j=0;j<r->n_effect;j++)if(!term_ok(p,&r->effect[j],1))return G4_INVALID;
    }
    for(unsigned i=0;i<p->rules;i++){
        const g4_rule *r=&p->rule[i];unsigned endings=0;int no_ending=0;
        for(unsigned j=0;j<r->n_when;j++){if(!term_ok(p,&r->when[j],0))return G4_INVALID;if(r->when[j].op==G4_WHEN_ENDING&&!strcmp(r->when[j].subject,"-"))no_ending=1;}
        for(unsigned j=0;j<r->n_effect;j++)endings+=r->effect[j].op==G4_EFFECT_ENDING;
        if(endings>1||(endings&&!no_ending))return G4_INVALID;
    }
    for(unsigned i=0;i<p->templates;i++)if(p->gate[i][0]&&(!id_ok(p->gate[i],G4_ID)||!declared(p,G4_EFFECT_FLAG,p->gate[i])))return G4_INVALID;
    return G4_OK;
}
static int number(const char *s,uint32_t *v){char *e;unsigned long x;if(!s||!*s)return 0;for(const char *q=s;*q;q++)if(*q<'0'||*q>'9')return 0;errno=0;x=strtoul(s,&e,10);if(errno||*e||x>UINT32_MAX)return 0;*v=(uint32_t)x;return 1;}
static int signed_score(const char *s,int32_t *v){uint32_t n;int neg=*s=='-';if(!number(s+neg,&n)||n>100)return 0;*v=neg?-(int32_t)n:(int32_t)n;return 1;}
static int putid(char *d,size_t n,const char *s){if(!id_ok(s,n))return 0;strcpy(d,s);return 1;}
static int read_term(g4_rule_term *t,const char *kind,const char *subject,const char *value,int effect){
    static const char *const names[]={"", "tick_ge","wins_ge","trust_ge","political_ge","controller_is","contract_is","flag_set","phase_is","ending_is","credits_ge","event_seen","flag","phase","ending","trust_delta","political_delta","control","notice","raven_fate_is","arena_wins_ge","raven_fate","license_ge","specialization_ge","agreement_is","product_is","product_release","consort_result_is"};
    for(unsigned i=1;i<sizeof names/sizeof *names;i++)if(!strcmp(kind,names[i])){t->op=i;break;}
    if(!t->op||(effect!=((t->op>=G4_EFFECT_FLAG&&t->op<=G4_EFFECT_NOTICE)||t->op==G4_EFFECT_RAVEN_FATE||t->op==G4_EFFECT_PRODUCT))||!putid(t->subject,G4_ID,subject)||!putid(t->value,G4_ID,value))return 0;
    switch(t->op){
        case G4_WHEN_TRUST:case G4_WHEN_POLITICAL:case G4_EFFECT_TRUST:case G4_EFFECT_POLITICAL:return signed_score(value,&t->number);
        case G4_WHEN_CONSORT_RESULT:case G4_WHEN_AGREEMENT:case G4_WHEN_PRODUCT:case G4_EFFECT_PRODUCT:case G4_WHEN_LICENSE:case G4_WHEN_SPECIALTY:case G4_WHEN_TICK:case G4_WHEN_WINS:case G4_WHEN_CREDITS:case G4_WHEN_CONTRACT:case G4_WHEN_EVENT:case G4_WHEN_RAVEN_FATE:case G4_WHEN_ARENA_WINS:case G4_EFFECT_RAVEN_FATE:{uint32_t n;if(!number(value,&n)||n>INT32_MAX)return 0;t->number=(int32_t)n;return 1;}
        default:return 1;
    }
}
/* Deliberately small line-based declarative schema: fixed record types,
 * whitespace-separated IDs and integers, # comments; no executable scripts. */
g4_status g4_pack_read(g4_pack *out,const char *text,char *error,size_t cap){
    g4_pack p={0};unsigned line=0;int header=0;if(!out||!text)return G4_INVALID;
    while(*text){char buf[512];const char *end=strchr(text,'\n');size_t n=end?(size_t)(end-text):strlen(text);line++;
        if(n>=sizeof buf)goto bad;
        memcpy(buf,text,n);buf[n]=0;text+=n+(end!=NULL);
        char *comment=strchr(buf,'#');if(comment)*comment=0;char *tok[16];unsigned k=0;char *q=buf;
        while(*q){while(*q==' '||*q=='\t'||*q=='\r')q++;if(!*q)break;if(k==16)goto bad;tok[k++]=q;while(*q&&*q!=' '&&*q!='\t'&&*q!='\r')q++;if(*q)*q++=0;}
        if(!k)continue;
        if(!strcmp(tok[0],"campaign")&&k==3&&!header){if(!putid(p.id,G4_ID,tok[1])||!number(tok[2],&p.version))goto bad;header=1;}
        else if(!header)goto bad;
        else if(!strcmp(tok[0],"org")&&k==3&&p.orgs<G4_ORGS){g4_org_def *o=&p.org[p.orgs++];if(!putid(o->id,G4_ID,tok[1])||!number(tok[2],&o->strength))goto bad;}
        else if(!strcmp(tok[0],"region")&&k==3&&p.regions<G4_REGIONS){g4_region_def *r=&p.region[p.regions++];if(!putid(r->id,G4_ID,tok[1])||!putid(r->owner,G4_ID,tok[2]))goto bad;}
        else if(!strcmp(tok[0],"contract")&&k==15&&p.templates<G4_TEMPLATES){g4_template *t=&p.job[p.templates++];if(!putid(t->id,G4_ID,tok[1])||!putid(t->mission,sizeof t->mission,tok[2])||!putid(t->region,G4_ID,tok[3])||!putid(t->employer,G4_ID,tok[4])||!putid(t->operation,G4_ID,tok[5])||!number(tok[6],&t->opens)||!number(tok[7],&t->expires)||!number(tok[8],&t->duration)||!number(tok[9],&t->reward)||!number(tok[10],&t->changes_control)||!number(tok[11],&t->trust_min)||!signed_score(tok[12],&t->trust_success)||!signed_score(tok[13],&t->trust_failure)||!signed_score(tok[14],&t->trust_abort))goto bad;}
        else if(!strcmp(tok[0],"raven")&&k==5&&p.ravens<G4_RAVENS){g4_raven_def *r=&p.raven[p.ravens++];if(!putid(r->id,G4_ID,tok[1])||!putid(r->callsign,sizeof r->callsign,tok[2])||!putid(r->affiliation,G4_ID,tok[3])||!number(tok[4],&r->order))goto bad;}
        else if((!strcmp(tok[0],"arena")||!strcmp(tok[0],"field"))&&k==3){int ix=job_ix(&p,tok[1]);if(ix<0)goto bad;char *dst=!strcmp(tok[0],"arena")?p.arena_raven[ix]:p.field_raven[ix];if(*dst||!putid(dst,G4_ID,tok[2]))goto bad;}
        else if(!strcmp(tok[0],"consort")&&k==4){int ix=job_ix(&p,tok[1]);if(ix<0||p.consort_raven[ix][0]||!putid(p.consort_raven[ix],G4_ID,tok[2])||!number(tok[3],&p.consort_fee[ix]))goto bad;}
        else if(!strcmp(tok[0],"rule")&&k==3&&p.rules<G4_RULES){g4_rule *r=&p.rule[p.rules++];if(!putid(r->id,G4_ID,tok[1])||!number(tok[2],&r->priority))goto bad;}
        else if((!strcmp(tok[0],"when")||!strcmp(tok[0],"effect"))&&k==5){int ix=rule_ix(&p,tok[1]);if(ix<0)goto bad;g4_rule *r=&p.rule[ix];int eff=!strcmp(tok[0],"effect");uint32_t *count=eff?&r->n_effect:&r->n_when;if(*count>=G4_RULE_TERMS||!read_term((eff?r->effect:r->when)+(*count)++,tok[2],tok[3],tok[4],eff))goto bad;}
        else if(!strcmp(tok[0],"promotion")&&k==3){uint32_t tier,n;if(!number(tok[1],&tier)||tier<2||tier>5||p.promotion[tier]||!number(tok[2],&n)||!n)goto bad;p.promotion[tier]=n;}
        else if(!strcmp(tok[0],"license")&&k==3){int ix=job_ix(&p,tok[1]);if(ix<0||p.license_min[ix]||!number(tok[2],&p.license_min[ix])||!p.license_min[ix])goto bad;}
        else if(!strcmp(tok[0],"specialty")&&k==3){int ix=job_ix(&p,tok[1]);if(ix<0||p.specialty[ix][0]||!putid(p.specialty[ix],G4_ID,tok[2]))goto bad;}
        else if(!strcmp(tok[0],"repeat")&&k==4){int ix=job_ix(&p,tok[1]);if(ix<0||p.repeat_window[ix]||!number(tok[2],&p.repeat_cooldown[ix])||!number(tok[3],&p.repeat_window[ix])||!p.repeat_window[ix])goto bad;}
        else if(!strcmp(tok[0],"agreement")&&k==7&&p.agreements<G4_AGREEMENTS){g4_agreement_def *d=&p.agreement[p.agreements++];if(!putid(d->id,G4_ID,tok[1])||!putid(d->job,G4_ID,tok[2])||!number(tok[3],&d->license)||!number(tok[4],&d->trust)||!number(tok[5],&d->bonus)||!number(tok[6],&d->breach))goto bad;}
        else if(!strcmp(tok[0],"equipment")&&k==9){
            int n=product_ix(&p,tok[1]);if(n<0)goto bad;
            g4_product_def *d=&p.product[n];
            if(d->family[0]||!putid(d->family,G4_ID,tok[2])||!putid(d->model,G4_ID,tok[3])||
               !putid(d->texture,G4_ID,tok[4])||!putid(d->mount,G4_ID,tok[5])||
               !number(tok[6],&d->max_weight)||!number(tok[7],&d->max_drain)||!number(tok[8],&d->interval))goto bad;
        }
        else if(!strcmp(tok[0],"sponsor")&&k==5){
            int n=product_ix(&p,tok[1]);if(n<0)goto bad;
            g4_product_def *d=&p.product[n];
            if(d->agreement[0]||!putid(d->agreement,G4_ID,tok[2])||
               !putid(d->award,G4_ID,tok[3])||!number(tok[4],&d->discount))goto bad;
        }
        else if(!strcmp(tok[0],"product")&&k==6&&p.products<G4_PRODUCTS){g4_product_def *d=&p.product[p.products++];if(!putid(d->id,G4_ID,tok[1])||!putid(d->manufacturer,G4_ID,tok[2])||!number(tok[3],&d->category)||!number(tok[4],&d->part)||!number(tok[5],&d->initial))goto bad;}
        else if(!strcmp(tok[0],"gate")&&k==3){int ix=job_ix(&p,tok[1]);if(ix<0||p.gate[ix][0]||!putid(p.gate[ix],G4_ID,tok[2]))goto bad;}
        else goto bad;
    }
    if(g4_pack_validate(&p,NULL)!=G4_OK)goto bad;
    *out=p;if(error&&cap)*error=0;return G4_OK;
bad: if(error&&cap)snprintf(error,cap,"campaign definition invalid near line %u",line);return G4_INVALID;
}
static uint32_t roll(g4_state *s){uint32_t x=s->rng;x^=x<<13;x^=x>>17;x^=x<<5;return s->rng=x;}
static int event(g4_state *s,uint32_t kind,uint32_t action,uint32_t instance,const char *subject,const char *actor,int32_t before,int32_t after){
    if(s->n_event>=G4_EVENTS)return 0;
    g4_event *e=&s->event[s->n_event];memset(e,0,sizeof *e);e->id=++s->n_event;e->tick=s->tick;e->kind=kind;e->action=action;e->instance=instance;strcpy(e->subject,subject);strcpy(e->actor,actor);e->before=before;e->after=after;return 1;
}
static g4_contract *contract(g4_state *s,uint32_t id){return id&&id<=s->n_contract?&s->contract[id-1]:NULL;}
static int active(uint32_t status){return status>=G4_OFFERED&&status<=G4_IN_PROGRESS;}
static int terminal(uint32_t status){return status>=G4_SUCCEEDED&&status<=G4_ABORTED;}
static g4_template frozen_terms(const g4_pack *p,unsigned i,uint32_t tick){g4_template t=p->job[i];if(p->repeat_window[i]){t.opens=tick;uint64_t end=(uint64_t)tick+p->repeat_window[i];if(end<t.expires)t.expires=(uint32_t)end;}return t;}
static uint64_t closed_at(const g4_state *s,const g4_contract *c){
    for(unsigned j=s->n_event;j>0;j--){const g4_event *e=&s->event[j-1];if(e->instance!=c->id)continue;if(e->kind==G4_EV_RESULT)return (uint64_t)e->tick+c->terms.duration;if(e->kind==G4_EV_EXPIRE||e->kind==G4_EV_WITHDRAW||e->kind==G4_EV_NPC)return e->tick;}return UINT64_MAX;
}
static int offer(g4_state *s,const g4_pack *p,uint32_t action){
    /* Eligibility can change between ticks, e.g. a political rule reduces trust. */
    for(unsigned j=0;j<s->n_contract;j++){g4_contract *c=&s->contract[j];if(c->status!=G4_OFFERED)continue;int i=job_ix(p,c->template_id);if(!eligible(s,p,(unsigned)i)){c->status=G4_WITHDRAWN;if(!event(s,G4_EV_WITHDRAW,action,c->id,c->template_id,c->terms.employer,G4_OFFERED,G4_WITHDRAWN))return 0;}}
    for(unsigned i=0;i<p->templates;i++){
        const g4_template *t=&p->job[i];if(p->arena_raven[i][0]||!eligible(s,p,i)||s->tick<t->opens||s->tick>=t->expires)continue;
        int seen=0;const g4_contract *last=NULL;for(unsigned j=0;j<s->n_contract;j++){g4_contract *c=&s->contract[j];if(!strcmp(c->template_id,t->id))last=c;if(!strcmp(c->terms.operation,t->operation)&&!active(c->status))seen=1;}
        if(p->repeat_window[i]){if(last&&(active(last->status)||closed_at(s,last)==UINT64_MAX||closed_at(s,last)+p->repeat_cooldown[i]>s->tick))continue;}
        else if(last||seen)continue;
        if(s->n_contract>=G4_CONTRACTS)return 0;
        g4_contract *c=&s->contract[s->n_contract];memset(c,0,sizeof *c);c->id=++s->n_contract;c->status=G4_OFFERED;c->created=s->tick;c->variant=roll(s);strcpy(c->template_id,t->id);c->terms=frozen_terms(p,i,s->tick);
        if(!event(s,G4_EV_OFFER,action,c->id,t->id,t->employer,0,G4_OFFERED))return 0;
    }return 1;
}
static int control(g4_state *s,const g4_pack *p,const g4_contract *c,uint32_t action){
    if(!c->terms.changes_control)return 1;
    g4_region *r=&s->region[reg_ix(p,c->terms.region)];int before=org_ix(p,r->controller),after=org_ix(p,c->terms.employer);if(before==after)return 1;strcpy(r->controller,c->terms.employer);if(!event(s,G4_EV_CONTROL,action,c->id,r->id,c->terms.employer,before,after))return 0;strcpy(s->event[s->n_event-1].related,p->org[before].id);return 1;
}
static int close_op(g4_state *s,const g4_contract *c,uint32_t action){for(unsigned i=0;i<s->n_contract;i++){g4_contract *o=&s->contract[i];if(o!=c&&o->status==G4_OFFERED&&!strcmp(o->terms.operation,c->terms.operation)){o->status=G4_WITHDRAWN;if(!event(s,G4_EV_WITHDRAW,action,o->id,o->template_id,c->terms.employer,G4_OFFERED,G4_WITHDRAWN))return 0;}}return 1;}
static const char *last_subject(const g4_state *s,uint32_t kind){if(s)for(unsigned i=s->n_event;i>0;i--)if(s->event[i-1].kind==kind)return s->event[i-1].subject;return "";}
static int seen_event(const g4_state *s,uint32_t kind,const char *subject){for(unsigned i=0;i<s->n_event;i++)if(s->event[i].kind==kind&&(!strcmp(subject,"-")||!strcmp(s->event[i].subject,subject)))return 1;return 0;}
int g4_flag(const g4_state *s,const char *id){return s&&id&&strcmp(id,"-")&&seen_event(s,G4_EV_FLAG,id);}
const char *g4_phase(const g4_state *s){return last_subject(s,G4_EV_PHASE);}
const char *g4_ending(const g4_state *s){return last_subject(s,G4_EV_ENDING);}
static int match_subject(const char *actual,const char *wanted){return !strcmp(wanted,"-")?!*actual:!strcmp(actual,wanted);}
static int condition(const g4_state *s,const g4_pack *p,const g4_rule_term *t){
    switch(t->op){
        case G4_WHEN_AGREEMENT:return agreement_at(s,t->subject,s->n_event)==(uint32_t)t->number;
        case G4_WHEN_CONSORT_RESULT:for(unsigned i=s->n_event;i>0;i--){const g4_event *e=&s->event[i-1];if(e->kind==G4_EV_CONSORT_RESULT&&!strcmp(e->subject,t->subject))return e->after==t->number;}return 0;
        case G4_WHEN_PRODUCT:return g4_product_available(s,p,t->subject)==t->number;
        case G4_WHEN_LICENSE:return g4_license(s,p)>=(uint32_t)t->number;
        case G4_WHEN_SPECIALTY:return g4_qualifications(s,p,t->subject)>=(uint32_t)t->number;
        case G4_WHEN_TICK:return s->tick>=(uint32_t)t->number;
        case G4_WHEN_WINS:return s->successes>=(uint32_t)t->number;
        case G4_WHEN_CREDITS:return s->hangar.credits>=t->number;
        case G4_WHEN_TRUST:return s->org[org_ix(p,t->subject)].trust>=t->number;
        case G4_WHEN_POLITICAL:return s->org[org_ix(p,t->subject)].political>=t->number;
        case G4_WHEN_CONTROL:return !strcmp(s->region[reg_ix(p,t->subject)].controller,t->value);
        case G4_WHEN_RAVEN_FATE:return raven_fate(s,t->subject)==(uint32_t)t->number;
        case G4_WHEN_ARENA_WINS:{g4_raven_view v;raven_stats(s,t->subject,&v);return v.wins>=(uint32_t)t->number;}
        case G4_WHEN_CONTRACT:if(is_arena(p,t->subject))return 0;for(unsigned i=0;i<s->n_contract;i++)if(!strcmp(s->contract[i].template_id,t->subject)&&s->contract[i].status==(uint32_t)t->number)return 1;return 0;
        case G4_WHEN_FLAG:return g4_flag(s,t->subject);
        case G4_WHEN_PHASE:return match_subject(g4_phase(s),t->subject);
        case G4_WHEN_ENDING:return match_subject(g4_ending(s),t->subject);
        case G4_WHEN_EVENT:return seen_event(s,(uint32_t)t->number,t->subject);
        default:return 0;
    }
}
static int apply_effect(g4_state *s,const g4_pack *p,const g4_rule *r,const g4_rule_term *t,uint32_t action){
    uint32_t kind=0;int32_t before=0,after=1;const char *related=NULL;
    switch(t->op){
        case G4_EFFECT_FLAG:if(g4_flag(s,t->subject))return 1;kind=G4_EV_FLAG;break;
        case G4_EFFECT_PHASE:if(!strcmp(g4_phase(s),t->subject))return 1;kind=G4_EV_PHASE;related=g4_phase(s);break;
        case G4_EFFECT_ENDING:if(*g4_ending(s))return !strcmp(g4_ending(s),t->subject);kind=G4_EV_ENDING;break;
        case G4_EFFECT_NOTICE:kind=G4_EV_NOTICE;break;
        case G4_EFFECT_PRODUCT:before=g4_product_available(s,p,t->subject);after=t->number;if(before==after)return 1;kind=G4_EV_PRODUCT;related=p->product[product_ix(p,t->subject)].manufacturer;break;
        case G4_EFFECT_RAVEN_FATE:before=(int32_t)raven_fate(s,t->subject);after=t->number;if(before==after)return 1;if(!fate_transition((uint32_t)before,(uint32_t)after))return 0;kind=G4_EV_RAVEN_FATE;break;
        case G4_EFFECT_TRUST:case G4_EFFECT_POLITICAL:{g4_org *o=&s->org[org_ix(p,t->subject)];int32_t *v=t->op==G4_EFFECT_TRUST?&o->trust:&o->political;before=*v;after=before+t->number;if(after>100)after=100;if(after< -100)after=-100;*v=after;kind=t->op==G4_EFFECT_TRUST?G4_EV_TRUST:G4_EV_POLITICAL;break;}
        case G4_EFFECT_CONTROL:{g4_region *reg=&s->region[reg_ix(p,t->subject)];before=org_ix(p,reg->controller);after=org_ix(p,t->value);if(before==after)return 1;related=p->org[before].id;strcpy(reg->controller,t->value);kind=G4_EV_CONTROL;break;}
        default:return 0;
    }
    if(!event(s,kind,action,0,t->subject,r->id,before,after))return 0;
    if(related&&*related)strcpy(s->event[s->n_event-1].related,related);
    /* A fate change immediately withdraws unaccepted field work for that actor. */
    if(kind==G4_EV_RAVEN_FATE&&after!=G4_RAVEN_ACTIVE)for(unsigned i=0;i<s->n_contract;i++){g4_contract *c=&s->contract[i];if(c->status==G4_OFFERED&&!strcmp(g4_activity_raven(p,c->template_id,0),t->subject)){c->status=G4_WITHDRAWN;if(!event(s,G4_EV_WITHDRAW,action,c->id,c->template_id,t->subject,G4_OFFERED,G4_WITHDRAWN))return 0;}}
    return 1;
}
/* Each rule can fire once per career. Recheck predicates after every rule,
 * order by descending priority then lexical stable ID, and generate offers
 * only from the same staged snapshot. No wall clock or recursive scripts. */
static int resolve_rules(g4_state *s,const g4_pack *p,uint32_t action){
    for(unsigned pass=0;pass<=p->rules;pass++){
        if(!offer(s,p,action))return 0;
        const g4_rule *best=NULL;
        for(unsigned i=0;i<p->rules;i++){
            const g4_rule *r=&p->rule[i];if(seen_event(s,G4_EV_RULE,r->id))continue;
            unsigned j=0;while(j<r->n_when&&condition(s,p,&r->when[j]))j++;if(j!=r->n_when)continue;
            if(!best||r->priority>best->priority||(r->priority==best->priority&&strcmp(r->id,best->id)<0))best=r;
        }
        if(!best)return 1;
        if(!event(s,G4_EV_RULE,action,0,best->id,s->campaign,0,1))return 0;
        for(unsigned j=0;j<best->n_effect;j++)if(!apply_effect(s,p,best,&best->effect[j],action))return 0;
    }
    return 0;
}
static int peer_work(g4_state *s,const g4_pack *p,const g4_contract *c,uint32_t action){
    const g4_raven_def *best=NULL;
    for(unsigned i=0;i<p->ravens;i++){const g4_raven_def *r=&p->raven[i];if(strcmp(r->affiliation,c->terms.employer)||raven_fate(s,r->id)!=G4_RAVEN_ACTIVE)continue;if(!best||strcmp(r->id,best->id)<0)best=r;}
    return !best||event(s,G4_EV_RAVEN_WORK,action,c->id,best->id,c->terms.employer,0,G4_RESOLVED_ELSEWHERE);
}
/* One obligation per instance. Success bonus is an explicit separate ledger;
 * failure/abort/expiry breaches once. No penalty for technical rollback. */
static int awarded(const g4_state *s,const g4_product_def *d,unsigned end){
    for(unsigned i=0;i<end;i++)if(s->event[i].kind==G4_EV_PROTOTYPE &&
        !strcmp(s->event[i].subject,d->award))return 1;
    return 0;
}
static const g4_product_def *rider(const g4_pack *p,const char *agreement){
    for(unsigned i=0;i<p->products;i++)
        if(!strcmp(p->product[i].agreement,agreement))return &p->product[i];
    return NULL;
}
static int grant(g4_state *s,const g4_product_def *d,uint32_t action,uint32_t instance){
    if(!d||awarded(s,d,s->n_event))return 1;
    uint8_t *copies=&s->hangar.owned[d->category][d->part];
    int before=*copies;
    if(!before)*copies=1;
    if(!event(s,G4_EV_PROTOTYPE,action,instance,d->award,d->manufacturer,before,*copies))return 0;
    strcpy(s->event[s->n_event-1].related,d->id);
    return 1;
}
static int agreement_result(g4_state *s,const g4_pack *p,const g4_contract *c,uint32_t action){
    int i=agreement_job(p,c->template_id);if(i<0)return 1;const g4_agreement_def *d=&p->agreement[i];
    if(agreement_at(s,d->id,s->n_event)!=G4_AGREEMENT_ACTIVE)return 0;
    if(!event(s,G4_EV_AGREEMENT_RESULT,action,c->id,d->id,c->terms.employer,0,(int32_t)c->status))return 0;
    if(c->status==G4_SUCCEEDED){int32_t before=s->hangar.credits;int64_t after=(int64_t)before+d->bonus;if(after>ACR_GEN1_CREDITS_TOP)after=ACR_GEN1_CREDITS_TOP;s->hangar.credits=(int32_t)after;return event(s,G4_EV_AGREEMENT_PAY,action,c->id,d->id,c->terms.employer,before,s->hangar.credits)&&grant(s,rider(p,d->id),action,c->id);}
    g4_org *o=&s->org[org_ix(p,c->terms.employer)];int32_t old=o->trust;o->trust-=(int32_t)d->breach;if(o->trust< -100)o->trust=-100;
    return event(s,G4_EV_TRUST,action,c->id,o->id,d->id,old,o->trust);
}
static int advance(g4_state *s,const g4_pack *p,uint32_t duration,uint32_t action){
    for(unsigned d=0;d<duration;d++){
        if(s->tick==UINT32_MAX)return 0;
        s->tick++;if(!event(s,G4_EV_TICK,action,0,s->campaign,s->profile,0,0))return 0;
        for(unsigned i=0;i<s->n_contract;i++){
            g4_contract *c=&s->contract[i];if(c->status!=G4_OFFERED||s->tick<c->terms.expires)continue;
            if(c->terms.changes_control){unsigned total=0;for(unsigned j=i;j<s->n_contract;j++){g4_contract *o=&s->contract[j];if(o->status==G4_OFFERED&&!strcmp(c->terms.operation,o->terms.operation))total+=p->org[org_ix(p,o->terms.employer)].strength;}
                unsigned pick=roll(s)%total;g4_contract *winner=c;for(unsigned j=i;j<s->n_contract;j++){g4_contract *o=&s->contract[j];if(o->status!=G4_OFFERED||strcmp(c->terms.operation,o->terms.operation))continue;unsigned w=p->org[org_ix(p,o->terms.employer)].strength;if(pick<w){winner=o;break;}pick-=w;}
                winner->status=G4_RESOLVED_ELSEWHERE;if(!event(s,G4_EV_NPC,action,winner->id,winner->template_id,winner->terms.employer,G4_OFFERED,G4_RESOLVED_ELSEWHERE)||!control(s,p,winner,action)||!close_op(s,winner,action)||!peer_work(s,p,winner,action))return 0;
            }else{c->status=G4_EXPIRED;if(!event(s,G4_EV_EXPIRE,action,c->id,c->template_id,c->terms.employer,G4_OFFERED,G4_EXPIRED)||!agreement_result(s,p,c,action))return 0;}
        }
        if(!resolve_rules(s,p,action))return 0;
    }return 1;
}
static int hangar_ok(const acr_gen1_hangar *h){
    if(!memchr(h->ac_name,0,sizeof h->ac_name)||!memchr(h->pilot_name,0,sizeof h->pilot_name)||!memchr(h->emblem,0,sizeof h->emblem))return 0;
    for(unsigned c=0;c<ACR_GEN1_CAT_COUNT;c++)for(unsigned i=0;i<ACR_GEN1_PART_MAX;i++)if(h->owned[c][i]>ACR_GEN1_OWN_MAX||acr_gen1_fitted_copies(h,(acr_gen1_category)c,i)>h->owned[c][i])return 0;
    for(unsigned i=0;i<ACR_GEN1_SLOT_COUNT;i++)if(h->fitted[i]!=ACR_GEN1_NO_PART&&h->fitted[i]>=ACR_GEN1_PART_MAX)return 0;
    for(unsigned i=0;i<4;i++)for(unsigned j=0;j<3;j++)if(h->colours[i][j]>ACR_GEN1_PAINT_MAX)return 0;
    for(unsigned i=0;i<4;i++)for(unsigned j=0;j<4;j++)for(unsigned k=0;k<3;k++)if(h->paint[i][j][k]>ACR_GEN1_PAINT_MAX)return 0;
    return 1;
}
static int facts_ok(const g4_facts *f){return f&&terminal(f->outcome)&&f->ap_max>0&&f->ap_max<=100000&&f->ap_left<=f->ap_max&&f->ammo<=9999999&&f->addition<=9999999&&f->deduction<=9999999&&f->support<=G4_SUPPORT_DOWNED;}
g4_status g4_state_validate(const g4_pack *p,const g4_state *s){
    if(!s||g4_pack_validate(p,NULL)!=G4_OK)return G4_INVALID;
    if(s->schema!=G4_SCHEMA||s->version!=p->version)return G4_SCHEMA_ERROR;
    if(!id_ok(s->campaign,G4_ID)||strcmp(s->campaign,p->id)||!id_ok(s->profile,G4_ID)||!s->rng||!s->revision||!s->next_action||s->n_org!=p->orgs||s->n_region!=p->regions||s->n_contract>G4_CONTRACTS||s->n_event>G4_EVENTS||s->hangar.credits<ACR_GEN1_CREDITS_BOTTOM||s->hangar.credits>ACR_GEN1_CREDITS_TOP||!hangar_ok(&s->hangar))return G4_INVALID;
    for(unsigned i=0;i<s->n_org;i++)if(!id_ok(s->org[i].id,G4_ID)||strcmp(s->org[i].id,p->org[i].id)||s->org[i].trust<-100||s->org[i].trust>100||s->org[i].political<-100||s->org[i].political>100)return G4_INVALID;
    for(unsigned i=0;i<s->n_region;i++)if(!id_ok(s->region[i].id,G4_ID)||strcmp(s->region[i].id,p->region[i].id)||!id_ok(s->region[i].controller,G4_ID)||org_ix(p,s->region[i].controller)<0)return G4_INVALID;
    unsigned pending=0, wins=0, losses=0, aborts=0;
    for(unsigned i=0;i<s->n_contract;i++){const g4_contract *c=&s->contract[i];if(c->id!=i+1||!id_ok(c->template_id,G4_ID)||c->status<G4_OFFERED||c->status>G4_WITHDRAWN||c->created>s->tick||!c->variant)return G4_INVALID;int j=job_ix(p,c->template_id);if(j<0)return G4_INVALID;g4_template expected=frozen_terms(p,(unsigned)j,c->created);if(!same_terms(&c->terms,&expected)||c->created<p->job[j].opens||c->created>=p->job[j].expires)return G4_INVALID;
        if(!terminal(c->status)&&c->facts.support)return G4_INVALID;
        if(c->consort[0]){if(!id_ok(c->consort,G4_ID)||strcmp(c->consort,p->consort_raven[j])||c->consort_fee!=p->consort_fee[j]||(!(c->status==G4_ACCEPTED||c->status==G4_IN_PROGRESS||terminal(c->status))))return G4_INVALID;}else if(c->consort_fee||c->facts.support)return G4_INVALID;
        if(c->status==G4_ACCEPTED||c->status==G4_IN_PROGRESS){if(s->pending!=c->id)return G4_INVALID;pending++;}
        if(c->status==G4_IN_PROGRESS||terminal(c->status)){if(!c->action||c->action>=s->next_action||c->price>9999999||c->native_map>254||!memchr(c->native_name,0,sizeof c->native_name)||!c->native_name[0])return G4_INVALID;for(unsigned k=0;k<i;k++)if(s->contract[k].action==c->action)return G4_INVALID;}else if(c->action)return G4_INVALID;
        int arena=is_arena(p,c->template_id);if(arena&&c->status==G4_OFFERED)return G4_INVALID;
        if(terminal(c->status)){if(!facts_ok(&c->facts)||c->facts.outcome!=c->status||!!c->consort[0]!=!!c->facts.support||(c->facts.support==G4_SUPPORT_WITHDREW&&c->status!=G4_ABORTED)||(c->facts.support==G4_SUPPORT_SURVIVED&&c->status==G4_ABORTED))return G4_INVALID;
            const g4_facts *f=&c->facts;const acr_gen1_mission_report *r=&c->report;int win=c->status==G4_SUCCEEDED;
            int paid=win; if(arena){for(unsigned k=0;k<i;k++)if(s->contract[k].status==G4_SUCCEEDED&&!strcmp(s->contract[k].template_id,c->template_id))paid=0;}
            if(r->success!=win||r->reward!=(paid?(int32_t)c->terms.reward:0)||r->addition!=(!arena&&win?(int32_t)f->addition:0)||r->ammo!=(arena?0:-(int32_t)f->ammo)||r->deduction!=(arena?0:-(int32_t)f->deduction)||r->repair!=(arena?0:-acr_gen1_mission_repair_cost((int32_t)f->ap_max,(int32_t)f->ap_left,(int32_t)c->price))||r->balance!=(int64_t)r->reward+r->addition+r->ammo+r->repair+r->deduction||r->credits<ACR_GEN1_CREDITS_BOTTOM||r->credits>ACR_GEN1_CREDITS_TOP||r->gift_paid||r->gift_booked)return G4_INVALID;
            if(!arena){wins+=c->status==G4_SUCCEEDED;losses+=c->status==G4_FAILED;aborts+=c->status==G4_ABORTED;}}
        if(c->status==G4_OFFERED&&s->tick>=c->terms.expires)return G4_INVALID;
        if(p->repeat_window[j]){for(unsigned k=i;k>0;k--){const g4_contract *prior=&s->contract[k-1];if(strcmp(prior->template_id,c->template_id))continue;uint64_t end=closed_at(s,prior);if(active(prior->status)||end==UINT64_MAX||end+p->repeat_cooldown[j]>c->created)return G4_INVALID;break;}}
    }
    if(pending!=(s->pending?1u:0u)||wins!=s->successes||losses!=s->failures||aborts!=s->aborts)return G4_INVALID;
    for(unsigned i=0;i<s->n_event;i++){const g4_event *e=&s->event[i];if(e->id!=i+1||e->tick>s->tick||(i&&e->tick<s->event[i-1].tick)||e->kind<G4_EV_OFFER||e->kind>G4_EV_PROTOTYPE||e->action>=s->next_action||e->instance>s->n_contract||!id_ok(e->subject,G4_ID)||!id_ok(e->actor,G4_ID)||(e->related[0]&&!id_ok(e->related,G4_ID)))return G4_INVALID;}
    unsigned char bound[G4_PRODUCTS]={0};
    for(unsigned i=0;i<s->n_event;i++){
        const g4_event *e=&s->event[i];
        if(e->kind==G4_EV_BINDING){
            int n=product_ix(p,e->subject);
            if(n<0||bound[n]++||e->tick||e->action||e->instance)return G4_INVALID;
            const g4_product_def *d=&p->product[n];
            if(!d->family[0]||strcmp(e->actor,d->manufacturer)||strcmp(e->related,d->family)||
               e->before!=(int)d->category||e->after!=(int)d->part)return G4_INVALID;
        }
        if(e->kind==G4_EV_AGREEMENT_PAY){
            const g4_product_def *d=rider(p,e->subject);
            if(d&&!awarded(s,d,i)&&(i+1==s->n_event||s->event[i+1].kind!=G4_EV_PROTOTYPE))return G4_INVALID;
        }
        if(e->kind==G4_EV_PROTOTYPE){
            if(!i||s->event[i-1].kind!=G4_EV_AGREEMENT_PAY)return G4_INVALID;
            const g4_event *pay=&s->event[i-1];
            const g4_product_def *d=rider(p,pay->subject);
            if(!d||awarded(s,d,i)||strcmp(d->award,e->subject)||strcmp(d->manufacturer,e->actor)||
               strcmp(e->related,d->id)||e->action!=pay->action||e->instance!=pay->instance||
               e->tick!=pay->tick||e->before<0||e->before>ACR_GEN1_OWN_MAX||
               e->after!=(e->before?e->before:1))return G4_INVALID;
        }
    }
    for(unsigned i=0;i<p->products;i++)if(p->product[i].family[0]&&!bound[i])return G4_INVALID;
    unsigned endings=0;unsigned char fired[G4_RULES]={0}, actor_receipts[G4_CONTRACTS]={0};
    unsigned char obligation[G4_CONTRACTS]={0}, payment[G4_CONTRACTS]={0}, support_result[G4_CONTRACTS]={0}, support_fee[G4_CONTRACTS]={0};
    for(unsigned i=0;i<s->n_event;i++){
        const g4_event *e=&s->event[i];
        if(e->kind==G4_EV_CONSORT_RESULT||e->kind==G4_EV_CONSORT_FEE){
            if(!e->instance||!e->action)return G4_INVALID;
            const g4_contract *c=&s->contract[e->instance-1];
            if(!terminal(c->status)||c->action!=e->action||!c->consort[0]||strcmp(c->consort,e->subject)||strcmp(c->template_id,e->actor))return G4_INVALID;
            if(e->kind==G4_EV_CONSORT_RESULT){if(support_result[e->instance-1]++||e->before||e->after!=(int32_t)c->facts.support)return G4_INVALID;uint32_t fate=G4_RAVEN_ACTIVE;for(unsigned k=0;k<i;k++)if(s->event[k].kind==G4_EV_RAVEN_FATE&&!strcmp(s->event[k].subject,e->subject))fate=(uint32_t)s->event[k].after;if(fate!=G4_RAVEN_ACTIVE)return G4_INVALID;}
            else if(support_fee[e->instance-1]++||!support_result[e->instance-1]||e->before<0||e->before>ACR_GEN1_CREDITS_TOP||e->after<0||(int64_t)e->before-e->after!=c->consort_fee)return G4_INVALID;
        }else if(e->kind==G4_EV_AGREEMENT){int a=agreement_ix(p,e->subject);if(a<0||e->instance||!e->action||strcmp(e->actor,p->job[job_ix(p,p->agreement[a].job)].employer)||e->before!=(int32_t)agreement_at(s,e->subject,i)||!((e->before==G4_AGREEMENT_AVAILABLE&&e->after==G4_AGREEMENT_ACTIVE)||(e->before==G4_AGREEMENT_ACTIVE&&e->after==G4_AGREEMENT_ENDED)))return G4_INVALID;}
        else if(e->kind==G4_EV_AGREEMENT_RESULT||e->kind==G4_EV_AGREEMENT_PAY){int a=agreement_ix(p,e->subject);if(a<0||!e->instance||!e->action||agreement_at(s,e->subject,i)!=G4_AGREEMENT_ACTIVE)return G4_INVALID;const g4_contract *c=&s->contract[e->instance-1];const g4_agreement_def *d=&p->agreement[a];if(strcmp(c->template_id,d->job)||strcmp(e->actor,c->terms.employer)||(!terminal(c->status)&&c->status!=G4_EXPIRED)||(terminal(c->status)&&c->action!=e->action))return G4_INVALID;
            if(e->kind==G4_EV_AGREEMENT_RESULT){if(obligation[e->instance-1]++||e->before||e->after!=(int32_t)c->status)return G4_INVALID;}
            else{int64_t want=(int64_t)c->report.credits+d->bonus;if(want>ACR_GEN1_CREDITS_TOP)want=ACR_GEN1_CREDITS_TOP;if(c->status!=G4_SUCCEEDED||!obligation[e->instance-1]||payment[e->instance-1]++||e->before!=c->report.credits||e->after!=want)return G4_INVALID;}}
        else if(e->kind==G4_EV_PRODUCT){int a=product_ix(p,e->subject),ix=rule_ix(p,e->actor);if(a<0||ix<0||!fired[ix]||e->instance||strcmp(e->related,p->product[a].manufacturer)||e->before!=product_at(s,&p->product[a],i)||e->after==e->before)return G4_INVALID;int found=0;for(unsigned j=0;j<p->rule[ix].n_effect;j++){const g4_rule_term *t=&p->rule[ix].effect[j];if(t->op==G4_EFFECT_PRODUCT&&!strcmp(t->subject,e->subject)&&t->number==e->after)found=1;}if(!found)return G4_INVALID;}
        else if(e->kind==G4_EV_MESSAGE_READ){if(e->before<1||(uint32_t)e->before>=e->id||e->after!=1||!g4_message_kind(s,p,(uint32_t)e->before)||strcmp(e->actor,s->profile)||strcmp(e->subject,s->event[e->before-1].subject))return G4_INVALID;for(unsigned k=0;k<i;k++)if(s->event[k].kind==G4_EV_MESSAGE_READ&&s->event[k].before==e->before)return G4_INVALID;}
        else if(e->kind==G4_EV_ARENA_RESULT||e->kind==G4_EV_RAVEN_FIELD||e->kind==G4_EV_RAVEN_WORK){
            if(!e->instance||raven_ix(p,e->subject)<0||actor_receipts[e->instance-1]++)return G4_INVALID;
            const g4_contract *c=&s->contract[e->instance-1];
            uint32_t fate=G4_RAVEN_ACTIVE;for(unsigned k=0;k<i;k++)if(s->event[k].kind==G4_EV_RAVEN_FATE&&!strcmp(s->event[k].subject,e->subject))fate=(uint32_t)s->event[k].after;if(fate!=G4_RAVEN_ACTIVE)return G4_INVALID;
            if(e->kind==G4_EV_RAVEN_WORK){if(c->status!=G4_RESOLVED_ELSEWHERE||e->after!=G4_RESOLVED_ELSEWHERE||strcmp(e->actor,c->terms.employer)||strcmp(p->raven[raven_ix(p,e->subject)].affiliation,e->actor))return G4_INVALID;}
            else if(!terminal(c->status)||e->after!=(int32_t)c->status||e->action!=c->action||strcmp(e->actor,c->template_id)||strcmp(e->subject,g4_activity_raven(p,c->template_id,e->kind==G4_EV_ARENA_RESULT)))return G4_INVALID;
        }
        else if(e->kind==G4_EV_RULE){int ix=rule_ix(p,e->subject);if(ix<0||fired[ix]++)return G4_INVALID;}
        else if((e->kind>=G4_EV_FLAG&&e->kind<=G4_EV_NOTICE)||e->kind==G4_EV_RAVEN_FATE){int ix=rule_ix(p,e->actor);if(ix<0||!fired[ix])return G4_INVALID;
            uint32_t op=e->kind==G4_EV_FLAG?G4_EFFECT_FLAG:e->kind==G4_EV_PHASE?G4_EFFECT_PHASE:e->kind==G4_EV_ENDING?G4_EFFECT_ENDING:e->kind==G4_EV_POLITICAL?G4_EFFECT_POLITICAL:e->kind==G4_EV_RAVEN_FATE?G4_EFFECT_RAVEN_FATE:G4_EFFECT_NOTICE;
            int found=0;for(unsigned j=0;j<p->rule[ix].n_effect;j++)if(p->rule[ix].effect[j].op==op&&!strcmp(p->rule[ix].effect[j].subject,e->subject))found=1;
            if(!found||(e->kind==G4_EV_ENDING&&++endings>1))return G4_INVALID;
            if(e->kind==G4_EV_RAVEN_FATE){uint32_t old=G4_RAVEN_ACTIVE;for(unsigned k=0;k<i;k++)if(s->event[k].kind==G4_EV_RAVEN_FATE&&!strcmp(s->event[k].subject,e->subject))old=(uint32_t)s->event[k].after;if(e->before!=(int32_t)old||!fate_transition(old,(uint32_t)e->after))return G4_INVALID;int match=0;for(unsigned j=0;j<p->rule[ix].n_effect;j++)if(p->rule[ix].effect[j].op==op&&!strcmp(p->rule[ix].effect[j].subject,e->subject)&&p->rule[ix].effect[j].number==e->after)match=1;if(!match)return G4_INVALID;}
        }
    }
    for(unsigned i=0;i<s->n_contract;i++)if(terminal(s->contract[i].status)&&(is_arena(p,s->contract[i].template_id)||*g4_activity_raven(p,s->contract[i].template_id,0))&&!actor_receipts[i])return G4_INVALID;
    for(unsigned i=0;i<s->n_contract;i++){const g4_contract *c=&s->contract[i];if(terminal(c->status)&&c->consort[0]&&(!support_result[i]||!support_fee[i]))return G4_INVALID;if(agreement_job(p,c->template_id)>=0&&(terminal(c->status)||c->status==G4_EXPIRED)&&(!obligation[i]||(c->status==G4_SUCCEEDED&&!payment[i])))return G4_INVALID;}
    return G4_OK;
}
static g4_status commit(g4_state *dst,g4_state *tmp,const g4_pack *p,g4_persist save,void *ctx){g4_status r=g4_state_validate(p,tmp);if(r==G4_OK&&save&&!save(tmp,ctx))r=G4_IO;if(r==G4_OK)*dst=*tmp;free(tmp);return r;}
static g4_state *stage(const g4_state *s){g4_state *t=malloc(sizeof *t);if(t)*t=*s;return t;}
static g4_status begin(g4_state *s,const g4_pack *p,uint32_t rev,g4_state **t){g4_status r=g4_state_validate(p,s);if(r!=G4_OK)return r;if(rev!=s->revision)return G4_STALE;if(s->revision==UINT32_MAX)return G4_CAPACITY;*t=stage(s);if(!*t)return G4_CAPACITY;(*t)->revision++;return G4_OK;}
#define FAIL_STAGE(t,r) do{free(t);return (r);}while(0)
g4_status g4_new(g4_state *s,const g4_pack *p,const char *profile,uint32_t seed,const acr_gen1_hangar *h,g4_persist save,void *ctx){
    if(!s||!h||!profile||!id_ok(profile,G4_ID)||g4_pack_validate(p,NULL)!=G4_OK)return G4_INVALID;
    g4_state *t=calloc(1,sizeof *t);if(!t)return G4_CAPACITY;
    strcpy(t->campaign,p->id);strcpy(t->profile,profile);t->schema=G4_SCHEMA;t->version=p->version;t->rng=seed?seed:1;t->revision=t->next_action=1;t->hangar=*h;t->n_org=p->orgs;t->n_region=p->regions;
    for(unsigned i=0;i<p->orgs;i++)strcpy(t->org[i].id,p->org[i].id);
    for(unsigned i=0;i<p->regions;i++){strcpy(t->region[i].id,p->region[i].id);strcpy(t->region[i].controller,p->region[i].owner);}
    for(unsigned i=0;i<p->products;i++){
        const g4_product_def *d=&p->product[i];
        if(!d->family[0])continue;
        if(!event(t,G4_EV_BINDING,0,0,d->id,d->manufacturer,(int)d->category,(int)d->part))FAIL_STAGE(t,G4_CAPACITY);
        strcpy(t->event[t->n_event-1].related,d->family);
    }
    if(!resolve_rules(t,p,0))FAIL_STAGE(t,G4_CAPACITY);
    return commit(s,t,p,save,ctx);
}
const char *g4_consort_quote(const g4_state *s,const g4_pack *p,uint32_t instance,uint32_t *fee,int *available){
    if(fee)*fee=0;
    if(available)*available=0;
    if(!s||!p||!instance||instance>s->n_contract)return NULL;
    const g4_contract *c=&s->contract[instance-1];int j=job_ix(p,c->template_id);if(j<0||!p->consort_raven[j][0])return NULL;
    if(fee)*fee=p->consort_fee[j];
    if(available)*available=c->status==G4_OFFERED&&!s->pending&&s->tick>=c->terms.opens&&s->tick<c->terms.expires&&eligible(s,p,(unsigned)j)&&s->hangar.credits>=(int32_t)p->consort_fee[j]&&raven_fate(s,p->consort_raven[j])==G4_RAVEN_ACTIVE;
    return p->consort_raven[j];
}
int32_t g4_consort_payment(const g4_state *s,uint32_t instance){if(s&&instance)for(unsigned i=0;i<s->n_event;i++)if(s->event[i].kind==G4_EV_CONSORT_FEE&&s->event[i].instance==instance)return s->event[i].before-s->event[i].after;return 0;}
g4_status g4_accept(g4_state *s,const g4_pack *p,uint32_t id,uint32_t rev,g4_persist save,void *ctx){return g4_accept_with_consort(s,p,id,rev,0,save,ctx);}
g4_status g4_accept_with_consort(g4_state *s,const g4_pack *p,uint32_t id,uint32_t rev,int hire,g4_persist save,void *ctx){g4_state *t;g4_status r=begin(s,p,rev,&t);if(r!=G4_OK)return r;if(t->pending)FAIL_STAGE(t,G4_BUSY);g4_contract *c=contract(t,id);if(!c||c->status!=G4_OFFERED||!eligible(t,p,(unsigned)job_ix(p,c->template_id))||t->tick<c->terms.opens||t->tick>=c->terms.expires)FAIL_STAGE(t,G4_UNAVAILABLE);if(hire){int available=0;uint32_t fee=0;const char *raven=g4_consort_quote(t,p,id,&fee,&available);if(hire!=1||!raven||!available)FAIL_STAGE(t,G4_UNAVAILABLE);strcpy(c->consort,raven);c->consort_fee=fee;}c->status=G4_ACCEPTED;t->pending=id;if(!event(t,G4_EV_ACCEPT,0,id,c->template_id,c->terms.employer,G4_OFFERED,G4_ACCEPTED))FAIL_STAGE(t,G4_CAPACITY);return commit(s,t,p,save,ctx);}
g4_status g4_arena_prepare(g4_state *s,const g4_pack *p,const char *id,uint32_t rev,int assets_ready,g4_persist save,void *ctx){
    g4_state *t;g4_status r=begin(s,p,rev,&t);if(r!=G4_OK)return r;if(t->pending)FAIL_STAGE(t,G4_BUSY);const g4_template *def=g4_arena_quote(t,p,id,NULL);if(!def||!assets_ready)FAIL_STAGE(t,G4_UNAVAILABLE);if(t->n_contract>=G4_CONTRACTS)FAIL_STAGE(t,G4_CAPACITY);
    g4_contract *c=&t->contract[t->n_contract];memset(c,0,sizeof *c);c->id=++t->n_contract;c->created=t->tick;c->variant=roll(t);c->terms=*def;strcpy(c->template_id,def->id);c->status=G4_ACCEPTED;t->pending=c->id;
    if(!event(t,G4_EV_ACCEPT,0,c->id,c->template_id,id,0,G4_ACCEPTED))FAIL_STAGE(t,G4_CAPACITY);
    return commit(s,t,p,save,ctx);
}
g4_status g4_cancel(g4_state *s,const g4_pack *p,uint32_t rev,g4_persist save,void *ctx){g4_state *t;g4_status r=begin(s,p,rev,&t);if(r!=G4_OK)return r;g4_contract *c=contract(t,t->pending);if(!c||c->status!=G4_ACCEPTED)FAIL_STAGE(t,G4_BUSY);c->status=is_arena(p,c->template_id)?G4_WITHDRAWN:G4_OFFERED;c->consort[0]=0;c->consort_fee=0;t->pending=0;if(!event(t,G4_EV_CANCEL,0,c->id,c->template_id,c->terms.employer,G4_ACCEPTED,(int32_t)c->status))FAIL_STAGE(t,G4_CAPACITY);return commit(s,t,p,save,ctx);}
static int award_ready(const g4_state *s,const g4_pack *p,const acr_gen1_catalog *cat,const char *job){
    int a=agreement_job(p,job);
    const g4_product_def *d=a<0?NULL:rider(p,p->agreement[a].id);
    return !d||awarded(s,d,s->n_event)||compatible(d,cat);
}
g4_status g4_launch(g4_state *s,const g4_pack *p,uint32_t rev,const acr_gen1_catalog *cat,const acr_gen1_mission_list *l,int assets_ready,g4_persist save,void *ctx){g4_state *t;g4_status r=begin(s,p,rev,&t);if(r!=G4_OK)return r;g4_contract *c=contract(t,t->pending);if(!c||c->status!=G4_ACCEPTED)FAIL_STAGE(t,G4_BUSY);const acr_gen1_mission_info *m=mission(l,c->terms.mission);if(!cat||!m||!m->custom||!m->playable||!assets_ready||!award_ready(t,p,cat,c->template_id)||!bindings_ok(p,l)||acr_gen1_sortie_from_fail(acr_gen1_garage_check(&t->hangar,cat,NULL))!=ACR_GEN1_SORTIE_OK)FAIL_STAGE(t,G4_UNAVAILABLE);if(c->consort[0]&&(raven_fate(t,c->consort)!=G4_RAVEN_ACTIVE||t->hangar.credits<(int32_t)c->consort_fee))FAIL_STAGE(t,G4_UNAVAILABLE);int32_t price=acr_gen1_mission_ac_price(&t->hangar,cat);if(price<0||price>9999999||m->map<0||m->map>254||!memchr(m->name,0,sizeof m->name)||!m->name[0]||t->next_action==UINT32_MAX)FAIL_STAGE(t,G4_CAPACITY);c->price=(uint32_t)price;c->native_map=(uint32_t)m->map;strcpy(c->native_name,m->name);c->action=t->next_action++;c->status=G4_IN_PROGRESS;if(!event(t,G4_EV_LAUNCH,c->action,c->id,c->template_id,c->terms.employer,G4_ACCEPTED,G4_IN_PROGRESS))FAIL_STAGE(t,G4_CAPACITY);return commit(s,t,p,save,ctx);}
g4_status g4_pending_plan(const g4_state *s,g4_launch_plan *plan){
    if(!s||!plan||!s->pending||s->pending>s->n_contract)return G4_UNAVAILABLE;
    const g4_contract *c=&s->contract[s->pending-1];if(c->status!=G4_IN_PROGRESS)return G4_BUSY;
    memset(plan,0,sizeof *plan);plan->action=c->action;plan->instance=c->id;plan->seed=c->variant;plan->map=c->native_map;plan->duration=c->terms.duration;plan->reward=c->terms.reward;plan->price=c->price;
    strcpy(plan->mission,c->terms.mission);strcpy(plan->name,c->native_name);plan->build=s->hangar;strcpy(plan->consort,c->consort);plan->consort_fee=c->consort_fee;return G4_OK;
}
g4_status g4_technical_rollback(g4_state *s,const g4_pack *p,uint32_t rev,uint32_t action,g4_persist save,void *ctx){
    g4_state *t;g4_status r=begin(s,p,rev,&t);if(r!=G4_OK)return r;
    g4_contract *c=contract(t,t->pending);if(!c||c->status!=G4_IN_PROGRESS||c->action!=action)FAIL_STAGE(t,G4_UNAVAILABLE);
    c->status=is_arena(p,c->template_id)?G4_WITHDRAWN:G4_OFFERED;c->action=0;c->price=0;c->native_map=0;memset(c->native_name,0,sizeof c->native_name);c->consort[0]=0;c->consort_fee=0;t->pending=0;
    if(!event(t,G4_EV_TECH_ROLLBACK,action,c->id,c->template_id,c->terms.employer,G4_IN_PROGRESS,(int32_t)c->status))FAIL_STAGE(t,G4_CAPACITY);
    return commit(s,t,p,save,ctx);
}
g4_status g4_submit(g4_state *s,const g4_pack *p,uint32_t action,const g4_facts *f,acr_gen1_mission_report *report,g4_persist save,void *ctx){
    if(g4_state_validate(p,s)!=G4_OK||!action||!facts_ok(f))return G4_INVALID;
    for(unsigned i=0;i<s->n_contract;i++){const g4_contract *c=&s->contract[i];if(c->action==action&&terminal(c->status)){if(c->facts.outcome!=f->outcome||c->facts.ap_left!=f->ap_left||c->facts.ap_max!=f->ap_max||c->facts.ammo!=f->ammo||c->facts.addition!=f->addition||c->facts.deduction!=f->deduction||c->facts.support!=f->support)return G4_CONFLICT;if(report)*report=c->report;return G4_OK;}}
    g4_state *t;g4_status r=begin(s,p,s->revision,&t);if(r!=G4_OK)return r;g4_contract *c=contract(t,t->pending);if(!c||c->action!=action||c->status!=G4_IN_PROGRESS)FAIL_STAGE(t,G4_UNAVAILABLE);
    if(!!c->consort[0]!=!!f->support||(f->support==G4_SUPPORT_WITHDREW&&f->outcome!=G4_ABORTED)||(f->support==G4_SUPPORT_SURVIVED&&f->outcome==G4_ABORTED))FAIL_STAGE(t,G4_CONFLICT);
    if(c->consort[0]){if(t->hangar.credits<(int32_t)c->consort_fee||raven_fate(t,c->consort)!=G4_RAVEN_ACTIVE)FAIL_STAGE(t,G4_UNAVAILABLE);int32_t before=t->hangar.credits;t->hangar.credits-=(int32_t)c->consort_fee;
        if(!event(t,G4_EV_CONSORT_RESULT,action,c->id,c->consort,c->template_id,0,(int32_t)f->support)||!event(t,G4_EV_CONSORT_FEE,action,c->id,c->consort,c->template_id,before,t->hangar.credits))FAIL_STAGE(t,G4_CAPACITY);}
    int win=f->outcome==G4_SUCCEEDED;
    const char *raven=g4_activity_raven(p,c->template_id,1);
    if(*raven){
        g4_raven_view v;raven_stats(t,raven,&v);if(v.fate!=G4_RAVEN_ACTIVE)FAIL_STAGE(t,G4_UNAVAILABLE);
        acr_gen1_mission_settle(&t->hangar,&c->report,win,v.wins?0:(int32_t)c->terms.reward,0,0,0,0);c->facts=*f;c->status=f->outcome;t->pending=0;
        if(!event(t,G4_EV_ARENA_RESULT,action,c->id,raven,c->template_id,0,(int32_t)c->status)||!advance(t,p,c->terms.duration,action))FAIL_STAGE(t,G4_CAPACITY);
        acr_gen1_mission_report receipt=c->report;r=commit(s,t,p,save,ctx);if(r==G4_OK&&report)*report=receipt;return r;
    }
    int32_t repair=acr_gen1_mission_repair_cost((int32_t)f->ap_max,(int32_t)f->ap_left,(int32_t)c->price);
    acr_gen1_mission_settle(&t->hangar,&c->report,win,(int32_t)c->terms.reward,(int32_t)f->addition,(int32_t)f->ammo,repair,(int32_t)f->deduction);c->facts=*f;c->status=f->outcome;t->pending=0;t->successes+=win;t->failures+=f->outcome==G4_FAILED;t->aborts+=f->outcome==G4_ABORTED;
    g4_org *o=&t->org[org_ix(p,c->terms.employer)];int32_t old=o->trust;o->trust+=win?c->terms.trust_success:f->outcome==G4_ABORTED?c->terms.trust_abort:c->terms.trust_failure;if(o->trust>100)o->trust=100;if(o->trust< -100)o->trust=-100;
    const char *field=g4_activity_raven(p,c->template_id,0);if(*field&&!event(t,G4_EV_RAVEN_FIELD,action,c->id,field,c->template_id,0,(int32_t)c->status))FAIL_STAGE(t,G4_CAPACITY);
    if(!event(t,G4_EV_RESULT,action,c->id,c->template_id,c->terms.employer,G4_IN_PROGRESS,(int32_t)c->status)||!event(t,G4_EV_TRUST,action,c->id,o->id,o->id,old,o->trust)||(win&&!control(t,p,c,action))||(win&&!close_op(t,c,action))||!agreement_result(t,p,c,action)||!advance(t,p,c->terms.duration,action))FAIL_STAGE(t,G4_CAPACITY);
    acr_gen1_mission_report receipt=c->report;r=commit(s,t,p,save,ctx);if(r==G4_OK&&report)*report=receipt;return r;
}
g4_status g4_garage(g4_state *s,const g4_pack *p,uint32_t rev,const acr_gen1_catalog *cat,g4_garage_command cmd,unsigned target,unsigned index,acr_gen1_result *native,g4_persist save,void *ctx){
    g4_state *t;g4_status status=begin(s,p,rev,&t);if(status!=G4_OK)return status;
    if(t->pending)FAIL_STAGE(t,G4_BUSY);
    if(!cat)FAIL_STAGE(t,G4_INVALID);
    acr_gen1_result r;int32_t credits=t->hangar.credits;
    switch(cmd){
    case G4_BUY:case G4_SELL:
        if(target>=ACR_GEN1_CAT_COUNT||index>=ACR_GEN1_PART_MAX)FAIL_STAGE(t,G4_INVALID);
        if(product_part(p,target,index)>=0){
            if(cmd==G4_BUY&&!g4_market_offers(t,p,cat,target,index)){if(native)*native=ACR_GEN1_NOT_IN_SHOP;FAIL_STAGE(t,G4_UNAVAILABLE);}
            /* Imported catalogue is immutable; released products override legacy stock policy only for this purchase. */
            acr_gen1_catalog *local=malloc(sizeof *local);if(!local)FAIL_STAGE(t,G4_CAPACITY);*local=*cat;
            local->part[target][index].for_sale=1;
            local->part[target][index].price=g4_quote(t,p,cat,target,index,cmd==G4_SELL);
            local->sell_percent=100;
            r=cmd==G4_BUY?acr_gen1_shop_buy(&t->hangar,local,(acr_gen1_category)target,index)
                         :acr_gen1_shop_sell(&t->hangar,local,(acr_gen1_category)target,index);
            free(local);
        }else r=cmd==G4_BUY?acr_gen1_shop_buy(&t->hangar,cat,(acr_gen1_category)target,index):acr_gen1_shop_sell(&t->hangar,cat,(acr_gen1_category)target,index);break;
    case G4_FIT:
        if(target>=ACR_GEN1_SLOT_COUNT||(index>=ACR_GEN1_PART_MAX&&index!=ACR_GEN1_NO_PART))FAIL_STAGE(t,G4_INVALID);
        r=acr_gen1_garage_fit(&t->hangar,cat,(acr_gen1_slot)target,index,NULL);break;
    case G4_OPTION_ON:case G4_OPTION_OFF:
        if(index>=ACR_GEN1_OPTION_MAX)FAIL_STAGE(t,G4_INVALID);
        r=acr_gen1_garage_option(&t->hangar,cat,index,cmd==G4_OPTION_ON);break;
    default: FAIL_STAGE(t,G4_INVALID);
    }
    if(native)*native=r;
    if(r!=ACR_GEN1_OK)FAIL_STAGE(t,G4_UNAVAILABLE);
    if(t->hangar.credits>ACR_GEN1_CREDITS_TOP)t->hangar.credits=ACR_GEN1_CREDITS_TOP;
    char part[G4_ID];snprintf(part,sizeof part,"native.part.%u.%u.%u",(unsigned)cmd,target,index);
    if(t->next_action==UINT32_MAX)FAIL_STAGE(t,G4_CAPACITY);
    uint32_t action=t->next_action++;
    if(!event(t,G4_EV_GARAGE,action,0,part,t->profile,credits,t->hangar.credits)||!resolve_rules(t,p,action))FAIL_STAGE(t,G4_CAPACITY);
    return commit(s,t,p,save,ctx);
}
int g4_message_kind(const g4_state *s,const g4_pack *p,uint32_t id){
    if(!s||!p||!id||id>s->n_event)return 0;
    const g4_event *e=&s->event[id-1];switch(e->kind){
    case G4_EV_OFFER:{int i=job_ix(p,e->subject);return i>=0&&(p->job[i].trust_min||p->gate[i][0]||p->license_min[i]>1||agreement_job(p,e->subject)>=0)?2:0;}
    case G4_EV_PROTOTYPE:case G4_EV_CONSORT_RESULT:case G4_EV_NOTICE:case G4_EV_AGREEMENT:case G4_EV_AGREEMENT_RESULT:return 2;
    case G4_EV_CONTROL:case G4_EV_NPC:case G4_EV_PHASE:case G4_EV_ENDING:case G4_EV_RAVEN_FATE:case G4_EV_PRODUCT:return 1;
    default:return 0;}
}
int g4_message_read(const g4_state *s,uint32_t id){if(!s||!id||id>s->n_event)return 0;for(unsigned i=0;i<s->n_event;i++)if(s->event[i].kind==G4_EV_MESSAGE_READ&&s->event[i].before==(int32_t)id)return 1;return 0;}
uint32_t g4_message_offer(const g4_state *s,const g4_pack *p,uint32_t id){if(g4_message_kind(s,p,id)!=2)return 0;const g4_event *e=&s->event[id-1];if(e->kind!=G4_EV_OFFER||!e->instance||e->instance>s->n_contract)return 0;const g4_contract *c=&s->contract[e->instance-1];int i=job_ix(p,c->template_id);return c->status==G4_OFFERED&&s->tick<c->terms.expires&&i>=0&&eligible(s,p,(unsigned)i)?c->id:0;}
g4_status g4_read_message(g4_state *s,const g4_pack *p,uint32_t id,uint32_t rev,g4_persist save,void *ctx){g4_state *t;g4_status r=begin(s,p,rev,&t);if(r!=G4_OK)return r;if(t->pending)FAIL_STAGE(t,G4_BUSY);if(!g4_message_kind(t,p,id))FAIL_STAGE(t,G4_INVALID);if(g4_message_read(t,id))FAIL_STAGE(t,G4_OK);if(!event(t,G4_EV_MESSAGE_READ,0,0,t->event[id-1].subject,t->profile,(int32_t)id,1))FAIL_STAGE(t,G4_CAPACITY);return commit(s,t,p,save,ctx);}
g4_status g4_agreement_change(g4_state *s,const g4_pack *p,const char *id,uint32_t rev,int enroll,g4_persist save,void *ctx){
    g4_state *t;g4_status r=begin(s,p,rev,&t);if(r!=G4_OK)return r;if(t->pending)FAIL_STAGE(t,G4_BUSY);int a=id?agreement_ix(p,id):-1;if(a<0||(enroll!=0&&enroll!=1))FAIL_STAGE(t,G4_INVALID);
    const g4_agreement_def *d=&p->agreement[a];uint32_t old=agreement_at(t,id,t->n_event);if(enroll?!g4_agreement_eligible(t,p,id):old!=G4_AGREEMENT_ACTIVE)FAIL_STAGE(t,G4_UNAVAILABLE);
    if(t->next_action==UINT32_MAX)FAIL_STAGE(t,G4_CAPACITY);
    uint32_t action=t->next_action++;const char *employer=p->job[job_ix(p,d->job)].employer;
    if(!event(t,G4_EV_AGREEMENT,action,0,id,employer,(int32_t)old,enroll?G4_AGREEMENT_ACTIVE:G4_AGREEMENT_ENDED)||!resolve_rules(t,p,action))FAIL_STAGE(t,G4_CAPACITY);
    return commit(s,t,p,save,ctx);
}
g4_status g4_wait(g4_state *s,const g4_pack *p,uint32_t rev,g4_persist save,void *ctx){g4_state *t;g4_status r=begin(s,p,rev,&t);if(r!=G4_OK)return r;if(t->pending)FAIL_STAGE(t,G4_BUSY);if(t->next_action==UINT32_MAX)FAIL_STAGE(t,G4_CAPACITY);uint32_t a=t->next_action++;if(!advance(t,p,1,a))FAIL_STAGE(t,G4_CAPACITY);return commit(s,t,p,save,ctx);}
g4_status g4_native_facts(const acr_gen1_battle *b,int time_up,int aborted,uint32_t addition,uint32_t deduction,g4_facts *out){if(!b||!out||b->count<1||b->f[0].ap_max<=0)return G4_INVALID;int result=acr_gen1_battle_result(b,time_up);if(!aborted&&!result)return G4_UNAVAILABLE;int32_t ammo=acr_gen1_mission_ammo_cost(&b->f[0]);if(ammo<0)return G4_INVALID;g4_facts f={aborted?G4_ABORTED:result==1?G4_SUCCEEDED:G4_FAILED,(uint32_t)(b->f[0].ap>0?b->f[0].ap:0),(uint32_t)b->f[0].ap_max,(uint32_t)ammo,addition,deduction,0};if(!facts_ok(&f))return G4_INVALID;*out=f;return G4_OK;}

/* Host is responsible for binding this battle to the launched action ID;
 * reject mismatched mission spec/map and never treat engine-open as defeat. */
g4_status g4_native_action_facts(const g4_state *s,const g4_pack *p,uint32_t action,const acr_gen1_battle *b,int time_up,int aborted,uint32_t addition,uint32_t deduction,g4_facts *out){
    if(!out||g4_state_validate(p,s)!=G4_OK||!b||!action||!b->mission.spec||!b->mission.run.on||!b->mission.spec->ours)return G4_INVALID;
    const g4_contract *c=NULL;for(unsigned i=0;i<s->n_contract;i++)if(s->contract[i].action==action)c=&s->contract[i];
    if(!c||b->mission.spec->slot!=c->native_map||strncmp(b->mission.spec->name,c->native_name,sizeof c->native_name))return G4_CONFLICT;
    if((*g4_activity_raven(p,c->template_id,1)||*g4_activity_raven(p,c->template_id,0))&&(b->count!=2||acr_gen1_battle_team(b,0)!=0||acr_gen1_battle_team(b,1)!=1))return G4_CONFLICT;
    g4_status r=g4_native_facts(b,time_up,aborted,addition,deduction,out);if(r!=G4_OK)return r;
    int j=job_ix(p,c->template_id);if(j<0)return G4_CONFLICT;
    if(c->consort[0]){if(b->count!=2||acr_gen1_battle_team(b,0)!=0||acr_gen1_battle_team(b,1)!=0||!b->mission.player_required||b->f[1].ap_max<=0)return G4_CONFLICT;out->support=b->f[1].ap<=0?G4_SUPPORT_DOWNED:aborted?G4_SUPPORT_WITHDREW:G4_SUPPORT_SURVIVED;}
    else if(p->consort_raven[j][0]&&(b->count!=1||b->mission.player_required))return G4_CONFLICT;
    return G4_OK;
}
g4_status g4_submit_native(g4_state *s,const g4_pack *p,uint32_t action,const acr_gen1_battle *b,int time_up,int aborted,uint32_t addition,uint32_t deduction,acr_gen1_mission_report *receipt,g4_persist save,void *ctx){
    g4_facts f;g4_status r=g4_native_action_facts(s,p,action,b,time_up,aborted,addition,deduction,&f);if(r!=G4_OK)return r;return g4_submit(s,p,action,&f,receipt,save,ctx);
}
