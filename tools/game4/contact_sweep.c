/* Temporal foot stabilization audit using imported models, root-motion tracks,
 * and the native movement simulator. No graphics or disc assets embedded.
 * Same link command as gait_sweep.c, substituting this file. */
#include "demo_model.h"
#include "acr_gen1_pose.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
uint32_t acr_render_texture(const uint8_t *rgba,int w,int h,int nearest) {
    (void)rgba;(void)w;(void)h;(void)nearest;return 0;
}
static void world(const float p[3], float x,float z,float yaw,float out[2]) {
    out[0]=x+cosf(yaw)*p[0]+sinf(yaw)*p[2];
    out[1]=z-sinf(yaw)*p[0]+cosf(yaw)*p[2];
}
int main(int argc,char **argv) {
    if(argc!=2)return 2;
    unsigned models=0,missing_stats=0,samples=0,pairs=0,improved=0,worse=0;
    double before=0,after=0;float max_offset=0,max_step=0,max_increase=0,max_ideal_increase=0;
    for(int leg=0;leg<21;++leg) {
        int parts[SLOT_COUNT]={0,0,0,0,255,255,255,255,0,0,leg};
        int set=demo_pick_model(argv[1],parts);if(set<0)continue;
        demo_model *m=calloc(1,sizeof *m);demo_ac *d=calloc(1,sizeof *d);char err[256]={0};
        if(!m||!d||!demo_model_load(argv[1],set,parts,NULL,m)) {fprintf(stderr,"model load leg %d\n",leg);return 1;}
        if(!demo_load(argv[1],parts,d,err,sizeof err)) {
            if(!strstr(err,"No legs part")) {fprintf(stderr,"simulation load leg %d: %s\n",leg,err);return 1;}
            printf("leg=%02d skipped: %s\n",leg,err);++missing_stats;demo_model_free(m);free(m);free(d);continue;
        }
        d->def.step_rate=60;d->def.gen1_rate=22; if(d->def.drive_walk) {fprintf(stderr,"driven leg %d\n",leg);return 1;}
        unsigned count=0;double b=0,a=0;
        for(int pattern=0;pattern<8;++pattern) {
            acr_gen1_ac ac;acr_gen1_ac_spawn(&ac,&d->def,0,0,0);
            acr_gen1_foot_contact contact={0};int prev=-1;float prev_raw[2],prev_out[2],prev_offset[2]={0,0};
            for(int frame=0;frame<420;++frame) {
                const int rev=pattern>=4 && frame>=210;
                const int magnitude=frame<100?64:frame<210?127:frame<320?40:100;
                const float angle=(pattern%4)*0.32f+(rev?3.14159265359f:0.0f);
                acr_gen1_input in={0};in.modern=1;in.move=rev?-1:1;
                in.strafe=(pattern%4>=2)?(rev?-1:1):0;
                in.stick_lx=(int8_t)lroundf(sinf(angle)*magnitude);
                in.stick_ly=(int8_t)lroundf(cosf(angle)*magnitude);
                in.modern_heading=(uint16_t)(((int)lroundf(angle*4096/6.28318530718f)&4095)+1);
                acr_gen1_ac_step(&ac,&d->def,in);
                if(ac.state!=ACR_GEN1_GROUND||!acr_gen1_pose_walk_loop(ac.anim)||!m->anims.anim[ac.anim].ticks) {contact=(acr_gen1_foot_contact){0};prev=-1;continue;}
                const float t=acr_gen1_walk_frame(&ac);acr_pose pose={0};
                acr_pose_play_smooth(&m->skel,&m->anims,ac.anim,t,1,&pose);
                int aa,bb;float w;
                if(acr_gen1_pose_walk_blend(ac.anim,(uint16_t)(in.modern_heading-1-ac.yaw),&aa,&bb,&w)&&(ac.anim==aa||ac.anim==bb)&&m->anims.anim[aa].ticks&&m->anims.anim[bb].ticks) {
                    int other=ac.anim==aa?bb:aa;acr_pose q={0};
                    acr_pose_play_smooth(&m->skel,&m->anims,other,acr_gen1_pose_gait_phase(t,m->anims.anim[ac.anim].ticks,m->anims.anim[other].ticks),1,&q);
                    demo_model_guarded_walk_mix(m,&pose,&q,ac.anim==aa?w:1-w,ACR_GEN1_MODEL_SCALE);
                }
                float feet[2][3],corrected[2][3],local[2];
                if(!demo_model_walk_feet(m,&pose,ACR_GEN1_MODEL_SCALE,feet)){fprintf(stderr,"feet %d/%d/%d\n",leg,pattern,frame);return 1;}
                const float x=ac.sx/64.0f,y=-ac.sy/64.0f,z=ac.sz/64.0f,yaw=ac.syaw*6.28318530718f/4096;
                acr_gen1_pose_contact(&contact,(const float (*)[3])feet,x,y,z,yaw,1.0f/60,1,local);
                if(!demo_model_translate_roots(m,&pose,local[0],local[1],ACR_GEN1_MODEL_SCALE)||!demo_model_walk_feet(m,&pose,ACR_GEN1_MODEL_SCALE,corrected)){fprintf(stderr,"translation %d/%d/%d\n",leg,pattern,frame);return 1;}
                for(int k=0;k<2;++k) {
                    const float dx=corrected[k][0]-feet[k][0],dz=corrected[k][2]-feet[k][2];
                    if(!isfinite(dx)||!isfinite(dz)||fabsf(corrected[k][1]-feet[k][1])>0.001f||fabsf(dx-local[0])>0.126f||fabsf(dz-local[1])>0.126f||hypotf(dx,dz)>8.18f){fprintf(stderr,"bound leg=%d pattern=%d frame=%d foot=%d dx=%f dz=%f want=%f,%f dy=%f\n",leg,pattern,frame,k,dx,dz,local[0],local[1],corrected[k][1]-feet[k][1]);return 1;}
                    max_offset=fmaxf(max_offset,hypotf(dx,dz));
                }
                const int k=contact.foot;float raw[2],out[2];world(feet[k],x,z,yaw,raw);world(corrected[k],x,z,yaw,out);
                if(prev==k) {
                    double v=hypotf(raw[0]-prev_raw[0],raw[1]-prev_raw[1]),u=hypotf(out[0]-prev_out[0],out[1]-prev_out[1]);
                    const double ideal=hypot((double)raw[0]-prev_raw[0]+contact.offset[0]-prev_offset[0],
                                             (double)raw[1]-prev_raw[1]+contact.offset[1]-prev_offset[1]);
                    max_ideal_increase=fmaxf(max_ideal_increase,(float)(ideal-v));
                    max_increase=fmaxf(max_increase,(float)(u-v));
                    if(ideal>v+0.005 || u>v+0.36) {fprintf(stderr,"drift bound leg=%d pattern=%d frame=%d ideal=%.5f raw=%.5f quantized=%.5f\n",leg,pattern,frame,ideal,v,u);return 1;}
                    before+=v;after+=u;b+=v;a+=u;++pairs;improved+=u<v-0.01;worse+=u>v+0.01;
                }
                if(prev>=0)max_step=fmaxf(max_step,hypotf(contact.offset[0]-prev_offset[0],contact.offset[1]-prev_offset[1]));
                memcpy(prev_raw,raw,sizeof raw);memcpy(prev_out,out,sizeof out);memcpy(prev_offset,contact.offset,sizeof prev_offset);prev=k;++count;++samples;
            }
        }
        printf("leg=%02d samples=%u raw_travel=%.2f corrected_travel=%.2f\n",leg,count,b,a);++models;
        demo_model_free(m);free(m);free(d);
    }
    printf("models=%u missing_stats=%u samples=%u same_foot_pairs=%u improved=%u worsened=%u raw_travel=%.2f corrected_travel=%.2f max_offset=%.3f max_step=%.3f max_quantized_increase=%.3f max_ideal_increase=%.5f\n",models,missing_stats,samples,pairs,improved,worse,before,after,max_offset,max_step,max_increase,max_ideal_increase);
    return !samples||!pairs||after>=before||max_step>2.68f;
}
