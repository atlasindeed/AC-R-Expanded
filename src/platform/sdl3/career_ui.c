#include "career_ui.h"
#include "acr_game4_store.h"
#include "acr_gen1_custom.h"
#include "acr_gen1_battle.h"
#include "pref_path.h"
#include "ui_style.h"
#include "acr_render.h"
#include <SDL3/SDL.h>
#include <stdio.h>
#include <string.h>

extern const char *const acr_game4_fixture;
static g4_pack pack;
static g4_state state;
static g4_store store;
static acr_gen1_hangar starter;
static const acr_gen1_catalog *catalog;
static const acr_gen1_mission_list *missions;
static char (*part_names)[ACR_GEN1_PART_MAX][24];
static unsigned slot, part, command;
static const char *const slot_names[]={"CORE","BOOSTER","HEAD","ARMS","BLADE","HAND","LEFT BACK","RIGHT BACK","GENERATOR","FCS","LEGS","OPTIONS"};
static char root[1024], path[1400], message[160];
static int loaded, page, cursor, top, ready;
static int comm_kind=2, comm_cursor;
static uint32_t comm_event;
static uint32_t chosen, result_action;
static unsigned raven_cursor, agreement_cursor;
static int enroll_confirm;
static int practice_active, hire_consort;
static g4_contract practice;
static g4_facts result_facts;
static acr_gen1_mission_report receipt;
static g4_status load_status;
enum { BOARD, BRIEF, WORLD, JOURNAL, DEBRIEF, RECOVERY, ERROR_PAGE, NEW_PROFILE, WAIT_CONFIRM, GARAGE, GARAGE_CONFIRM, RAVENS, RAVEN_DETAIL, PRACTICE_CONFIRM, PRACTICE_RESULT, COMMS, MESSAGE, AGREEMENTS, AGREEMENT_CONFIRM };
static const char *status_name(g4_status s){static const char *const names[]={"OK","INVALID","STALE REVISION","BUSY","UNAVAILABLE","CAPACITY","SAVE I/O ERROR","CONFLICT","SCHEMA ERROR"};return (unsigned)s<sizeof names/sizeof *names?names[s]:"UNKNOWN";}
static void note(const char *m){SDL_strlcpy(message,m,sizeof message);SDL_Log("Game IV: %s",m);}
static void report_status(g4_status s){note(status_name(s));}
static const g4_contract *by_id(uint32_t id){return id&&id<=state.n_contract?&state.contract[id-1]:NULL;}
const g4_contract *career_ui_selected(void){return practice_active?&practice:by_id(chosen);}
int career_ui_consort_template(void){const g4_contract *c=career_ui_selected();return !practice_active&&c&&g4_consort_quote(&state,&pack,c->id,NULL,NULL)!=NULL;}
int career_ui_has_consort(void){const g4_contract *c=career_ui_selected();return !practice_active&&c&&c->consort[0];}
int career_ui_bind(struct acr_gen1_weapon *weapons,int count){
    return loaded&&g4_bind_equipment(&pack,&state.hangar,weapons,count);
}
const acr_gen1_hangar *career_ui_build(void){return loaded?&state.hangar:NULL;}
void career_ui_init(const uint8_t parts[ACR_GEN1_SLOT_COUNT],const uint8_t colours[4][3],char names[ACR_GEN1_CAT_COUNT][ACR_GEN1_PART_MAX][24]){
    part_names=names;
    acr_gen1_hangar_new(&starter,parts,0,80000);
    memcpy(starter.colours,colours,sizeof starter.colours);
    acr_gen1_paint_fill(starter.paint,colours);
    SDL_strlcpy(starter.ac_name,"AC",sizeof starter.ac_name);
    SDL_strlcpy(starter.pilot_name,"RAVEN",sizeof starter.pilot_name);
}
static const acr_gen1_mission_info *native(const char *id){for(int i=0;missions&&i<missions->count;i++)if(!strcmp(missions->m[i].id,id))return &missions->m[i];return NULL;}
static int has(int map,const char *file){char p[1400];int n=SDL_snprintf(p,sizeof p,"%s/stages/%02d/%s",root,map,file);if(n<0||(size_t)n>=sizeof p)return 0;SDL_IOStream *f=SDL_IOFromFile(p,"rb");if(!f)return 0;int ok=SDL_GetIOSize(f)>0;SDL_CloseIO(f);return ok;}
static const char *blocked(const g4_contract *c){
    const acr_gen1_mission_info *m=native(c->terms.mission);acr_gen1_custom custom;static acr_gen1_mspec spec;char err[128];
    if(!m||!m->custom||!m->playable)return "REQUIRED MAP IMPORT MISSING";
    if(!acr_gen1_custom_find(c->terms.mission,&custom)||!acr_gen1_custom_builtin_spec(&custom,&spec,err,sizeof err))return "NATIVE TEMPLATE UNSUPPORTED";
    /* Until transactional pickup/actor outcomes are integrated, reject any template with pickups. */
    if(spec.pickups||m->variants>1)return "TEMPLATE REQUIRES A NEW ADAPTER";
    if(!has(custom.map,"stage.toml")||!has(custom.map,"collision.txt")||!has(custom.map,"objects.toml")||!has(custom.map,"visual.obj"))return "REQUIRED MAP FILES MISSING";
    if((custom.add_from>=0&&!has(custom.add_from,"objects.toml"))||(custom.add_from2>=0&&!has(custom.add_from2,"objects.toml")))return "BORROWED UNIT IMPORT MISSING";
    for(unsigned i=0;i<custom.adds;i++)if(custom.add[i].src==2&&!has(custom.add[i].umap,"objects.toml"))return "BORROWED UNIT IMPORT MISSING";
    acr_gen1_sortie s=acr_gen1_sortie_from_fail(acr_gen1_garage_check(&state.hangar,catalog,NULL));
    if(s!=ACR_GEN1_SORTIE_OK)return acr_gen1_sortie_message(s);
    return NULL;
}
static const char *fate_name(uint32_t fate){static const char *const names[]={"UNKNOWN","ACTIVE","MISSING","INJURED","CONFIRMED DEAD","RETIRED"};return fate<sizeof names/sizeof *names?names[fate]:names[0];}
static const g4_template *raven_quote(uint32_t *prize,g4_raven_view *v){if(raven_cursor>=pack.ravens)return NULL;g4_raven_get(&state,&pack,pack.raven[raven_cursor].id,v);return g4_arena_quote(&state,&pack,pack.raven[raven_cursor].id,prize);}
static const char *raven_blocked(const g4_template *t){if(!t)return "NO ACTIVE SANCTIONED BOUT";g4_contract c={0};c.terms=*t;return blocked(&c);}
static int prepare_raven(int unofficial){
    uint32_t prize;g4_raven_view v;const g4_template *t=raven_quote(&prize,&v);const char *why=raven_blocked(t);
    if(why){note(why);return 0;}if(unofficial){memset(&practice,0,sizeof practice);practice.terms=*t;SDL_strlcpy(practice.template_id,t->id,sizeof practice.template_id);practice_active=1;return 2;}
    g4_status r=g4_arena_prepare(&state,&pack,pack.raven[raven_cursor].id,state.revision,1,g4_store_commit,&store);if(r!=G4_OK){report_status(r);return 0;}chosen=state.pending;return 2;
}
static unsigned part_category(void){return slot==ACR_GEN1_SLOT_COUNT?ACR_GEN1_CAT_OPTION:acr_gen1_slot_category((acr_gen1_slot)slot);}
static int part_present(unsigned i){return i<ACR_GEN1_PART_MAX&&(slot!=ACR_GEN1_SLOT_COUNT||i<ACR_GEN1_OPTION_MAX)&&catalog->part[part_category()][i].present;}
static unsigned next_part(unsigned i,int d){for(unsigned k=0;k<ACR_GEN1_PART_MAX;k++){i=(i+ACR_GEN1_PART_MAX+d)%ACR_GEN1_PART_MAX;if(part_present(i))return i;}return 0;}
static void choose_slot(unsigned s){slot=s;part=slot==ACR_GEN1_SLOT_COUNT?0:state.hangar.fitted[slot];if(!part_present(part))part=next_part(ACR_GEN1_PART_MAX-1,1);}
static const char *part_name(void){return part_names&&part_names[part_category()][part][0]?part_names[part_category()][part]:"UNNAMED PART";}
static void garage_apply(void){
    acr_gen1_result nr=ACR_GEN1_OK;
    unsigned target=(command==G4_BUY||command==G4_SELL)?part_category():slot;
    g4_status r=g4_garage(&state,&pack,state.revision,catalog,(g4_garage_command)command,target,part,&nr,g4_store_commit,&store);
    if(r!=G4_OK){char b[128];SDL_snprintf(b,sizeof b,"%s (PART RULE %d)",status_name(r),nr);note(b);}else note("GARAGE CHANGE SAVED; TIME UNCHANGED");
    page=GARAGE;
}
static const char *license_name(uint32_t l){static const char *const names[]={"?","D","C","B","A","S"};return l<=5?names[l]:"?";}
static int communications(uint32_t *ids){int n=0;for(unsigned i=state.n_event;i>0;i--)if(g4_message_kind(&state,&pack,i)==comm_kind)ids[n++]=i;return n;}
static int unread(int k){int n=0;for(unsigned i=1;i<=state.n_event;i++)if(g4_message_kind(&state,&pack,i)==k&&!g4_message_read(&state,i))n++;return n;}
static int available(uint32_t *ids){int n=0;for(unsigned i=0;i<state.n_contract;i++)if(state.contract[i].status==G4_OFFERED)ids[n++]=state.contract[i].id;return n;}
void career_ui_open(const char *import_dir,const acr_gen1_catalog *cat,const acr_gen1_mission_list *list){
    catalog=cat;missions=list;SDL_strlcpy(root,import_dir,sizeof root);loaded=0;chosen=0;cursor=top=0;result_action=0;ready=0;practice_active=0;hire_consort=0;raven_cursor=agreement_cursor=0;message[0]=0;
    char error[128];if(g4_pack_read(&pack,acr_game4_fixture,error,sizeof error)!=G4_OK){page=ERROR_PAGE;note(error);return;}
    if(g4_catalog_validate(&pack,cat)!=G4_OK)SDL_Log("Game IV: some product assets unavailable; affected purchases disabled");
    char *dir=acr_save_path();if(!dir){page=ERROR_PAGE;note("SAVE DIRECTORY UNAVAILABLE");return;}
    int n=SDL_snprintf(path,sizeof path,"%sgame4-fixture-v7.g4save",dir);SDL_free(dir);
    if(n<0||(size_t)n>=sizeof path){page=ERROR_PAGE;note("PROFILE PATH TOO LONG");return;}
    store=(g4_store){&pack,path,G4_OK};ready=1;
    load_status=g4_store_load(&store,0,&state);
    if(load_status==G4_OK){loaded=1;page=state.pending?RECOVERY:BOARD;note("PROFILE LOADED");}
    else if(load_status==G4_UNAVAILABLE){g4_status b=g4_store_load(&store,1,&state);page=b==G4_UNAVAILABLE?NEW_PROFILE:ERROR_PAGE;note(b==G4_UNAVAILABLE?"CREATE A NEW ISOLATED CAREER":"PRIMARY MISSING; RECOVER BACKUP");}
    else {page=ERROR_PAGE;report_status(load_status);}
}
static int retry_result(void){g4_status r=g4_submit(&state,&pack,result_action,&result_facts,&receipt,g4_store_commit,&store);if(r!=G4_OK){report_status(r);page=RECOVERY;return 0;}result_action=0;page=DEBRIEF;note("DEBRIEF COMMITTED");return 1;}
void career_ui_unavailable(const char *reason){
    if(practice_active){practice_active=0;page=RAVENS;note(reason);return;}
    const g4_contract *c=by_id(state.pending);g4_status r=G4_OK;
    if(c&&c->status==G4_ACCEPTED)r=g4_cancel(&state,&pack,state.revision,g4_store_commit,&store);
    else if(c&&c->status==G4_IN_PROGRESS)r=g4_technical_rollback(&state,&pack,state.revision,c->action,g4_store_commit,&store);
    page=r==G4_OK?BOARD:RECOVERY;if(r==G4_OK)note(reason);else report_status(r);
}
int career_ui_begin(void){
    if(practice_active){note("PRACTICE STARTED; NO CAREER ACTION");return 1;}
    g4_status r=g4_launch(&state,&pack,state.revision,catalog,missions,1,g4_store_commit,&store);
    if(r!=G4_OK){career_ui_unavailable("DEPLOYMENT REJECTED; NO TIME OR FEES CHARGED");report_status(r);return 0;}
    note("NATIVE ACTION DURABLY STARTED");return 1;
}
void career_ui_finish(const acr_gen1_battle *b,int time_up,int aborted,uint32_t addition){
    if(practice_active){const acr_gen1_mission_info *m=native(practice.terms.mission);practice_active=0;
        if(!m||!b||!b->mission.spec||!b->mission.run.on||!b->mission.spec->ours||b->mission.spec->slot!=m->map||strcmp(b->mission.spec->name,m->name)||(b->count!=2||acr_gen1_battle_team(b,0)!=0||acr_gen1_battle_team(b,1)!=1)||g4_native_facts(b,time_up,aborted,addition,0,&result_facts)!=G4_OK){page=RAVENS;note("PRACTICE RESULT UNAVAILABLE; CAREER UNCHANGED");return;}
        page=PRACTICE_RESULT;note("PRACTICE FINISHED; CAREER UNCHANGED");return;
    }
    g4_launch_plan plan;g4_status r=g4_pending_plan(&state,&plan);
    if(r!=G4_OK||!b||!b->mission.spec||!b->mission.run.on||!b->mission.spec->ours||b->mission.spec->slot!=plan.map||strcmp(b->mission.spec->name,plan.name)){
        page=RECOVERY;note("NATIVE RESULT IDENTITY MISMATCH; RECOVER ACTION");return;
    }
    r=g4_native_action_facts(&state,&pack,plan.action,b,time_up,aborted,addition,0,&result_facts);
    if(r!=G4_OK){page=RECOVERY;report_status(r);return;}
    result_action=plan.action;retry_result();
}
int career_ui_input(garage_action a){
    if(a==GA_NONE)return 0;
    if(page==ERROR_PAGE){if(a==GA_CANCEL)return 1;if(a==GA_OK&&ready){g4_status r=g4_store_restore_backup(&store,&state);if(r==G4_OK){loaded=1;page=state.pending?RECOVERY:BOARD;note("BACKUP RESTORED");}else report_status(r);}return 0;}
    if(page==NEW_PROFILE){if(a==GA_CANCEL)return 1;if(a==GA_OK){g4_status r=g4_new(&state,&pack,"fixture.profile",0x475234u,&starter,g4_store_commit,&store);if(r==G4_OK){loaded=1;page=BOARD;note("NEW CAREER SAVED");}else{page=ERROR_PAGE;report_status(r);}}return 0;}
    if(page==RECOVERY){if(a==GA_OK){if(result_action)retry_result();else career_ui_unavailable("INTERRUPTED ACTION ROLLED BACK WITHOUT PENALTY");}else if(a==GA_CANCEL&&!result_action)return 1;return 0;}
    if(page==COMMS){uint32_t ids[G4_EVENTS];int n=communications(ids);if(comm_cursor>=n)comm_cursor=n?n-1:0;if(a==GA_CANCEL){page=BOARD;return 0;}if(a==GA_LEFT||a==GA_RIGHT){comm_kind=3-comm_kind;comm_cursor=0;}else if(a==GA_UP&&comm_cursor>0)comm_cursor--;else if(a==GA_DOWN&&comm_cursor+1<n)comm_cursor++;else if(a==GA_OK&&n){comm_event=ids[comm_cursor];g4_status r=g4_read_message(&state,&pack,comm_event,state.revision,g4_store_commit,&store);if(r!=G4_OK)report_status(r);else page=MESSAGE;}return 0;}
    if(page==MESSAGE){if(a==GA_CANCEL){page=COMMS;return 0;}if(a==GA_OK){uint32_t id=g4_message_offer(&state,&pack,comm_event);if(id){chosen=id;hire_consort=0;page=BRIEF;message[0]=0;}else page=COMMS;}return 0;}
    if(page==RAVENS){if(a==GA_CANCEL){page=BOARD;return 0;}if(a==GA_UP&&raven_cursor)raven_cursor--;if(a==GA_DOWN&&raven_cursor+1<pack.ravens)raven_cursor++;if(a==GA_OK&&pack.ravens)page=RAVEN_DETAIL;return 0;}
    if(page==RAVEN_DETAIL){if(a==GA_CANCEL){page=RAVENS;return 0;}if(a==GA_OK)return prepare_raven(0);if(a==GA_EXTRA){page=PRACTICE_CONFIRM;}return 0;}
    if(page==PRACTICE_CONFIRM){if(a==GA_CANCEL){page=RAVEN_DETAIL;return 0;}if(a==GA_OK)return prepare_raven(1);return 0;}
    if(page==PRACTICE_RESULT){if(a==GA_OK||a==GA_CANCEL)page=RAVENS;return 0;}
    if(page==AGREEMENTS){if(a==GA_CANCEL){page=WORLD;return 0;}if(a==GA_UP&&agreement_cursor)agreement_cursor--;if(a==GA_DOWN&&agreement_cursor+1<pack.agreements)agreement_cursor++;if(a==GA_OK&&pack.agreements){g4_agreement_view v;const char *id=pack.agreement[agreement_cursor].id;g4_agreement_get(&state,&pack,id,&v);if(v.status==G4_AGREEMENT_ACTIVE||g4_agreement_eligible(&state,&pack,id)){enroll_confirm=v.status!=G4_AGREEMENT_ACTIVE;page=AGREEMENT_CONFIRM;}else note("AGREEMENT NOT AVAILABLE");}return 0;}
    if(page==AGREEMENT_CONFIRM){if(a==GA_CANCEL)page=AGREEMENTS;else if(a==GA_OK){report_status(g4_agreement_change(&state,&pack,pack.agreement[agreement_cursor].id,state.revision,enroll_confirm,g4_store_commit,&store));page=AGREEMENTS;}return 0;}
    if(page==GARAGE_CONFIRM){if(a==GA_CANCEL)page=GARAGE;else if(a==GA_OK)garage_apply();return 0;}
    if(page==GARAGE){
        if(a==GA_CANCEL){page=BOARD;return 0;}
        if(a==GA_LEFT)choose_slot((slot+ACR_GEN1_SLOT_COUNT)%(ACR_GEN1_SLOT_COUNT+1));
        if(a==GA_RIGHT)choose_slot((slot+1)%(ACR_GEN1_SLOT_COUNT+1));
        if(a==GA_UP)part=next_part(part,-1);
        if(a==GA_DOWN)part=next_part(part,1);
        if(!part_present(part))return 0;
        if(a==GA_OK){
            if(state.hangar.owned[part_category()][part]){
                if(slot==ACR_GEN1_SLOT_COUNT)command=(state.hangar.options&(1u<<part))?G4_OPTION_OFF:G4_OPTION_ON;
                else command=G4_FIT;
            }else command=G4_BUY;
            page=GARAGE_CONFIRM;
        }else if(a==GA_EXTRA){command=G4_SELL;page=GARAGE_CONFIRM;}
        return 0;
    }
    if(page==DEBRIEF){if(a==GA_OK||a==GA_CANCEL){page=BOARD;cursor=top=0;}return 0;}
    if(page==WAIT_CONFIRM){if(a==GA_CANCEL)page=BOARD;else if(a==GA_OK){g4_status r=g4_wait(&state,&pack,state.revision,g4_store_commit,&store);report_status(r);page=BOARD;cursor=top=0;}return 0;}
    if(page==WORLD&&a==GA_EXTRA&&pack.agreements){page=AGREEMENTS;return 0;}
    if(page==WORLD||page==JOURNAL){if(a==GA_CANCEL||a==GA_OK){page=BOARD;cursor=top=0;}else if(page==JOURNAL&&a==GA_UP&&cursor>0)cursor--;else if(page==JOURNAL&&a==GA_DOWN&&cursor+1<(int)state.n_event)cursor++;return 0;}
    if(page==BRIEF){if(a==GA_CANCEL){page=BOARD;return 0;}if(a==GA_EXTRA){int available=0;const char *id=g4_consort_quote(&state,&pack,chosen,NULL,&available);if(id&&available)hire_consort=!hire_consort;else note("CONSORT UNAVAILABLE");return 0;}if(a==GA_OK){const g4_contract *c=by_id(chosen);if(!c)return 0;const char *why=blocked(c);if(why){note(why);return 0;}g4_status r=g4_accept_with_consort(&state,&pack,chosen,state.revision,hire_consort,g4_store_commit,&store);if(r!=G4_OK){report_status(r);return 0;}return 2;}return 0;}
    uint32_t ids[G4_CONTRACTS];int n=available(ids);if(cursor>=n)cursor=n?n-1:0;
    if(a==GA_CANCEL)return 1;
    if(a==GA_UP&&cursor>0)cursor--;
    if(a==GA_DOWN&&cursor+1<n)cursor++;
    if(a==GA_PREV_TAB){page=GARAGE;choose_slot(ACR_GEN1_SLOT_HEAD);return 0;}
    if(a==GA_LEFT){page=COMMS;comm_cursor=0;return 0;}if(a==GA_RIGHT&&pack.ravens){page=RAVENS;return 0;}if(a==GA_INFO){page=WORLD;return 0;}if(a==GA_NEXT_TAB){page=JOURNAL;cursor=state.n_event>10?(int)state.n_event-10:0;return 0;}if(a==GA_EXTRA){page=WAIT_CONFIRM;return 0;}
    if(a==GA_OK&&n){chosen=ids[cursor];hire_consort=0;page=BRIEF;message[0]=0;}
    return 0;
}
static void line(float y,const char *s){acr_hud_text(24,y,s,UI_WHITE);}
static void dim(float y,const char *s){acr_hud_text(24,y,s,UI_DIM);}
static const char *kind(uint32_t k){static const char *const names[]={"?","OFFER","ACCEPT","LAUNCH","CANCEL","RESULT","CONTROL","EXPIRE","NPC RESOLUTION","WITHDRAW","TICK","TRUST","GARAGE","RECOVERY","RULE","FLAG","PHASE","ENDING","POLITICAL","NOTICE","ARENA RESULT","RAVEN FIELD","RAVEN FATE","RAVEN WORK","MESSAGE READ","AGREEMENT","AGREEMENT RESULT","AGREEMENT BONUS","PRODUCT AVAILABILITY","CONSORT RESULT","CONSORT FEE","EQUIPMENT BINDING","PROTOTYPE AWARD"};return k<sizeof names/sizeof *names?names[k]:"EVENT";}
void career_ui_draw(float w){
    char b[220];ui_back(w);SDL_snprintf(b,sizeof b,"TICK %u   COAM %d",loaded?state.tick:0,loaded?state.hangar.credits:0);ui_header(w,"GAME IV", "CAREER FIXTURE",loaded?b:NULL);
    ui_panel(12,50,w-24,380);dim(58,"TEMPORARY NON-CANONICAL CONTENT");
    if(page==NEW_PROFILE){line(90,"START A NEW CAREER");line(112,"Separate profile. No original save will be imported.");ui_footer(w,"A: CREATE   B: BACK",message);return;}
    if(page==ERROR_PAGE){line(90,"PROFILE OR CONTENT COULD NOT BE LOADED");line(112,"Existing data will not be overwritten.");ui_footer(w,"A: RESTORE VALID BACKUP   B: BACK",message);return;}
    if(page==RECOVERY){line(90,"PENDING ACTION REQUIRES RECOVERY");line(112,result_action?"Result retained in memory; retry durable settlement.":"Recover interrupted deployment without payment or time.");ui_footer(w,result_action?"A: RETRY SETTLEMENT":"A: RECOVER   B: BACK",message);return;}
    if(page==WAIT_CONFIRM){line(90,"ADVANCE ONE OPERATIONAL TICK?");line(112,"Contracts may expire and other organizations may act.");ui_footer(w,"A: CONFIRM   B: CANCEL",message);return;}
    if(page==COMMS){uint32_t ids[G4_EVENTS];int n=communications(ids);SDL_snprintf(b,sizeof b,"COMMUNICATIONS | %s | %d UNREAD",comm_kind==2?"CORRESPONDENCE":"NEWS",unread(comm_kind));line(86,b);int first=comm_cursor>8?comm_cursor-8:0;
        if(!n)line(115,"NO MESSAGES");
        for(int i=first;i<n&&i<first+9;i++){const g4_event *e=&state.event[ids[i]-1];float y=112+(i-first)*29;if(i==comm_cursor)ui_select(18,y-4,w-36,26);SDL_snprintf(b,sizeof b,"%s T%u %s %s",g4_message_read(&state,e->id)?" ":"*",e->tick,kind(e->kind),e->subject);line(y,b);SDL_snprintf(b,sizeof b,"%s | %s",e->actor,e->kind==G4_EV_OFFER?(g4_message_offer(&state,&pack,e->id)?"OFFER OPEN":"OFFER CLOSED"):"ARCHIVED EVENT");dim(y+11,b);}ui_footer(w,"A: READ   LEFT/RIGHT: NEWS / MAIL   B: OPERATIONS",message);return;}
    if(page==MESSAGE){const g4_event *e=&state.event[comm_event-1];line(86,kind(e->kind));line(110,e->subject);SDL_snprintf(b,sizeof b,"Source: %s | Tick %u | Event %u",e->actor,e->tick,e->id);line(138,b);if(e->kind==G4_EV_CONSORT_RESULT){SDL_snprintf(b,sizeof b,"Support: %s",e->after==G4_SUPPORT_DOWNED?"AC DOWNED":e->after==G4_SUPPORT_WITHDREW?"WITHDRAWN":"SURVIVED");line(166,b);}if(e->kind==G4_EV_PROTOTYPE){
            SDL_snprintf(b,sizeof b,"%s | %s",e->related,e->before?"ALREADY OWNED":"DELIVERED");
            line(166,b);
        }if(e->kind==G4_EV_PRODUCT){SDL_snprintf(b,sizeof b,"Manufacturer: %s | %s",e->related,e->after?"RELEASED":"WITHDRAWN");line(166,b);}if(e->kind==G4_EV_CONTROL&&e->before>=0&&e->after>=0&&(unsigned)e->before<pack.orgs&&(unsigned)e->after<pack.orgs){SDL_snprintf(b,sizeof b,"Control: %s -> %s",pack.org[e->before].id,pack.org[e->after].id);line(166,b);}if(e->kind==G4_EV_OFFER){const g4_contract *c=by_id(e->instance);if(c){SDL_snprintf(b,sizeof b,"Offer #%u | Reward %u C | Expires T%u",c->id,c->terms.reward,c->terms.expires);line(166,b);}line(194,g4_message_offer(&state,&pack,comm_event)?"OFFER AVAILABLE":"HISTORICAL OFFER - NO LONGER AVAILABLE");}ui_footer(w,g4_message_offer(&state,&pack,comm_event)?"A: BRIEFING   B: BACK":"A/B: BACK",message);return;}
    if(page==RAVENS){SDL_snprintf(b,sizeof b,"RAVEN DIRECTORY / ARENA | YOUR RANK %u",g4_arena_rank(&state,&pack));line(86,b);unsigned first=raven_cursor>8?raven_cursor-8:0;
        for(unsigned i=first;i<pack.ravens&&i<first+9;i++){const g4_raven_def *r=&pack.raven[i];g4_raven_view v;g4_raven_get(&state,&pack,r->id,&v);float y=112+(i-first)*29;if(i==raven_cursor)ui_select(18,y-4,w-36,26);SDL_snprintf(b,sizeof b,"%s | %s | Rank %u",r->callsign,fate_name(v.fate),v.rank);line(y,b);SDL_snprintf(b,sizeof b,"%s | Work %u | Field %u",r->affiliation,v.work,v.field);dim(y+11,b);}ui_footer(w,"A: PROFILE   UP/DOWN: SELECT   B: OPERATIONS",message);return;}
    if(page==RAVEN_DETAIL||page==PRACTICE_CONFIRM){const g4_raven_def *r=&pack.raven[raven_cursor];g4_raven_view v;uint32_t prize;const g4_template *t=raven_quote(&prize,&v);line(86,r->callsign);SDL_snprintf(b,sizeof b,"%s | %s",r->id,fate_name(v.fate));dim(110,b);SDL_snprintf(b,sizeof b,"Affiliation: %s | Rank %u",r->affiliation,v.rank);line(136,b);SDL_snprintf(b,sizeof b,"Your record: %u W / %u L / %u aborts",v.wins,v.losses,v.aborts);line(158,b);SDL_snprintf(b,sizeof b,"Independent work: %u | Field encounters: %u",v.work,v.field);line(180,b);SDL_snprintf(b,sizeof b,"Consort sorties: %u | AC downed: %u",v.consort_jobs,v.consort_downed);line(195,b);
        if(t){const acr_gen1_mission_info *m=native(t->mission);if(m){SDL_snprintf(b,sizeof b,"AC: %s | AI profile %u",m->squad_ac[0],m->squad_ai[0]);line(210,b);}SDL_snprintf(b,sizeof b,"Official: %u C first-win prize | 1 tick | No expenses",prize);line(240,b);line(264,"Regulated defeat does not determine pilot fate.");}const char *why=raven_blocked(t);if(why)acr_hud_text(24,290,why,UI_BAD);
        if(page==PRACTICE_CONFIRM){line(322,"PRACTICE: NO PRIZES, TIME OR CAREER CHANGES.");ui_footer(w,"A: PRACTICE   B: CANCEL",message);}else ui_footer(w,why?"B: DIRECTORY":"A: OFFICIAL BOUT   X: PRACTICE   B: DIRECTORY",message);return;}
    if(page==PRACTICE_RESULT){line(90,"PRACTICE RESULT (NON-CANONICAL)");line(120,result_facts.outcome==G4_SUCCEEDED?"WIN":result_facts.outcome==G4_ABORTED?"ABORTED":"LOSS");line(150,"No payment, rank, time or world change.");ui_footer(w,"A: DIRECTORY",message);return;}
    if(page==AGREEMENTS||page==AGREEMENT_CONFIRM){line(86,"STANDING SERVICE AGREEMENTS");if(!pack.agreements){line(120,"NO AGREEMENTS");ui_footer(w,"B: BACK",message);return;}const g4_agreement_def *d=&pack.agreement[agreement_cursor];g4_agreement_view v;g4_agreement_get(&state,&pack,d->id,&v);const g4_template *t=NULL;for(unsigned j=0;j<pack.templates;j++)if(!strcmp(pack.job[j].id,d->job))t=&pack.job[j];SDL_snprintf(b,sizeof b,"%u / %u | %s",agreement_cursor+1,pack.agreements,d->id);line(112,b);SDL_snprintf(b,sizeof b,"Client: %s",t?t->employer:"UNKNOWN");line(134,b);SDL_snprintf(b,sizeof b,"Status: %s | Completed %u | Breached %u",v.status==G4_AGREEMENT_ACTIVE?"ACTIVE":v.status==G4_AGREEMENT_ENDED?"ENDED":"NOT ENROLLED",v.fulfilled,v.breaches);line(158,b);SDL_snprintf(b,sizeof b,"Requires license %s and trust %u",license_name(d->license),d->trust);line(182,b);SDL_snprintf(b,sizeof b,"Success bonus: %u C | Breach trust cost: %u",d->bonus,d->breach);line(206,b);if(v.offer){SDL_snprintf(b,sizeof b,"Assignment #%u | Due T%u",v.offer,v.due);line(230,b);}line(254,"One successful assignment per offer; fail/abort/expiry breaches.");line(278,"Ending withdraws open work without penalty; no re-enrollment.");
        for(unsigned i=0;i<pack.products;i++){
            const g4_product_def *item=&pack.product[i];
            if(strcmp(item->agreement,d->id))continue;
            SDL_snprintf(b,sizeof b,"Sponsor %s | %u%% off %s",item->manufacturer,item->discount,item->id);
            line(300,b);
            line(322,"First success grants one if absent. Resale capped at discount price.");
        }
        if(page==AGREEMENT_CONFIRM){line(354,enroll_confirm?"CONFIRM ENROLLMENT?":"CONFIRM TERMINATION?");ui_footer(w,"A: CONFIRM   B: CANCEL",message);}else ui_footer(w,"A: JOIN / END   UP/DOWN: SELECT   B: WORLD",message);return;}
    if(page==GARAGE||page==GARAGE_CONFIRM){
        unsigned cat=part_category();
        line(86,"CAREER GARAGE / MARKETPLACE");SDL_snprintf(b,sizeof b,"Slot: %s",slot_names[slot]);line(110,b);
        SDL_snprintf(b,sizeof b,"Part: %s",part_name());line(138,b);
        SDL_snprintf(b,sizeof b,"Price: %u C | Owned: %u | Fitted: %u",g4_quote(&state,&pack,catalog,cat,part,0),state.hangar.owned[cat][part],acr_gen1_fitted_copies(&state.hangar,(acr_gen1_category)cat,part));line(160,b);
        SDL_snprintf(b,sizeof b,"Shop: %s",g4_market_offers(&state,&pack,catalog,cat,part)?"AVAILABLE":"NOT AVAILABLE");line(182,b);
        for(unsigned j=0;j<pack.products;j++)if(pack.product[j].category==cat&&pack.product[j].part==part){SDL_snprintf(b,sizeof b,"%s | %s",pack.product[j].manufacturer,pack.product[j].id);dim(254,b);
            if(pack.product[j].family[0]){
                SDL_snprintf(b,sizeof b,"%s | Refire %u ticks",pack.product[j].family,pack.product[j].interval);
                dim(274,b);
            }}
        if(slot<ACR_GEN1_SLOT_COUNT){unsigned f=state.hangar.fitted[slot];SDL_snprintf(b,sizeof b,"Current: %s",f<ACR_GEN1_PART_MAX&&part_names?part_names[cat][f]:"EMPTY");line(208,b);}
        const char *reason=acr_gen1_sortie_message(acr_gen1_sortie_from_fail(acr_gen1_garage_check(&state.hangar,catalog,NULL)));line(232,reason?reason:"BUILD READY FOR SORTIE");
        if(page==GARAGE_CONFIRM){const char *verb=command==G4_BUY?"PURCHASE":command==G4_SELL?"SELL":command==G4_FIT?"EQUIP":command==G4_OPTION_ON?"INSTALL OPTION":"REMOVE OPTION";SDL_snprintf(b,sizeof b,"CONFIRM %s: %s",verb,part_name());line(300,b);if(command==G4_SELL){SDL_snprintf(b,sizeof b,"Sale quote: %u C",g4_quote(&state,&pack,catalog,cat,part,1));line(324,b);}ui_footer(w,"A: CONFIRM   B: CANCEL",message);}
        else ui_footer(w,"L/R: SLOT   UP/DOWN: PART   A: BUY/FIT   X: SELL   B: BACK",message);
        return;
    }
    if(page==DEBRIEF){const g4_contract *c=by_id(chosen);SDL_snprintf(b,sizeof b,"%s | %s",c?c->template_id:"CONTRACT",c&&c->status==G4_ABORTED?"ABORTED":receipt.success?"SUCCESS":"FAILED");line(90,b);SDL_snprintf(b,sizeof b,"Reward %d   Addition %d",receipt.reward,receipt.addition);line(120,b);SDL_snprintf(b,sizeof b,"Ammo %d   Repair %d",receipt.ammo,receipt.repair);line(142,b);SDL_snprintf(b,sizeof b,"Net %d   Balance %d",receipt.balance,receipt.credits);line(164,b);SDL_snprintf(b,sizeof b,"Time advanced: %u | Current tick: %u",c?c->terms.duration:0,state.tick);line(190,b);if(c){SDL_snprintf(b,sizeof b,"Agreement bonus: %d | Final credits: %d",g4_agreement_payment(&state,c->id),state.hangar.credits);line(214,b);if(c->consort[0]){SDL_snprintf(b,sizeof b,"Consort %s | Fee %d | %s",c->consort,g4_consort_payment(&state,c->id),c->facts.support==G4_SUPPORT_DOWNED?"AC DOWNED":c->facts.support==G4_SUPPORT_WITHDREW?"WITHDRAWN":"SURVIVED");line(238,b);}}ui_footer(w,"A: OPERATIONS",message);return;}
    if(page==WORLD){line(86,"REGIONAL CONTROL");float y=106;for(unsigned i=0;i<state.n_region&&y<200;i++,y+=19){SDL_snprintf(b,sizeof b,"%s : %s",state.region[i].id,state.region[i].controller);line(y,b);}line(210,"CLIENT TRUST / POLITICAL STANDING");y=230;for(unsigned i=0;i<state.n_org&&y<340;i++,y+=19){SDL_snprintf(b,sizeof b,"%s : %+d / %+d",state.org[i].id,state.org[i].trust,state.org[i].political);line(y,b);}SDL_snprintf(b,sizeof b,"License %s | Credentials %u | W %u / L %u / Abort %u",license_name(g4_license(&state,&pack)),g4_qualifications(&state,&pack,NULL),state.successes,state.failures,state.aborts);line(350,b);SDL_snprintf(b,sizeof b,"Phase: %s",g4_phase(&state));line(371,b);SDL_snprintf(b,sizeof b,"Ending: %s",*g4_ending(&state)?g4_ending(&state):"UNRESOLVED");line(392,b);ui_footer(w,pack.agreements?"X: AGREEMENTS   B: OPERATIONS":"B: OPERATIONS",message);return;}
    if(page==JOURNAL){line(86,"OPERATION JOURNAL (RAW EVENT PROJECTION)");for(int j=0;j<12&&cursor+j<(int)state.n_event;j++){const g4_event *e=&state.event[cursor+j];SDL_snprintf(b,sizeof b,"%u T%u %s %s",e->id,e->tick,kind(e->kind),e->subject);line(106+24*j,b);}ui_footer(w,"UP/DOWN: HISTORY   B: OPERATIONS",message);return;}
    if(page==BRIEF){const g4_contract *c=by_id(chosen);if(!c)return;const acr_gen1_mission_info *m=native(c->terms.mission);line(88,c->template_id);line(110,m?m->name:"NATIVE TEMPLATE MISSING");SDL_snprintf(b,sizeof b,"Client: %s",c->terms.employer);line(136,b);SDL_snprintf(b,sizeof b,"Region: %s",c->terms.region);line(154,b);SDL_snprintf(b,sizeof b,"Reward %u C | Time %u | Expires T%u",c->terms.reward,c->terms.duration,c->terms.expires);line(180,b);line(200,"Native ammunition and repair expenses apply.");for(unsigned j=0;j<pack.agreements;j++)if(!strcmp(pack.agreement[j].job,c->template_id)){SDL_snprintf(b,sizeof b,"Standing terms: +%u C on success, -%u trust on breach",pack.agreement[j].bonus,pack.agreement[j].breach);line(224,b);}if(c->terms.changes_control)line(224,"Strategic operation: success determines control.");if(m){line(248,"Objective: destroy designated targets / hostile units.");SDL_snprintf(b,sizeof b,"Native template %s | Map %d",m->id,m->map);dim(270,b);}uint32_t fee=0;int can_hire=0;const char *support=g4_consort_quote(&state,&pack,c->id,&fee,&can_hire);if(support){SDL_snprintf(b,sizeof b,"%s | %u C all outcomes | %s",m?m->squad_pilot[0]:support,fee,can_hire?(hire_consort?"HIRED":"SOLO"):"UNAVAILABLE");line(292,b);}const char *why=blocked(c);if(why)acr_hud_text(24,330,why,UI_BAD);ui_footer(w,why?"B: BACK":support&&can_hire?"A: DEPLOY   X: TOGGLE CONSORT   B: BACK":"A: ACCEPT & DEPLOY   B: BACK",message);return;}
    uint32_t ids[G4_CONTRACTS];int n=available(ids);SDL_snprintf(b,sizeof b,"OPERATIONS | LICENSE %s | MAIL %d | NEWS %d",license_name(g4_license(&state,&pack)),unread(2),unread(1));line(86,b);if(cursor<top)top=cursor;if(cursor>=top+10)top=cursor-9;
    if(!n)line(114,"NO OPEN CONTRACTS. CHECK WORLD OR ADVANCE TIME.");
    for(int i=top;i<n&&i<top+10;i++){const g4_contract *c=by_id(ids[i]);float y=112+(i-top)*29;if(i==cursor)ui_select(18,y-4,w-36,26);SDL_snprintf(b,sizeof b,"%s | %u C | T%u",c->template_id,c->terms.reward,c->terms.expires);line(y,b);SDL_snprintf(b,sizeof b,"%s / %s",c->terms.region,blocked(c)?"LOCKED":c->terms.trust_min?"PRIVATE":"PUBLIC");dim(y+11,b);}
    ui_footer(w,"A: BRIEF  LEFT: COMMS  RIGHT: RAVENS  LB: GARAGE  INFO: WORLD  RB: LOG  X: WAIT  B: BACK",message);
}
