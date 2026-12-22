#include "acr_gen1_film.h"
/* Process-only desktop checks before window, save or network init.
 * M91Q injects settlement outcomes. M91R books only native results. */
#include "demo_stage.h"
#include "mission_cues.h"
#include "chase_camera.h"
#include "mission_reader.h"
#include "demo_units.h"
#include "carrier_scene.h"
#include "mission_mix_probe.h"

#define CHAIN_CHECK(expr) do { if (!(expr)) { SDL_Log("chain check failed at %d: %s", __LINE__, #expr); return 1; } } while (0)

static missions_disk_probe disk_probe;

int missions_disk_check(const char *root, missions_disk_probe probe, int chase) {
    if (!root || !probe || disk_probe) return 1;
    disk_probe=probe;
    int result=missions_chain_selftest(root,chase ? 4 : 2);
    disk_probe=NULL;
    return result;
}

#ifndef ACR_GLES
#include "factory_pilot.inc"
#include "opening_pilot.inc"

void missions_meteor_pilot(const acr_gen1_battle *b, acr_gen1_input *pad, acr_gen1_actions *act) {
    meteor_input(b,pad,act);
}
#include "berserk_pilot.inc"
#include "cavern_pilot.inc"
#include "submarine_pilot.inc"
#include "nearest_defender.inc"
#include "fortress_pilot.inc"
#include "marine_pilot.inc"
#include "cannon_pilot.inc"
#include "tank_pilot.inc"
#include "spaceship_pilot.inc"
#include "mine_pilot.inc"
#include "intruders_pilot.inc"
#include "laboratory_pilot.inc"
#include "gate_duel.inc"
#include "acr_gen1_eac.h"

/* Null report selects the passive M91Q control. The armed run never
 * supplies a result to the simulation. Return -1 on validation errors. */
