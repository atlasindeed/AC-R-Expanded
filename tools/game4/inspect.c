/* Read-only campaign save inspection for reproducible native QA. */
#include "acr_game4_store.h"
#include <stdio.h>
#include <string.h>
static g4_pack pack;
static g4_state state;
static char text[65537];
int main(int argc,char **argv){
    if(argc!=3){fprintf(stderr,"usage: acr-game4-inspect <pack.g4> <profile.g4save>\n");return 2;}
    FILE *f=fopen(argv[1],"rb");if(!f){perror(argv[1]);return 2;}
    size_t n=fread(text,1,sizeof text-1,f);int bad=ferror(f)||fgetc(f)!=EOF||memchr(text,0,n)!=NULL;fclose(f);if(bad)return 2;
    char err[128];if(g4_pack_read(&pack,text,err,sizeof err)!=G4_OK){fprintf(stderr,"%s\n",err);return 1;}
    g4_store store={&pack,argv[2],G4_OK};g4_status r=g4_store_load(&store,0,&state);if(r!=G4_OK){fprintf(stderr,"load status %d\n",r);return 1;}
    printf("campaign=%s profile=%s schema=%u tick=%u revision=%u credits=%d pending=%u wins=%u failures=%u aborts=%u\n",state.campaign,state.profile,state.schema,state.tick,state.revision,state.hangar.credits,state.pending,state.successes,state.failures,state.aborts);
    printf("phase=%s ending=%s\n",g4_phase(&state),g4_ending(&state));
    for(unsigned i=0;i<state.n_region;i++)printf("region %s controller=%s\n",state.region[i].id,state.region[i].controller);
    for(unsigned i=0;i<state.n_org;i++)printf("org %s trust=%d political=%d\n",state.org[i].id,state.org[i].trust,state.org[i].political);
    printf("arena rank=%u license=%u credentials=%u\n",g4_arena_rank(&state,&pack),g4_license(&state,&pack),g4_qualifications(&state,&pack,NULL));
    for(unsigned i=0;i<pack.agreements;i++){g4_agreement_view v;g4_agreement_get(&state,&pack,pack.agreement[i].id,&v);printf("agreement %s status=%u fulfilled=%u breaches=%u offer=%u due=%u\n",pack.agreement[i].id,v.status,v.fulfilled,v.breaches,v.offer,v.due);}
    for(unsigned i=0;i<pack.products;i++)printf("product %s manufacturer=%s available=%d owned=%u\n",pack.product[i].id,pack.product[i].manufacturer,g4_product_available(&state,&pack,pack.product[i].id),state.hangar.owned[pack.product[i].category][pack.product[i].part]);
    for(unsigned i=0;i<pack.products;i++){
        const g4_product_def *d=&pack.product[i];
        if(!d->family[0])continue;
        printf("equipment %s family=%s fitted=%u interval=%u sponsor=%s discount=%u\n",
            d->id,d->family,acr_gen1_fitted_copies(&state.hangar,(acr_gen1_category)d->category,d->part),
            d->interval,d->agreement,d->discount);
    }
    for(unsigned i=1;i<=state.n_event;i++)if(g4_message_kind(&state,&pack,i))printf("message %u kind=%d read=%d offer=%u\n",i,g4_message_kind(&state,&pack,i),g4_message_read(&state,i),g4_message_offer(&state,&pack,i));
    for(unsigned i=0;i<pack.ravens;i++){g4_raven_view v;g4_raven_get(&state,&pack,pack.raven[i].id,&v);printf("raven %s callsign=%s fate=%u rank=%u wins=%u losses=%u aborts=%u field=%u work=%u consort_jobs=%u consort_downed=%u\n",pack.raven[i].id,pack.raven[i].callsign,v.fate,v.rank,v.wins,v.losses,v.aborts,v.field,v.work,v.consort_jobs,v.consort_downed);}
    for(unsigned i=0;i<state.n_contract;i++){const g4_contract *c=&state.contract[i];printf("contract %u %s status=%u action=%u reward=%d ammo=%d repair=%d net=%d consort=%s fee=%d support=%u\n",c->id,c->template_id,c->status,c->action,c->report.reward,c->report.ammo,c->report.repair,c->report.balance,c->consort,g4_consort_payment(&state,c->id),c->facts.support);}
    for(unsigned i=0;i<state.n_event;i++){const g4_event *e=&state.event[i];printf("event %u tick=%u kind=%u action=%u instance=%u %s %s %s %d -> %d\n",e->id,e->tick,e->kind,e->action,e->instance,e->subject,e->actor,e->related,e->before,e->after);}
    return 0;
}