static int check_attempt(const char *root, int map, int rate, factory_report *report,
                         mission_reader *reader, int interrupt_actor) {
    mission_reader_start(reader);
    mission_mix_probe audio={0};
    demo_ac *loadout = report ? SDL_calloc(1,sizeof *loadout) : NULL;
    demo_stage *stage = SDL_calloc(1, sizeof *stage);
    demo_units *units = SDL_calloc(1, sizeof *units);
    acr_gen1_battle *b = SDL_calloc(1, sizeof *b);
    acr_gen1_ac_def def = {0};
    int result = -1;
    if (!stage || !units || !b || !demo_stage_load(root,map,stage)) goto done;
    if (!stage->record0_ok || !stage->collision.areas || !stage->collision.gmodels) goto done;
    acr_gen1_fighter *f = &b->f[0];
    if (report) {
        if (!loadout || !factory_equip(root,loadout,f)) goto done;
        def=loadout->def;
    } else {
        def.stats.energy_capacity = 28000;
        def.stats.thrust = 32; def.stats.thrust_80 = 25; def.stats.thrust_120 = 38;
        def.stats.turn_accel = 22; def.stats.turn_speed = 41;
        acr_gen1_motion_from_stats(&def.stats,&def.motion);
        f->ap = f->ap_max = 8000; f->shell_factor = 27; f->energy_factor = 32;
    }
    def.stage = b->stage = b->moving = &stage->collision;
    if (rate != 22) {
        b->step_rate = def.step_rate = (uint16_t)rate;
        b->gen1_rate = def.gen1_rate = 22;
    }
    b->step_ms = (uint16_t)(1000 / rate); b->count = 1;
    f->def = &def; f->intercept_shot = f->target = f->swing_target = -1;
    /* Match desktop stage starts, including sea and arena exceptions. */
    const int32_t *p = stage->start[0];
    acr_gen1_ac_spawn(&f->ac,&def,p[0]*64,p[2]*64,(uint16_t)p[3]);
    f->ac.y = f->ac.py = f->ac.sy = p[1]*64;
    demo_units_use_custom(NULL);
    demo_units_join(units,root,map,b,b->stage,missions_seraph_enhanced());
    if (!b->mission.run.on || !b->mission.spec || b->mission.spec->slot!=map || !b->units || (map>=18 && !b->eacs)) goto done;
    if (b->mission.spec->rides_lift>=0) {
        p=stage->record0;
        acr_gen1_ac_spawn(&f->ac,&def,p[0]*64,p[2]*64,(uint16_t)p[3]);
        f->ac.y=f->ac.py=f->ac.sy=p[1]*64;
    }
    if (report && map==19) {
        /* Check the movement record actually installed by demo_units_join. */
        const acr_gen1_eac *boss=NULL;
        for (int i=0;i<b->eacs;++i)
            if (b->eac[i].seraph_motion) boss=&b->eac[i];
        if (!boss) goto done;
        acr_gen1_eac enhanced=*boss;
        acr_gen1_eac_seraph_enhance(&enhanced);
        const int selected=boss->lift==enhanced.lift && boss->max_climb==enhanced.max_climb &&
            boss->air_accel==enhanced.air_accel && boss->air_max==enhanced.air_max &&
            boss->ground_accel==enhanced.ground_accel && boss->ground_max==enhanced.ground_max;
        if (selected!=missions_seraph_enhanced()) goto done;
        SDL_Log("Seraph movement %s, pilot %s",selected ? "enhanced" : "standard",
                report->evade ? "back-left cruise" : "stationary");
    }
    acr_gen1_gimmicks_parse(stage->gimmicks ? stage->gimmicks : "",&b->gim);
    b->gim.stage = (int16_t)(map+1);
    acr_gen1_input pads[ACR_GEN1_MAX_FIGHTERS] = {0};
    acr_gen1_actions actions[ACR_GEN1_MAX_FIGHTERS] = {0};
    int steps = 0, deployed = 0, released = 0, locked = 0;
    const int start_only=report && report->start_only;
    const int mix_check = (map==3 && SDL_getenv("ACR_CHECK_CARRIER_AUDIO")) ||
                          ((map==3 || map==4) && SDL_getenv("ACR_CHECK_FILM_AUDIO"));
    if (mix_check && report && !start_only && !mission_mix_probe_begin(&audio,root,rate,map)) goto done;
    const int let_escape=map==7 && report && report->let_car_escape;
    int failure_line=0, deck_waited=0, deck_motion=0;
    int film_frames=0, breach=0, mt_fired=0;
    unsigned meteor_frames=0, meteor_hits=0, meteor_flight=0, meteor_sounds=0;
    unsigned actor_frames=0, actor_steps=0, actor_line=0, actor_tick=0;
    int actor_ap=0, actor_lines=0, actor_starts=0;
    int drop_frames=0, drop_hits=0, drop_ap=0;
    int drop_poses=0, drop_departed=0;
    uint32_t drop_tick=0;
    uint32_t film_serial=0, film_tick=0;
    const int limit = rate * (start_only ? 10 : (map==2 || map==5 || map==16) ? 540 : map==0 ? 360 : report ? 240 : map == 19 ? 120 : 10);
    int waypoint=SHAFT_ENTRY, engaged=0;
    berserk_route locks={0};
    if (map==2 && !berserk_start(&b->gim,&locks)) goto done;
    opening_route route={0};
    if (map==0 && !opening_start(&b->gim,&route)) goto done;
    unsigned seen=0;
    const int carrier=map==3 || map==5 || map==13;
    unsigned pose_passes=0, obstructed=0;
    int live_eye[3]={0}, live_focus[3]={1300,-250,20000};
    int fades=0, releases=0;
    unsigned intro_steps=0;
    int intro_lines=0, climb_lines=0;
    uint16_t ending_serial=0;
    int finale_lines=0, finale_steps[4]={0};
    uint16_t serial=0;
    while (steps < limit && !acr_gen1_battle_result(b,0)) {
        if (start_only) {
            acr_gen1_battle_step(b,pads,actions);
            ++steps;
            continue;
        }
        if (map==0) opening_input(b,&waypoint,pads,actions,route.generator);
        if (map==1) submarine_input(b,&waypoint,pads,actions);
        if (map==2) berserk_input(b,&locks,&waypoint,pads,actions);
        if (map==10) spaceship_input(b,&waypoint,pads,actions);
        if (map==11) pursuit_input(b,5,2750,pads,actions);
        if (map==13) pursuit_input(b,14,5000,pads,actions);
        if (map==14) pursuit_input(b,4,2200,pads,actions);
        if (map==15) tank_input(b,pads,actions);
        if (map==16 && !b->mission.run.actor_cut)
            intruders_input(b,&waypoint,pads,actions,steps-(int)actor_steps);
        if (map==17) pursuit_input(b,10,rate==22 ? 4000 : 2200,pads,actions);
        if (map==12) pursuit_input(b,9,2200,pads,actions);
        if (map==3) cannon_input(b,&waypoint,pads,actions,steps);
        if (map==6) marine_input(b,pads,actions);
        if (map==5) fortress_input(b,pads,actions);
        if (map==4) meteor_input(b,pads,actions);
        if (map==9) mine_input(b,&waypoint,pads,actions,steps);
        if (map==8) cavern_input(b,&waypoint,pads,actions);
        if (map==7) {
            files_input(b,&waypoint,pads,actions);
            /* Return down the approach corridor without firing. */
            if (let_escape && factory_event(b,"chase")>=0) {
                SDL_zero(pads[0]);
                SDL_zero(actions[0]);
                walk_to(f,8125-f->ac.x/64,-3450-f->ac.z/64,pads);
                pads[0].cruise=1;
            }
        }
        if (report && map==18) factory_input(b,&waypoint,&engaged,pads,actions);
        if (report && map==19 && deployed && released) {
            if (report->evade) {
                pads[0].move=pads[0].strafe=-1;
                pads[0].cruise=1;
            }
            actions[0].hard_lock=!f->hard_lock;
            actions[0].fire=actions[0].require_gun_lock=1;
        }
        const int finale=b->mission.run.finale_cut;
        const uint32_t prior_tick=b->tick_count, prior_script=b->mission.run.tick;
        const int intro=b->mission.run.intro_left;
        const int held=b->mission.run.actor_cut;
        acr_gen1_battle_step(b,pads,actions);
        if (map==16 && report) {
            const acr_gen1_mspec_run *r=&b->mission.run;
            if (mission_reader_radio(reader,r) && (r->radio==67 || r->radio==68)) {
                if (!r->actor_cut || r->radio!=67+actor_lines ||
                    r->actor_tick!=(actor_lines ? 180 : 45)) goto done;
                ++actor_lines;
            }
            if (r->actor_cut) {
                const acr_gen1_unit *boss;
                float eye[3], aim[3];
                if (!acr_gen1_film_actor(b,&boss) || boss->record!=30 || !boss->frozen ||
                    !acr_gen1_mspec_pad_locked(b) || !actor_camera(b,0,eye,aim)) goto done;
                if (!held) {
                    ++actor_starts;
                    actor_tick=r->tick;
                    film_tick=b->tick_count;
                    film_serial=b->shot_serial;
                    actor_ap=b->f[0].ap;
                }
                ++actor_steps;
                if (r->actor_tick>actor_frames || r->tick!=actor_tick || b->tick_count!=film_tick ||
                    b->shot_serial!=film_serial || b->f[0].ap!=actor_ap) goto done;
                if (r->actor_tick==actor_frames) ++actor_frames;
                float player[3];
                if (!intruders_player(b,stage->record1,player) ||
                    player[0]!=ACR_GX(r->actor_tick<120 ? 1925 : 1900) || player[1]!=3750 ||
                    player[2]!=(r->actor_tick<120 ? -2500 : -4600)) goto done;
                if (r->actor_tick==40 || r->actor_tick==150 || r->actor_tick==240) {
                    const int pt=r->actor_tick==40 ? 10 : r->actor_tick==150 ? 13 : 9;
                    const int16_t *v=b->mission.sections->point[pt].pos;
                    if (eye[0]!=ACR_GX(v[0]) || eye[1]!=-v[1] || eye[2]!=v[2]) goto done;
                }
                if (interrupt_actor && r->actor_tick==60) {
                    if (actor_lines!=1 || r->radio!=67) goto done;
                    SDL_Log("Intruders %d Hz: interrupted line 67 at frame 60",rate);
                    result=0;
                    goto done;
                }
            } else if (held) {
                if (actor_starts!=1 || actor_lines!=2 || actor_frames!=280 ||
                    actor_steps!=(280u*rate+21)/22 || acr_gen1_mspec_pad_locked(b) ||
                    r->tick!=actor_tick || b->tick_count!=film_tick || r->film_ev>=0) goto done;
                SDL_Log("Intruders %d Hz: %u steps, lines 67 and 68, AP %d",rate,actor_steps,actor_ap);
            }
        }
        if (map==4 && report) {
            const acr_gen1_mspec_run *r=&b->mission.run;
            if (!held && r->actor_cut) ++actor_starts;
            if (mission_reader_radio(reader,r) && r->radio==7) {
                if (!r->actor_cut || r->actor_tick!=10 || ++actor_lines!=1) goto done;
            }
            if (held && !r->actor_cut && (acr_gen1_mspec_pad_locked(b) ||
                r->tick!=actor_tick || b->tick_count!=film_tick || actor_lines!=1)) goto done;
        }
        if ((map==6 || map==15) && report) {
            const acr_gen1_mspec_run *r=&b->mission.run;
            if (intro) {
                float eye[3], look[3];
                if (!opening_camera(b,0,eye,look)) goto done;
                cam_push_out(b->stage,eye,60,100);
                const float dx=eye[0]-look[0], dz=eye[2]-look[2];
                if (dx*dx+dz*dz < 3000.f*3000.f) goto done;
                if (map==6 && (dx!=ACR_GX(7000) || dz!=-3000)) goto done;
                if (map==15 && r->intro_left<355) {
                    const int t=354-r->intro_left;
                    if ((t==0 && eye[0]!=ACR_GX(3413)) || (t==105 && eye[0]!=ACR_GX(-1950)) ||
                        (t==230 && eye[2]!=10000)) goto done;
                }
                ++intro_steps;
                if (r->tick || b->tick_count || b->shot_serial || !r->frozen) goto done;
            }
            if (mission_reader_radio(reader,r)) {
                if (r->radio==(map==6 ? 100 : 63)) {
                    if (r->intro_left!=(map==6 ? 199 : 344) || ++intro_lines!=1) goto done;
                } else if (map==6 && r->radio==36) {
                    if (!acr_gen1_marine_film(b) || b->mission.timer || ++climb_lines!=1) goto done;
                }
            }
        }
        if ((map==3 || map==6) && report) {
            const acr_gen1_mspec_run *r=&b->mission.run;
            if (r->radio==153) {
                if (!ending_serial) {
                    if (b->mission.end_ticks!=100 || r->radio_box || r->radio_waits ||
                        r->radio_left!=92 || factory_event(b,"win")<0) goto done;
                    ending_serial=r->radio_serial;
                } else if (ending_serial!=r->radio_serial) goto done;
            }
        }
        if (map==19) {
            const acr_gen1_mspec_run *r=&b->mission.run;
            if (finale) {
                if (finale>4 || prior_tick!=b->tick_count || prior_script!=r->tick) goto done;
                ++finale_steps[finale-1];
            }
            if (r->finale_cut) {
                float eye[3], look[3];
                if (!finale_camera(b,0,eye,look)) goto done;
                cam_push_out(b->stage,eye,60,100);
                const float dx=eye[0]-look[0], dz=eye[2]-look[2];
                if (dx*dx+dz*dz<50.f*50.f) goto done;
            }
            if (mission_reader_radio(reader,r) && r->radio>=115 && r->radio<=118) {
                if (r->radio!=115+finale_lines || r->finale_cut!=finale_lines+1 ||
                    r->finale_tick!=(finale_lines==1 ? 5 : 10)) goto done;
                ++finale_lines;
            }
        }
        if (audio.active && !mission_mix_probe_step(&audio,b)) goto done;
        if (carrier && report && b->mission.run.tick>pose_passes && pose_passes<382u+(map==13?100u:0u)) {
            /* Compare stateless playback to the live ship, one step at a time. */
            int eye[3], focus[3];
            const int camera=acr_gen1_convoy_camera(b,eye,focus);
            if (camera!=(map==13 && pose_passes<380)) {
                SDL_Log("Carrier %d pass %u camera %d",map,pose_passes,camera);
                goto done;
            }
            if (camera) {
                const unsigned pass=pose_passes;
                float view[3], aim[3];
                if (!convoy_camera(b,view,aim)) goto done;
                float from[3];
                insertion_clip_origin(b,aim,from);
                const int32_t a[]={(int32_t)from[0],-(int32_t)from[1],(int32_t)from[2]};
                const int32_t z[]={(int32_t)view[0],-(int32_t)view[1],(int32_t)view[2]};
                int32_t hit;
                if (acr_gen1_stage_segment(b->stage,a,z,&hit)) ++obstructed;
                const int follow[]={-750,-300,0}, pan[]={2000,-1500,-1500};
                for (int j=0;j<b->units;++j) {
                    const acr_gen1_unit *ship=&b->unit[j];
                    if (ship->record!=15) continue;
                    const int p[]={ACR_GX(ship->x/64),ship->y/64,ship->z/64};
                    for (int k=0;k<3;++k) {
                        if (pass<200) live_eye[k]=p[k]+follow[k];
                        else if (pass<300) live_eye[k]+=(p[k]+pan[k]-live_eye[k])>>5;
                        if (pass>=100 && pass<370) {
                            const int goal=pass<220 ? b->mission.sections->point[26].pos[k] : p[k];
                            live_focus[k]+=(goal-live_focus[k])>>5;
                        }
                        if (eye[k]!=live_eye[k] || focus[k]!=live_focus[k]) {
                            SDL_Log("Convoy pass %u axis %d got %d/%d expected %d/%d",pass,k,
                                    eye[k],focus[k],live_eye[k],live_focus[k]);
                            goto done;
                        }
                    }
                }
                if (!pass || pass==100 || pass==200 || pass==220 || pass==379)
                    SDL_Log("Convoy pass %u eye %d %d %d focus %d %d %d",pass,
                            eye[0],eye[1],eye[2],focus[0],focus[1],focus[2]);
            }
            const int t=(int)pose_passes-(map==13?100:0);
            const int clip=t<140 || t>380 ? 0 : t<220 || t>=301 ? 1 : 2;
            const int length=clip==1 ? 26 : 24;
            int expected=t<220 ? t-140 : t<=280 ? t-220 : t<=300 ? 24-(t-281) : 26-(t-301);
            if (expected<0) expected=0;
            if (expected>length) expected=length;
            int found=0;
            for (int j=0;j<units->objects;++j) {
                const demo_unit_object *o=&units->object[j];
                if (o->record!=b->mission.run.carrier_record || o->model<0 || o->unit<0) continue;
                const acr_anim_set *set=&units->model[o->model].anims;
                int an=0;
                float frame=0;
                const int playing=carrier_pose(b,&b->unit[o->unit],set,&an,&frame);
                if (playing!=(clip!=0) || an!=clip || (clip && frame!=(float)expected)) {
                    SDL_Log("Carrier %d pass %d clip %d frame %g expected %d/%d",map,t,an,(double)frame,clip,expected);
                    goto done;
                }
                ++found;
            }
            if (found!=1 || ++pose_passes!=b->mission.run.tick) {
                SDL_Log("Carrier %d tick %u matches %d",map,b->mission.run.tick,found);
                goto done;
            }
        }
        if (map==4 && report && b->mission.run.actor_cut) {
            const acr_gen1_mspec_run *r = &b->mission.run;
            const acr_gen1_unit *actor;
            const acr_gen1_actor_shot *shot = acr_gen1_film_actor(b,&actor);
            float eye[3], aim[3], probe[3];
            if (!shot || shot->animation!=48 || actor->record!=4 || !actor_camera(b,0,eye,aim) ||
                !acr_gen1_mspec_pad_locked(b) || actor->ap<=0) goto done;
            if (!actor_steps++) {
                actor_tick=r->tick;
                film_tick=b->tick_count;
                film_serial=b->shot_serial;
                actor_ap=b->f[0].ap;
                int posed=0;
                for (int i=0;i<units->objects;++i) {
                    const demo_unit_object *o=&units->object[i];
                    if (o->record==4 && o->model>=0 && o->unit>=0 && &b->unit[o->unit]==actor &&
                        units->model[o->model].anims.anim[48].frames==1) ++posed;
                }
                if (posed!=1) goto done;
            }
            if (b->tick_count!=film_tick || r->tick!=actor_tick || film_serial!=b->shot_serial ||
                actor_ap!=b->f[0].ap || r->actor_tick>actor_frames) goto done;
            if (actor_frames==r->actor_tick) {
                if (r->radio==7 && !actor_line++) {
                    if (actor_frames!=10) goto done;
                }
                if (eye[0]-aim[0]!=ACR_GX(-700) || eye[1]!=250 || eye[2]-aim[2]!=350 || aim[1]!=0 ||
                    (!actor_frames && (aim[0]!=ACR_GX(-13000) || aim[2]!=10000)) ||
                    (actor_frames==75 && (aim[0]!=ACR_GX(-10500) || aim[2]!=7000)) ||
                    (actor_frames==149 && (aim[0]!=ACR_GX(-8035) || aim[2]!=4041))) {
                    SDL_Log("Actor camera mismatch %.0f %.0f %.0f",eye[0],eye[1],eye[2]);
                    goto done;
                }
                insertion_clip_origin(b,aim,probe);
                const int32_t from[]={(int32_t)probe[0],-(int32_t)probe[1],(int32_t)probe[2]};
                const int32_t to[]={(int32_t)eye[0],-(int32_t)eye[1],(int32_t)eye[2]};
                int32_t hit;
                if (acr_gen1_stage_segment(b->stage,from,to,&hit)) {
                    SDL_Log("Actor shot blocked at %d",hit);
                    goto done;
                }
                ++actor_frames;
            }
            if (interrupt_actor && r->actor_tick==35) {
                if (actor_starts!=1 || actor_lines!=1 || r->radio!=7 || actor_line!=26) goto done;
                SDL_Log("Regulon %d Hz: stopped during line 7 at film tick 35, AP %d",rate,actor_ap);
                result=0; /* no battle outcome and no settlement */
                goto done;
            }
        }
        if (map==4 && report && b->mission.run.tick>meteor_frames && meteor_frames<507) {
            const unsigned t=meteor_frames++;
            float view[3], aim[3];
            const int shot=meteor_camera(b,0,view,aim);
            if (b->mission.run.tick!=meteor_frames || shot!=(t<150 ? 1 : t<396 ? 2 : t<470 ? 1 : 0) ||
                acr_gen1_mspec_frozen(b)!=(t<506)) {
                SDL_Log("Meteor pass %u shot %d hold %d",t,shot,acr_gen1_mspec_frozen(b));
                goto done;
            }
            if (shot) {
                if (aim[0]!=0 || aim[1]!=0 || aim[2]!=-3000 || view[0]!=ACR_GX(500) ||
                    (t==0 && view[1]!=4000) || (t==120 && view[1]!=450) ||
                    (t<=140 && view[2]!=-15000) || (t>=220 && view[1]!=450) ||
                    (t==305 && view[2]!=-10500)) goto done;
                float probe[3];
                insertion_clip_origin(b,aim,probe);
                const int32_t from[]={(int32_t)probe[0],-(int32_t)probe[1],(int32_t)probe[2]};
                const int32_t to[]={(int32_t)view[0],-(int32_t)view[1],(int32_t)view[2]};
                int32_t hit;
                if (acr_gen1_stage_segment(b->stage,from,to,&hit)) ++meteor_hits;
            }
            acr_gen1_film_model fx[ACR_GEN1_FILM_MODELS];
            const int pieces = acr_gen1_film_models(b,0,fx,ACR_GEN1_FILM_MODELS);
            const int wave = t>=396 && t<436;
            const int tail = t<=150 || t>=460 ? 0 : t<214 ? (int)t-150 : t<=396 ? 64 : 460-(int)t;
            if (pieces != (shot==2) + wave + tail || (wave && fx[0].slot!=73) ||
                (tail && fx[pieces-1].slot!=75) || (shot==2 && fx[0].slot!=72)) goto done;
            if (t == 396) {
                const acr_gen1_fall *fall = &b->mission.run.fall;
                SDL_Log("Meteor contact %d Hz: tick %u at %d %d %d", rate, fall->contact,
                        fall->center[0], fall->center[1], fall->center[2]);
                if (fall->contact != t || fall->center[0] != 96 || fall->center[1] != -812 ||
                    fall->center[2] != -2354) goto done;
            }
            if (shot==2) {
                if (!units->extra.area || !units->extra.tri_count || units->extra.area[0]!=0) goto done;
                ++meteor_flight;
            }
        }
        if (map==3 && report) {
            float eye[3], aim[3];
            const int shot=tollkeeper_camera(b,eye,aim);
            if (shot!=acr_gen1_tollkeeper_film(b)) goto done;
            /* Include departure after control, through the last reverse clip. */
            if (drop_frames && !drop_departed) {
                for (int j=0;j<units->objects;++j) {
                    const demo_unit_object *o=&units->object[j];
                    if (o->record!=4 || o->model<0 || o->unit<0) continue;
                    const acr_gen1_unit *ship=&b->unit[o->unit];
                    const int pass=(int)ship->age-1;
                    if (pass<140 || pass<140+drop_poses) continue;
                    const int clip=pass<220 || pass>=315 ? 1 : 2;
                    int expected=pass<220 ? pass-140 : pass<295 ? pass-220 :
                                 pass<315 ? 24-(pass-295) : 26-(pass-315);
                    const int limit=clip==1 ? 26 : 24;
                    if (expected>limit) expected=limit;
                    if (expected<0) expected=0;
                    int an=0;
                    float at=0;
                    if (pass!=140+drop_poses ||
                        !carrier_pose(b,ship,&units->model[o->model].anims,&an,&at) ||
                        an!=clip || at!=(float)expected) {
                        SDL_Log("Toll-Keeper pass %d pose %d/%g expected %d/%d",pass,an,(double)at,clip,expected);
                        goto done;
                    }
                    ++drop_poses;
                    if (pass==394) drop_departed=1;
                }
            }
            if (shot) {
                const int frame=b->mission.timer;
                if (!drop_frames) { drop_tick=b->mission.run.tick; drop_ap=f->ap; }
                if (!acr_gen1_mspec_frozen(b) || b->mission.run.tick!=drop_tick ||
                    f->ap!=drop_ap || frame>drop_frames || frame<drop_frames-1) goto done;
                if (frame==drop_frames) {
                    const int32_t a[]={(int32_t)aim[0],-(int32_t)aim[1],(int32_t)aim[2]};
                    const int32_t z[]={(int32_t)eye[0],-(int32_t)eye[1],(int32_t)eye[2]};
                    int32_t hit;
                    if (acr_gen1_stage_segment(b->stage,a,z,&hit)) ++drop_hits;
                    ++drop_frames;
                }
            }
        }
        if (map==6 && report) {
            float eye[3]={0}, look[3]={0}, splash[3]={0};
            const int shot=marine_camera(b,eye,look);
            if (acr_gen1_marine_film(b)) {
                const int frame=b->mission.timer;
                if (!acr_gen1_mspec_frozen(b) || shot!=(frame<=144?1:2)) goto done;
                if (!film_frames) { film_serial=b->shot_serial; film_tick=b->tick_count; }
                if (b->shot_serial!=film_serial || b->tick_count!=film_tick) goto done;
                if (frame==film_frames) {
                    const int32_t a[3]={(int32_t)look[0],(int32_t)-look[1],(int32_t)look[2]};
                    const int32_t c[3]={(int32_t)eye[0],(int32_t)-eye[1],(int32_t)eye[2]};
                    int32_t hit;
                    if (acr_gen1_stage_segment(b->stage,a,c,&hit)) {
                        SDL_Log("Marine shot %d obstructed at frame %d, fraction %d",shot,frame,hit);
                        goto done;
                    }
                    int cue=mission_cue(b,b->mission.run.tick-1,splash);
                    if (cue==CUE_BREACH) {
                        if (frame!=120 || splash[0]!=ACR_GX(300) || splash[1]!=0 ||
                            splash[2]<7558 || splash[2]>7559) goto done;
                        ++breach;
                    }
                    ++film_frames;
                }
            } else if (shot) goto done;
            else if (film_frames && !mt_fired) {
                for (int j=0;j<b->units;++j) if (b->unit[j].record==6)
                    for (int k=0;k<ACR_GEN1_MAX_SHOTS;++k)
                        if (b->shot[k].active && b->shot[k].owner==ACR_GEN1_UNIT(j) &&
                            b->shot[k].serial>film_serial) mt_fired=1;
            }
        }
        if (map==6 && report && !deck_motion && factory_event(b,"mts_down")>=0) {
            const int first=acr_gen1_door_find(&b->gim,132), second=acr_gen1_door_find(&b->gim,133);
            if (first<0 || second<0) goto done;
            const acr_gen1_door *a=&b->gim.door[first], *other=&b->gim.door[second];
            if (a->radio || other->radio) goto done;
            if (factory_event(b,"deck_open")<0) {
                if (a->stays_open!=4 || other->stays_open!=4) goto done;
                if (!a->state && !other->state) deck_waited=1;
            } else {
                if (!deck_waited || !a->state || a->count>=a->ticks ||
                    a->stays_open!=3 || other->stays_open!=3) goto done;
                SDL_Log("Marine door 132 at %d Hz: triggered at travel %d/%d after %d hook ticks",
                        rate,a->count,a->ticks,factory_event(b,"deck_open")-factory_event(b,"mts_down"));
                deck_motion=1;
            }
        }
        if (map==7 && report && b->mission.run.tick) {
            const int chasing=factory_event(b,"chase")>=0 && factory_event(b,"escape")<0;
            for (int k=0;k<b->units;++k) {
                const acr_gen1_unit *car=&b->unit[k];
                if (car->record==5 && car->ap>0 && !!car->frozen==chasing) goto done;
            }
            if (b->mission.run.radio==158 && b->mission.run.radio_box==200) failure_line=1;
        }
        /* Mirror the desktop Raven event consumer without touching disk. */
        if (report && report->ladder) {
            const acr_gen1_mspec_run *run=&b->mission.run;
            if ((uint16_t)(run->out_serial-serial)>ACR_GEN1_MSPEC_OUTBOX) goto done;
            while (serial!=run->out_serial) {
                int slot=serial++%ACR_GEN1_MSPEC_OUTBOX;
                if (map == 4 && run->out[slot].kind == ACR_MSO_SOUND && run->out[slot].v == 7) {
                    if (run->tick != 397 || !run->frozen) goto done;
                    ++meteor_sounds;
                }
                if (carrier && run->out[slot].kind==ACR_MSO_FADE_IN) {
                    if (run->tick!=1 || run->out[slot].v!=20 || !run->frozen) goto done;
                    ++fades;
                }
                if (carrier && run->out[slot].kind==ACR_MSO_SOUND && run->out[slot].v==183) {
                    if (run->tick!=(map==13 ? 361u : 261u) || !run->frozen) goto done;
                    ++releases;
                }
                if (run->out[slot].kind!=ACR_MSO_RAVEN) continue;
                int rank=run->out[slot].v;
                const acr_gen1_arena_ladder *live=&report->ladder->a[ACR_GEN1_ARENA_MOA];
                if (rank<1 || rank>=live->places || live->hidden[rank-1]) goto done;
                arena_mission_raven(rank);
                int cleared=report->ladder->moa_cleared;
                if (!!live->hidden[rank-1]==cleared) goto done;
                SDL_Log("Map %d Raven %d, hidden %d",map,rank,live->hidden[rank-1]);
            }
        }
        for (int i=0;i<b->units;++i) {
            const acr_gen1_unit *u=&b->unit[i];
            if (u->active && u->ap>0 && u->record>=4 && u->record<=30) seen|=1u<<(u->record-4);
        }
        ++steps;
        if (map==2) berserk_observe(b,&locks,steps);
        if (map==0) opening_observe(&b->gim,&route,steps);
        if (map != 19) continue;
        /* At 60 Hz two steps precede the first script tick. Count only
         * the actual locked-to-unlocked transition after descent begins. */
        if (acr_gen1_mspec_pad_locked(b)) locked = 1;
        else if (locked && !released) released = steps;
        if (locked && factory_event(b,"boss_down")<0) {
            const int live=factory_event(b,"intro")>=0;
            if (live!=!!released) goto done;
            int found=0;
            for (int k=0; k<b->units; ++k) {
                const acr_gen1_unit *u=&b->unit[k];
                if (u->record!=4 || !u->active) continue;
                if (!!u->frozen==live) goto done;
                if (!deployed) deployed=steps;
                ++found;
            }
            if (found!=1) goto done;
        }
    }
    SDL_Log("map %d at %d Hz: %d steps, %d units, %d enemy AC records, AP %d, result %d",
            map,rate,steps,b->units,b->eacs,f->ap,acr_gen1_battle_result(b,0));
    result = acr_gen1_battle_result(b,0);
    if (map==19 && !start_only) {
        const int ticks[]={120,80,96,130};
        SDL_Log("Finale %d Hz, %d lines, film steps %d %d %d %d",rate,finale_lines,
                finale_steps[0],finale_steps[1],finale_steps[2],finale_steps[3]);
        if (finale_lines!=4) { result=-1; goto done; }
        for (int i=0;i<4;++i)
            if (finale_steps[i]!=(ticks[i]*rate+21)/22) { result=-1; goto done; }
    }
    if (map==4 && result!=1) {
        int32_t pos[]={ACR_GX(f->ac.x/64),f->ac.y/64,f->ac.z/64};
        SDL_Log("Meteor failure at %d %d %d area bits %d",pos[0],pos[1],pos[2],acr_gen1_mspec_area_bits(b,pos));
    }
    if (start_only) {
        if (steps!=limit || result || f->ap<=0) result=-1;
    } else if (report) {
        report->ap=f->ap;
        report->maximum=f->ap_max;
        report->ammo_cost=acr_gen1_mission_ammo_cost(f);
        SDL_Log("map %d ammo %d/%d",map,f->ammo[0],f->weapon[0].ammo);
        if (carrier && report->ladder && result==1) {
            const int control=b->mission.run.control_at;
            SDL_Log("Carrier %d at %d Hz: %u pose samples",map,rate,pose_passes);
            if (map==13) SDL_Log("Convoy at %d Hz: %u of 380 camera rays obstructed",rate,obstructed);
            if (obstructed || pose_passes!=(map==13?482u:382u)) result=-1;
            SDL_Log("Carrier %d at %d Hz: fades %d, release sounds %d, control tick %d",
                    map,rate,fades,releases,control);
            if (fades!=1 || releases!=1 || control!=(map==13 ? 380 : 280) ||
                factory_event(b,"fade_in")!=0 || (map!=3 && factory_event(b,"reinforce")<control)) result=-1;
        }
        if ((map==7 || map==19) && result==1) {
            int smoke=0, blasts=0;
            float pos[3];
            for (uint32_t t=0; t<b->mission.run.tick; ++t) {
                int cue=mission_cue(b,t,pos);
                if (cue==CUE_SMOKE) {
                    ++smoke;
                    if (map!=7 || pos[0]!=ACR_GX((t&1)?9075:7175) || pos[1]!=-3013 || pos[2]!=-3550) result=-1;
                } else if (cue==CUE_LIFT_BLAST) {
                    ++blasts;
                    if (map!=19 || t!=642 || pos[0]!=ACR_GX(1250) || pos[1]!=8500 || pos[2]!=1250) result=-1;
                }
            }
            if ((map==7 && (!smoke || smoke!=(int)b->mission.run.tick)) || (map==19 && blasts!=1)) result=-1;
            SDL_Log("Map %d cues at %d Hz: smoke %d, lift blasts %d",map,rate,smoke,blasts);
        }
        if ((map==3 || map==6) && result==1) {
            const acr_gen1_mspec_run *r=&b->mission.run;
            if (!ending_serial || r->radio_serial!=ending_serial || r->radio>=0 || r->radio_waits) result=-1;
            else SDL_Log("Map %d at %d Hz completed line 153 once",map,rate);
        }
        if (map==10 && result==1 && !spaceship_evidence(b)) result=-1;
        if (map==11 && result==1 && ((seen&3)!=3 || factory_event(b,"win")<0)) result=-1;
        if (map==13 && result==1) {
            int waves=factory_event(b,"reinforce"), down=factory_event(b,"all_down");
            int win=factory_event(b,"win");
            SDL_Log("Transports ticks: reinforce %d, all down %d, win %d, seen %x",waves,down,win,seen);
            if ((seen&2047)!=2047 || waves<0 || down<=waves || win!=down+29 ||
                factory_event(b,"escape")>=0) result=-1;
        }
        if (map==14 && result==1 && (!(seen&1) || factory_event(b,"timeout")>=0 ||
            factory_event(b,"win")<0)) result=-1;
        if (map==15 && result==1 && !tank_evidence(b,seen)) result=-1;
        if (map==16 && result==1 && (actor_frames!=280 || !intruders_evidence(b,seen))) result=-1;
        if (map==3 && result==1) {
            SDL_Log("Toll-Keeper at %d Hz: %d film samples, %d blocked rays, AP held at %d",
                    rate,drop_frames,drop_hits,drop_ap);
            SDL_Log("Toll-Keeper at %d Hz: %d carrier pose samples",rate,drop_poses);
            if (drop_poses!=255 || drop_frames!=ACR_TOLLKEEPER_PASSES || drop_hits || !cannon_evidence(b,seen)) result=-1;
        }
        if ((map==6 || map==15) && result==1) {
            const unsigned ticks=map==6 ? 220u : 355u;
            float eye[3], look[3];
            if (opening_camera(b,0,eye,look)) result=-1;
            SDL_Log("Map %d opening at %d Hz, %u steps, %d intro and %d climb lines",
                    map,rate,intro_steps,intro_lines,climb_lines);
            if (intro_steps!=(ticks*rate+21)/22 || intro_lines!=1 || climb_lines!=(map==6) ||
                b->mission.run.control_at!=ACR_GEN1_MSPEC_START_TICKS) result=-1;
        }
        if (map==6 && result==1) {
            SDL_Log("Marine film at %d Hz: samples %d, breach %d, MT fired %d",rate,film_frames,breach,mt_fired);
            if (!deck_motion || film_frames!=271 || breach!=1 || !mt_fired || !marine_evidence(b,seen)) result=-1;
        }
        if (map==5 && result==1 && !fortress_evidence(b,seen)) result=-1;
        if (map==1 && result==1 && !submarine_evidence(b,seen)) result=-1;
        if (map==2 && result==1 && !berserk_evidence(b,&locks)) result=-1;
        if (map==9 && result==1 && !mine_evidence(b,seen)) result=-1;
        if (map==12 && result==1 && !assist_evidence(b,seen)) result=-1;
        if (map==17 && result==1 && !laboratory_evidence(b,seen)) result=-1;
        if (map==8 && result==1 && !cavern_evidence(b,seen)) result=-1;
        if (let_escape) {
            const int chase=factory_event(b,"chase"), escape=factory_event(b,"escape");
            int car_ap=0;
            for (int k=0;k<b->units;++k)
                if (b->unit[k].record==5 && b->unit[k].active) car_ap=b->unit[k].ap;
            SDL_Log("Escape at %d Hz: chase %d, escape %d, car AP %d, failure line %d",
                    rate,chase,escape,car_ap,failure_line);
            if (factory_event(b,"car_parked")!=0 || chase<=0 || escape-chase!=1529 ||
                !failure_line || car_ap<=0 || f->ap<=0 || !(b->mission.run.route_done&1) ||
                factory_event(b,"win")>=0 || b->mission.result!=ACR_GEN1_MISSION_FAILED) result=-1;
        } else if (map==7 && result==1 && !files_evidence(b,seen)) result=-1;
        if (map==4 && result==1) {
            SDL_Log("Meteor film %d Hz: %u flight passes, %u blocked rays, control %d",rate,meteor_flight,meteor_hits,b->mission.run.control_at);
            SDL_Log("Regulon %d Hz: %u film ticks, %u steps, %u line ticks, AP %d",rate,actor_frames,actor_steps,actor_line,actor_ap);
            if (actor_starts!=1 || actor_lines!=1 || actor_frames!=150 || actor_steps!=(rate==22?150u:410u) || actor_line!=112 ||
                factory_event(b,"line8")!=factory_event(b,"regulon")+19) result=-1;
            if (meteor_frames!=507 || meteor_flight!=246 || meteor_sounds!=1 || meteor_hits || b->mission.run.control_at!=506 ||
                factory_event(b,"meteor_launch")!=150 || factory_event(b,"impact")!=400 ||
                factory_event(b,"crater")!=470 || !meteor_evidence(b,seen)) result=-1;
        }
        if (map==0 && result==1 && !opening_evidence(b,&route)) result=-1;
        if (map>=18 && result==1 && (!factory_evidence(b,map,seen) ||
            (map==19 && (!released || !deployed || deployed>=released)))) result=-1;
    } else if (map == 19) {
        SDL_Log("finale: controls released %d, record 4 deployed %d, events %x",released,deployed,
                (unsigned)b->mission.run.fired);
        if (!released || !deployed || released>=steps || deployed>=steps || f->ap>0) result = -1;
    } else if (steps != limit) result = -1;
done:
    if (audio.active && !mission_mix_probe_end(&audio,interrupt_actor)) result=-1;
    if (units) demo_units_free(units);
    if (stage && stage->ok) demo_stage_free(stage);
    SDL_free(loadout); SDL_free(stage); SDL_free(units); SDL_free(b);
    return result;
}

static int check_map(const char *root, int map, int rate, factory_report *report) {
    mission_reader reader={0};
    if (report && !report->start_only && ((map==4 && SDL_getenv("ACR_CHECK_REGULON_RETRY")) ||
        (map==16 && SDL_getenv("ACR_CHECK_INTRUDERS_RETRY")))) {
        /* Stop during the first actor line. Reuse the desktop reader for a
         * fresh stage, with no result delivered for the interrupted sortie. */
        const int credits=M.h->credits, chapter=g_record.moa.chapter, sorties=g_record.sorties;
        factory_report first=*report;
        if (check_attempt(root,map,rate,&first,&reader,1)!=0 || !reader.radio ||
            M.h->credits!=credits || g_record.moa.chapter!=chapter || g_record.sorties!=sorties) return -1;
    }
    return check_attempt(root,map,rate,report,&reader,0);
}

typedef struct opening_contract {
    const char *id;
    int map, reward, next_offer;
} opening_contract;

/* Reports update hangar credits in memory. Round-trip the mission record
 * separately after each sortie, leaving the hangar intact. */
static int check_contract(const char *root, int rate, const opening_contract *contract, unsigned wins,
                          acr_gen1_arena *ladder) {
    const int replay=g_record.moa.finished;
    const int prior_chapter=g_record.moa.chapter, points=g_record.moa.points;
    const int map=contract->map;
    const char *id=contract->id;
    const int credits=M.h->credits;
    factory_report report={0};
    report.ladder=ladder;
    CHAIN_CHECK(missions_launch(id) && M.fly_offered && M.fly.map==map);
    const int result=check_map(root,map,rate,&report);
    CHAIN_CHECK(result==1);
    CHAIN_CHECK(missions_fight_over(result,report.ap,report.maximum,report.ammo_cost,0));
    SDL_Log("%s: reward %d, ammo %d, repair %d, balance %d, credits %d, points %d",
            id,M.rep.reward,M.rep.ammo,M.rep.repair,M.rep.balance,M.h->credits,g_record.moa.points);
    CHAIN_CHECK(M.screen==MS_REPORT && M.rep.success && M.rep.reward==contract->reward);
    CHAIN_CHECK(report.ammo_cost>0 && M.rep.ammo==-report.ammo_cost && M.rep.repair<0);
    const int gift=(map==8 || map==9) ? ACR_GEN1_MOA_GIFT_CREDITS : 0;
    CHAIN_CHECK(M.rep.gift_paid==gift && M.rep.gift_booked==(gift>0));
    CHAIN_CHECK(M.rep.balance==M.rep.reward+M.rep.ammo+M.rep.repair &&
                M.rep.credits==credits+M.rep.balance+gift && M.h->credits==M.rep.credits);
    CHAIN_CHECK(input(GA_OK)==MC_NONE && input(GA_OK)==MC_LEAVE && missions_take_home_open());
    static char save[65536];
    size_t n=acr_gen1_mission_record_write(&g_record,save,sizeof save);
    CHAIN_CHECK(n && n<sizeof save);
    SDL_zero(g_record);
    acr_gen1_mission_record_read(&g_record,save);
    CHAIN_CHECK(g_record.moa.chapter==prior_chapter+!replay && g_record.moa.points==points+(replay ? 0 : 4));
    CHAIN_CHECK(g_record.sorties==wins && g_record.successes==wins && !g_record.failures);
    CHAIN_CHECK(acr_gen1_mission_flags(&g_record,id)==ACR_GEN1_MISSION_DONE_BIT);
    acr_gen1_moa_marks marks;
    acr_gen1_moa_marks_of(&g_record,marks);
    CHAIN_CHECK(acr_gen1_moa_offered(&g_record.moa,&M.moa_t,marks,map)==replay);
    if (contract->next_offer>=0) {
        CHAIN_CHECK(acr_gen1_moa_offered(&g_record.moa,&M.moa_t,marks,contract->next_offer));
    } else {
        for (int slot=0;slot<ACR_GEN1_MOA_SLOTS;++slot)
            CHAIN_CHECK(!acr_gen1_moa_offered(&g_record.moa,&M.moa_t,marks,slot));
    }
    return 0;
}

/* Both the chapter fixture and the full route fly the same chain.
 * Count against the actual record and preserve all earlier bookings. */
static int fly_factory_pair(const char *root, int rate, int enhanced) {
    const unsigned prior=g_record.sorties;
    const int credits=M.h->credits;
    const int replay=g_record.moa.finished;
    const int retry=enhanced && !replay;
    CHAIN_CHECK(g_record.moa.chapter==(replay ? 22 : 21) && g_record.successes==prior && !g_record.failures);
    /* The stationary control loses to enhanced Seraph. Reload the loss,
     * fly Factory again and change only the finale movement inputs. */
    for (int attempt=0;attempt<=retry;++attempt) {
        const int retry_due=retry && !attempt;
        CHAIN_CHECK(missions_launch("MOA-18") && M.fly_offered && M.fly.map==18);
        for (int map=18;map<=19;++map) {
            factory_report report={0};
            report.evade=map==19 && enhanced && !retry_due;
            const int result=check_map(root,map,rate,&report);
            CHAIN_CHECK(result==(map==19 && retry_due ? 2 : 1));
            if (result==2) CHAIN_CHECK(!report.ap);
            const int booked=missions_fight_over(result,report.ap,report.maximum,report.ammo_cost,0);
            if (map==18) {
                CHAIN_CHECK(!booked && g_record.sorties==prior+attempt && missions_take_chain());
                CHAIN_CHECK(M.chained && M.fly_offered && M.fly.map==19);
                CHAIN_CHECK(missions_seraph_enhanced()==enhanced);
            } else CHAIN_CHECK(booked && !missions_take_chain());
        }
        const unsigned flags=(retry ? ACR_GEN1_MISSION_FAILED_BIT : 0) |
                             (retry_due ? 0 : ACR_GEN1_MISSION_DONE_BIT);
        CHAIN_CHECK(g_record.sorties==prior+attempt+1 && g_record.successes==prior+!retry_due &&
                    g_record.failures==retry);
        CHAIN_CHECK(acr_gen1_mission_flags(&g_record,"MOA-18")==flags);
        CHAIN_CHECK(!acr_gen1_mission_flags(&g_record,"MOA-19"));
        CHAIN_CHECK((M.screen==MS_ENDING)==(!retry_due && !replay));
        static char save[65536];
        size_t n=acr_gen1_mission_record_write(&g_record,save,sizeof save);
        CHAIN_CHECK(n && n<sizeof save);
        SDL_zero(g_record);
        acr_gen1_mission_record_read(&g_record,save);
        CHAIN_CHECK(g_record.moa.chapter==(retry_due ? 21 : 22));
        CHAIN_CHECK(g_record.sorties==prior+attempt+1 && g_record.successes==prior+!retry_due &&
                    g_record.failures==retry);
        CHAIN_CHECK(acr_gen1_mission_flags(&g_record,"MOA-18")==flags);
        CHAIN_CHECK(!acr_gen1_mission_flags(&g_record,"MOA-19"));
        CHAIN_CHECK(M.h->credits==credits);
        CHAIN_CHECK(missions_resume_ending()==(!retry_due && !replay));
        if (retry_due || replay) CHAIN_CHECK(missions_take_home_now());
    }
    SDL_Log("Native Factory pair passed at %d Hz, enhanced=%d, total bookings=%u",
            rate,enhanced,(unsigned)g_record.sorties);
    return 0;
}

/* Enhanced selection requires all earlier marks, including mutually
 * exclusive offers. Seed only those flags in a synthetic chapter fixture.
 * Counters start at zero and measure the two maps actually flown here. */
static int check_factory_pair(const char *root, int rate, int enhanced) {
    SDL_zero(g_record);
    g_record.moa.chapter=21;
    if (enhanced) {
        for (int i=0;i<ACR_GEN1_MOA_FACTORY;++i) {
            SDL_snprintf(g_record.id[i],sizeof g_record.id[i],"MOA-%02d",i);
            g_record.flags[i]=ACR_GEN1_MISSION_DONE_BIT;
            ++g_record.n;
        }
    }
    return fly_factory_pair(root,rate,enhanced);
}

/* After resuming the earned ending, exercise the real Continue action.
 * The same desktop ladder has handled every promotion and Raven event. */
static int check_ending(acr_gen1_arena *ladder) {
    enum { MOA=ACR_GEN1_ARENA_MOA };
    CHAIN_CHECK(M.screen==MS_ENDING && !g_record.moa.finished);
    CHAIN_CHECK(!ladder->moa_cleared && acr_gen1_arena_rank(ladder,MOA)==2);
    const int credits=M.h->credits;
    missions_take_save();
    M.ending_ms=ENDING_MIN_MS-1;
    int early=input(GA_OK);
    int held=M.screen==MS_ENDING && !g_record.moa.finished;
    M.ending_ms=ENDING_MIN_MS;
    int accepted=input(GA_OK);
    CHAIN_CHECK(early==MC_NONE && held && accepted==MC_LEAVE);
    CHAIN_CHECK(M.screen==MS_LIST && missions_take_home_open() && !missions_take_home_open());
    CHAIN_CHECK(missions_take_save() && !missions_take_save());
    CHAIN_CHECK(ladder->moa_cleared && arena_moa_rank()==2);
    static char save[65536];
    size_t n=acr_gen1_arena_write(ladder,save,sizeof save);
    CHAIN_CHECK(n && n<sizeof save);
    SDL_zero(*ladder);
    CHAIN_CHECK(acr_gen1_arena_read(ladder,save) && ladder->moa_cleared);
    CHAIN_CHECK(!acr_gen1_arena_game_end(ladder));
    const acr_gen1_arena_ladder *l=&ladder->a[MOA];
    CHAIN_CHECK(l->wins==19 && l->losses==1 && l->challenges==20);
    for (int disc=1;disc<l->places;++disc)
        CHAIN_CHECK(!!l->hidden[disc-1]==(disc==1));
    n=acr_gen1_mission_record_write(&g_record,save,sizeof save);
    CHAIN_CHECK(n && n<sizeof save);
    SDL_zero(g_record);
    acr_gen1_mission_record_read(&g_record,save);
    CHAIN_CHECK(g_record.moa.finished && !missions_resume_ending());
    CHAIN_CHECK(g_record.moa.chapter==22 && g_record.moa.points==100);
    CHAIN_CHECK(g_record.sorties==16 && g_record.successes==16 && !g_record.failures);
    CHAIN_CHECK(M.h->credits==credits);
    acr_gen1_moa_marks marks;
    acr_gen1_moa_marks_of(&g_record,marks);
    int done=0;
    for (int slot=0;slot<ACR_GEN1_MOA_SLOTS;++slot) {
        CHAIN_CHECK(acr_gen1_moa_offered(&g_record.moa,&M.moa_t,marks,slot));
        if (marks[slot]&ACR_GEN1_MISSION_DONE_BIT) ++done;
    }
    CHAIN_CHECK(done==16 && acr_gen1_arena_rank(ladder,MOA)==2);
    CHAIN_CHECK(acr_gen1_arena_next_up(ladder,MOA,2)==1 &&
                acr_gen1_arena_holder(ladder,MOA,1)==14);
    SDL_Log("Campaign complete: chapter %d, points %d, bookings %d, credits %d, rank %d, next disc %d",
            g_record.moa.chapter,g_record.moa.points,done,credits,acr_gen1_arena_rank(ladder,MOA),
            acr_gen1_arena_holder(ladder,MOA,1));
    return 0;
}

/* After the ending the three mutually exclusive contracts can all be
 * booked. Only the last missing mark should enable enhanced Seraph. */
static int check_replays(const char *root, int rate, acr_gen1_arena *ladder) {
    static const opening_contract replay[]={
        {"MOA-11",11,0,13}, {"MOA-13",13,35000,14}, {"MOA-14",14,0,18}
    };
    const acr_gen1_arena_ladder *l=&ladder->a[ACR_GEN1_ARENA_MOA];
    for (unsigned i=0;i<SDL_arraysize(replay);++i) {
        CHAIN_CHECK(!acr_gen1_mission_flags(&g_record,replay[i].id));
        CHAIN_CHECK(!acr_gen1_moa_seraph_enhanced(&g_record,1));
        CHAIN_CHECK(!check_contract(root,rate,&replay[i],17+i,ladder));
        CHAIN_CHECK(g_record.moa.finished && g_record.moa.chapter==22 && g_record.moa.points==100);
        for (int disc=1;disc<l->places;++disc)
            CHAIN_CHECK(!!l->hidden[disc-1]==(disc==1));
    }
    CHAIN_CHECK(acr_gen1_moa_seraph_enhanced(&g_record,1));
    CHAIN_CHECK(!fly_factory_pair(root,rate,1));
    CHAIN_CHECK(g_record.moa.finished && g_record.moa.points==100 && !missions_resume_ending());
    CHAIN_CHECK(g_record.sorties==20 && g_record.successes==20 && !g_record.failures);
    SDL_Log("Replay complete at %d Hz: 19 contract marks, enhanced Seraph defeated, credits %d",
            rate,M.h->credits);
    return 0;
}

/* Fresh mission record, using the same legal diagnostic AC as Factory. */
static int fresh_story(const char *root, acr_gen1_arena *ladder, acr_gen1_arena_world *world) {
    static acr_gen1_rogue_foe roster[ACR_GEN1_ROGUE_ROSTER];
    world->cat=M.cat;
    world->foe=roster;
    world->foes=demo_rogue_roster(root,roster,ACR_GEN1_ROGUE_ROSTER,NULL);
    CHAIN_CHECK(world->foes>0);
    acr_gen1_arena_new(ladder,world);
    SDL_zero(g_record);
    M.h->credits=0;
    return 0;
}

/* Earn chapter two, lose the car, then retry the still-open contract.
 * The caller provides a scratch slot and an isolated ladder. */
static int check_chase(const char *root, int rate, acr_gen1_arena *ladder,
                       acr_gen1_arena_world *world) {
    const char *id="MOA-07";
    const opening_contract first={"MOA-00",0,32000,2}, second={"MOA-04",4,38000,7};
    CHAIN_CHECK(disk_probe && !fresh_story(root,ladder,world));
    CHAIN_CHECK(!check_contract(root,rate,&first,1,ladder));
    CHAIN_CHECK(!check_contract(root,rate,&second,2,ladder));
    for (int retry=0;retry<2;++retry) {
        const int credits=M.h->credits;
        factory_report report={0};
        report.ladder=ladder;
        report.let_car_escape=!retry;
        CHAIN_CHECK(missions_launch(id) && M.fly_offered && M.fly.map==7);
        const int result=check_map(root,7,rate,&report);
        CHAIN_CHECK(result==(retry ? 1 : 2));
        CHAIN_CHECK(missions_fight_over(result,report.ap,report.maximum,report.ammo_cost,0));
        CHAIN_CHECK(M.screen==MS_REPORT && M.rep.success==retry && M.rep.reward==33000*retry);
        CHAIN_CHECK(report.ammo_cost>0 && M.rep.ammo==-report.ammo_cost && M.rep.repair<0);
        CHAIN_CHECK(M.rep.balance==M.rep.reward+M.rep.ammo+M.rep.repair &&
                    M.rep.credits==credits+M.rep.balance && M.h->credits==M.rep.credits);
        SDL_Log("Chase report %d Hz: reward %d, ammo %d, repair %d, credits %d",
                rate,M.rep.reward,M.rep.ammo,M.rep.repair,M.h->credits);
        CHAIN_CHECK(input(GA_OK)==MC_NONE && input(GA_OK)==MC_LEAVE && missions_take_home_open());
        CHAIN_CHECK(!disk_probe(M.h,ladder));
        CHAIN_CHECK(g_record.sorties==3u+retry && g_record.successes==2u+retry && g_record.failures==1);
        CHAIN_CHECK(g_record.moa.chapter==2+retry && g_record.moa.points==8+4*retry);
        const unsigned flags=ACR_GEN1_MISSION_FAILED_BIT | (retry ? ACR_GEN1_MISSION_DONE_BIT : 0);
        CHAIN_CHECK(acr_gen1_mission_flags(&g_record,id)==flags);
        acr_gen1_moa_marks marks;
        acr_gen1_moa_marks_of(&g_record,marks);
        CHAIN_CHECK(acr_gen1_moa_offered(&g_record.moa,&M.moa_t,marks,7)==!retry);
        CHAIN_CHECK(acr_gen1_moa_offered(&g_record.moa,&M.moa_t,marks,2));
    }
    return 0;
}

static int check_opening(const char *root, int rate, acr_gen1_arena *ladder,
                         acr_gen1_arena_world *world) {
    CHAIN_CHECK(!fresh_story(root,ladder,world));
    static const opening_contract route[]={
        {"MOA-00",0,32000,2}, {"MOA-04",4,38000,2}, {"MOA-07",7,33000,2},
        {"MOA-02",2,36000,8}, {"MOA-08",8,0,1}, {"MOA-01",1,34000,5},
        {"MOA-05",5,36000,-1}
    };
    int cat, part;
    CHAIN_CHECK(acr_gen1_owned_part(247,&cat,&part));
    CHAIN_CHECK(!M.h->owned[cat][part]);
    for (unsigned i=0;i<SDL_arraysize(route);++i) {
        CHAIN_CHECK(!check_contract(root,rate,&route[i],i+1,ladder));
        if (disk_probe && g_record.moa.chapter==5) CHAIN_CHECK(!disk_probe(M.h,ladder));
        if (g_record.moa.chapter==5) CHAIN_CHECK(M.promoted_rank==30 && arena_moa_rank()==30);
        for (unsigned j=0;j<=i;++j)
            CHAIN_CHECK(acr_gen1_mission_flags(&g_record,route[j].id)==ACR_GEN1_MISSION_DONE_BIT);
        CHAIN_CHECK(M.h->owned[cat][part]==(g_record.moa.chapter>=5));
    }
    CHAIN_CHECK(!check_gate(root,rate,ladder,world));
    static const opening_contract after_gate[]={
        {"MOA-06",6,46000,3}, {"MOA-03",3,33000,15}, {"MOA-15",15,40000,10},
        {"MOA-10",10,42000,-1}
    };
    for (unsigned i=0;i<SDL_arraysize(after_gate);++i) {
        CHAIN_CHECK(!check_contract(root,rate,&after_gate[i],8+i,ladder));
        CHAIN_CHECK(g_record.moa.chapter==9+(int)i && g_record.moa.points==36+4*i);
        for (unsigned j=0;j<=i;++j)
            CHAIN_CHECK(acr_gen1_mission_flags(&g_record,after_gate[j].id)==ACR_GEN1_MISSION_DONE_BIT);
    }
    for (unsigned i=0;i<SDL_arraysize(route);++i)
        CHAIN_CHECK(acr_gen1_mission_flags(&g_record,route[i].id)==ACR_GEN1_MISSION_DONE_BIT);
    CHAIN_CHECK(!check_gate(root,rate,ladder,world));
    const opening_contract mine={"MOA-09",9,49000,-1};
    int gift_cat, gift_part;
    CHAIN_CHECK(acr_gen1_owned_part(241,&gift_cat,&gift_part));
    CHAIN_CHECK(!M.h->owned[gift_cat][gift_part]);
    CHAIN_CHECK(!check_contract(root,rate,&mine,12,ladder));
    CHAIN_CHECK(g_record.moa.chapter==14 && g_record.moa.points==58);
    if (disk_probe) CHAIN_CHECK(!disk_probe(M.h,ladder));
    CHAIN_CHECK(M.promoted_rank==15 && arena_moa_rank()==15);
    static char arena_save[65536];
    size_t bytes=acr_gen1_arena_write(ladder,arena_save,sizeof arena_save);
    CHAIN_CHECK(bytes && bytes<sizeof arena_save);
    SDL_zero(*ladder);
    CHAIN_CHECK(acr_gen1_arena_read(ladder,arena_save));
    CHAIN_CHECK(!acr_gen1_arena_story_rank(ladder,g_record.moa.chapter));
    CHAIN_CHECK(acr_gen1_arena_rank(ladder,ACR_GEN1_ARENA_MOA)==15);
    CHAIN_CHECK(ladder->a[ACR_GEN1_ARENA_MOA].hidden[14-1]);
    CHAIN_CHECK(acr_gen1_arena_next_up(ladder,ACR_GEN1_ARENA_MOA,15)==13);
    /* Round-trip the garage too. The chapter gift belongs to the hangar. */
    static char garage[65536];
    size_t n=acr_gen1_save_write(M.h,garage,sizeof garage);
    CHAIN_CHECK(n && n<sizeof garage);
    acr_gen1_hangar restored={0};
    CHAIN_CHECK(acr_gen1_save_read(&restored,garage));
    CHAIN_CHECK(restored.credits==M.h->credits && restored.owned[cat][part]==1);
    CHAIN_CHECK(restored.owned[gift_cat][gift_part]==1);
    SDL_Log("Chapter fourteen: rank 15, next 13, parts 247 and 241 retained after reload");
    CHAIN_CHECK(!check_gate(root,rate,ladder,world));
    const opening_contract lab={"MOA-17",17,52000,-1};
    CHAIN_CHECK(!check_contract(root,rate,&lab,13,ladder));
    CHAIN_CHECK(g_record.moa.chapter==16 && g_record.moa.points==72);
    CHAIN_CHECK(!check_gate(root,rate,ladder,world));
    const opening_contract assist={"MOA-12",12,55000,-1};
    CHAIN_CHECK(!check_contract(root,rate,&assist,14,ladder));
    CHAIN_CHECK(g_record.moa.chapter==18 && g_record.moa.points==82);
    CHAIN_CHECK(!check_gate(root,rate,ladder,world));
    const opening_contract intruders={"MOA-16",16,56000,-1};
    CHAIN_CHECK(!check_contract(root,rate,&intruders,15,ladder));
    CHAIN_CHECK(g_record.moa.chapter==20 && g_record.moa.points==92);
    CHAIN_CHECK(!check_gate(root,rate,ladder,world));
    CHAIN_CHECK(g_record.moa.chapter==21 && g_record.moa.points==96);
    CHAIN_CHECK(ladder->a[ACR_GEN1_ARENA_MOA].wins==19 &&
                ladder->a[ACR_GEN1_ARENA_MOA].losses==1);
    CHAIN_CHECK(!fly_factory_pair(root,rate,0));
    if (disk_probe) {
        CHAIN_CHECK(!disk_probe(M.h,ladder));
        M.screen=MS_LIST;
        CHAIN_CHECK(missions_resume_ending());
    }
    CHAIN_CHECK(!check_ending(ladder));
    if (disk_probe) CHAIN_CHECK(!disk_probe(M.h,ladder));
    CHAIN_CHECK(!check_replays(root,rate,ladder));
    CHAIN_CHECK(!check_gate(root,rate,ladder,world));
    if (disk_probe) CHAIN_CHECK(!disk_probe(M.h,ladder));
    CHAIN_CHECK(arena_moa_rank()==1 && !acr_gen1_arena_next_up(ladder,ACR_GEN1_ARENA_MOA,1));
    const acr_gen1_arena_ladder *final=&ladder->a[ACR_GEN1_ARENA_MOA];
    CHAIN_CHECK(final->challenges==21 && final->wins==20 && final->losses==1);
    CHAIN_CHECK(final->best==1 && final->beaten[13] && final->hidden[0]);
    n=acr_gen1_save_write(M.h,garage,sizeof garage);
    CHAIN_CHECK(n && n<sizeof garage);
    SDL_zero(restored);
    CHAIN_CHECK(acr_gen1_save_read(&restored,garage) && restored.credits==M.h->credits);
    CHAIN_CHECK(restored.owned[cat][part]==1 && restored.owned[gift_cat][gift_part]==1);
    CHAIN_CHECK(g_record.moa.finished && !missions_resume_ending());
    SDL_Log("Champion at %d Hz: rank 1, wins %d, losses %d, credits %d after reload",
            rate,final->wins,final->losses,restored.credits);
    return 0;
}
#endif

int missions_chain_selftest(const char *root, int fly) {
    static const char fixture[] =
        "[[mission]]\nslot = 18\nmap = 18\noffered = [21, 21]\n"
        "[[mission]]\nslot = 19\nmap = 19\noffered = []\n";
    acr_gen1_hangar hangar = {0};
    M.h = &hangar;
    char *text = NULL;
    if (root) {
        char path[1200];
        SDL_snprintf(path,sizeof path,"%s/missions/missions.toml",root);
        text = SDL_LoadFile(path,NULL);
        CHAIN_CHECK(text);
    }
    M.moa = acr_gen1_missions_append(&M.list,text ? text : fixture);
    SDL_free(text);
    CHAIN_CHECK(M.moa == (root ? 20 : 2));
    acr_gen1_moa_windows(&M.list,&M.moa_t);
    if (fly) {
#ifdef ACR_GLES
        return 1;
#else
        CHAIN_CHECK(root && factory_fit(root,&hangar));
        const int rates[]={22,60};
        if (fly==3) {
            int failures=0;
            for (int map=0;map<ACR_GEN1_MOA_SLOTS;++map) {
                for (unsigned i=0;i<SDL_arraysize(rates);++i) {
                    factory_report report={0};
                    report.start_only=1;
                    if (check_map(root,map,rates[i],&report)!=0) {
                        SDL_Log("Start check failed on map %d at %d Hz",map,rates[i]);
                        ++failures;
                    }
                }
            }
            CHAIN_CHECK(!failures);
            return 0;
        }
        const acr_gen1_hangar fresh=hangar;
        for (unsigned i=0;i<SDL_arraysize(rates);++i) {
            if (fly==2 || fly==4) {
                hangar=fresh;
                CHAIN_CHECK(!arena_check_campaign(root,rates[i],fly==4 ? check_chase : check_opening));
                continue;
            }
            CHAIN_CHECK(!check_factory_pair(root,rates[i],0));
            CHAIN_CHECK(!check_factory_pair(root,rates[i],1));
        }
        return 0;
#endif
    }
    int final = -1;
    for (int i=0;i<M.list.count;++i) if (moa_slot(&M.list.m[i])==19) final=i;
    CHAIN_CHECK(final>=0 && M.list.m[final].playable);
    for (int practice=0;practice<=1;++practice) {
        SDL_zero(g_record);
        g_record.moa.chapter = practice ? 20 : 21;
        for (int unavailable=0;unavailable<2;++unavailable) {
            CHAIN_CHECK(missions_launch("MOA-18") && M.fly_offered==!practice);
            CHAIN_CHECK(!missions_fight_over(1,8000,8000,0,0));
            if (!unavailable) {
                M.list.m[final].playable=0;
                CHAIN_CHECK(!missions_take_chain());
                M.list.m[final].playable=1;
            } else {
                CHAIN_CHECK(missions_take_chain() && M.chained && M.fly_offered==!practice);
                missions_stage_unavailable();
            }
            CHAIN_CHECK(!missions_take_chain() && !M.chained && M.screen==MS_LIST && M.err);
            CHAIN_CHECK(!g_record.sorties && !g_record.failures && !g_record.successes && !missions_take_save());
            CHAIN_CHECK(!acr_gen1_mission_flags(&g_record,"MOA-18") && !acr_gen1_mission_flags(&g_record,"MOA-19"));
            CHAIN_CHECK(g_record.moa.chapter==(practice ? 20 : 21));
            if (!practice) CHAIN_CHECK(moa_slot(&M.list.m[M.cur])==18);
        }
    }
    SDL_zero(g_record);
    g_record.moa.chapter=21;
    for (int retry=0;retry<=1;++retry) {
        int outcome = retry ? 1 : 2; /* synthetic by default */
        CHAIN_CHECK(missions_launch("MOA-18") && M.fly.map==18 && M.fly_offered);
#ifndef ACR_GLES
        if (root && !retry) {
            CHAIN_CHECK(check_map(root,M.fly.map,22,NULL)==0);
            CHAIN_CHECK(check_map(root,M.fly.map,60,NULL)==0);
        }
#else
        CHAIN_CHECK(!root);
#endif
        CHAIN_CHECK(!missions_fight_over(1,8000,8000,0,0));
        CHAIN_CHECK(missions_take_chain() && M.fly.map==19 && M.fly_offered && M.chained);
        CHAIN_CHECK(!missions_take_chain() && g_record.sorties==retry);
#ifndef ACR_GLES
        if (root && !retry) {
            CHAIN_CHECK(check_map(root,M.fly.map,22,NULL)==2);
            outcome = check_map(root,M.fly.map,60,NULL);
            CHAIN_CHECK(outcome==2);
        }
#endif
        CHAIN_CHECK(missions_fight_over(outcome,retry ? 4000 : 0,8000,0,0));
        CHAIN_CHECK(!acr_gen1_mission_flags(&g_record,"MOA-19"));
        CHAIN_CHECK(g_record.sorties==retry+1 && g_record.failures==1 && g_record.successes==retry);
        CHAIN_CHECK(g_record.moa.chapter==21+retry);
        if (!retry) {
            CHAIN_CHECK(acr_gen1_mission_flags(&g_record,"MOA-18")==ACR_GEN1_MISSION_FAILED_BIT);
            CHAIN_CHECK(missions_take_home_now() && !missions_resume_ending());
        }
    }
    CHAIN_CHECK(acr_gen1_mission_flags(&g_record,"MOA-18")==
                (ACR_GEN1_MISSION_FAILED_BIT|ACR_GEN1_MISSION_DONE_BIT));
    CHAIN_CHECK(M.screen==MS_ENDING && missions_resume_ending());
    SDL_Log("MoA desktop chain checks passed (Factory clear and finale win are synthetic)");
    return 0;
}
#undef CHAIN_CHECK
