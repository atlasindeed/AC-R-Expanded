/* Imported geometry regression, no graphics context or proprietary data embedded.
 * Link demo_model.c and demo_data.c with function sections and gc-sections,
 * SDL3, acr_model, acr_gen1, acr_core. Texture upload is intentionally stubbed. */
#include "demo_model.h"
#include "acr_gen1_pose.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
uint32_t acr_render_texture(const uint8_t *rgba, int w, int h, int nearest) {
    (void)rgba; (void)w; (void)h; (void)nearest; return 0;
}
int main(int argc, char **argv) {
    if (argc != 2) return 2;
    unsigned models=0, samples=0, accepted=0, full=0, unguarded_bad=0, missing=0;
    double total=0; float max_move=0;
    static const int walk[8]={2,6,12,19,15,17,9,4};
    for (int leg=0;leg<21;++leg) {
        int parts[SLOT_COUNT]; for(int k=0;k<SLOT_COUNT;++k) parts[k]=255;
        parts[SLOT_CORE]=0; parts[SLOT_HEAD]=0; parts[SLOT_ARMS]=0; parts[SLOT_LEGS]=leg;
        int set=demo_pick_model(argv[1],parts); if(set<0) continue;
        demo_model *m=calloc(1,sizeof *m); if(!m || !demo_model_load(argv[1],set,parts,NULL,m)) return 1;
        unsigned local=0, good=0;
        for(int sector=0;sector<8;++sector) for(int side=0;side<2;++side) {
            int a=walk[(sector+side)%8], b=walk[(sector+1-side)%8];
            if(!m->anims.anim[a].ticks || !m->anims.anim[b].ticks) continue;
            for(int phase=0;phase<32;++phase) for(int w=1;w<=4;++w) {
                acr_pose p={0},q={0},r={0},u={0}; float ref[2][3], out[2][3], raw[2][3];
                acr_pose_play_smooth(&m->skel,&m->anims,a,(float)phase*m->anims.anim[a].ticks/32,1,&p);
                acr_pose_play_smooth(&m->skel,&m->anims,b,(float)phase*m->anims.anim[b].ticks/32,1,&q);
                if(!demo_model_walk_feet(m,&p,ACR_GEN1_MODEL_SCALE,ref)) {++missing;continue;}
                r=p; clock_t start=clock();
                float weight=demo_model_guarded_walk_mix(m,&r,&q,w/8.0f,ACR_GEN1_MODEL_SCALE);
                total+=(double)(clock()-start)/CLOCKS_PER_SEC;
                if(!demo_model_walk_feet(m,&r,ACR_GEN1_MODEL_SCALE,out)) return 1;
                acr_pose_mix(&m->skel,&p,&q,w/8.0f,&u);
                if(!demo_model_walk_feet(m,&u,ACR_GEN1_MODEL_SCALE,raw)) return 1;
                float low=fminf(ref[0][1],ref[1][1]); int bad=0;
                for(int k=0;k<2;++k) {
                    float d=0,e=0;for(int j=0;j<3;++j){float x=out[k][j]-ref[k][j],y=raw[k][j]-ref[k][j];d+=x*x;e+=y*y;}
                    if(!isfinite(d)||out[k][1]<low-4.001f||(ref[k][1]<=low+4 && d>16.01f)) {fprintf(stderr,"constraint failed leg=%d\n",leg);return 1;}
                    if(raw[k][1]<low-4.001f||(ref[k][1]<=low+4 && e>16.01f))bad=1;
                    if(ref[k][1]<=low+4)max_move=fmaxf(max_move,sqrtf(d));
                }
                if(weight==0 && memcmp(&r,&p,sizeof p)) return 1;
                if(weight<0 || weight>w/8.0f) return 1;
                ++samples;++local;accepted+=weight>0;good+=weight>0;full+=weight==w/8.0f;unguarded_bad+=bad;
            }
        }
        printf("leg=%02d set=%02d samples=%u accepted=%u\n",leg,set,local,good);++models;
        demo_model_free(m);free(m);
    }
    printf("models=%u samples=%u accepted=%u full=%u unguarded_violations=%u missing=%u max_low_foot_displacement=%.3f cpu_us_per_guard=%.2f\n",models,samples,accepted,full,unguarded_bad,missing,max_move,samples?total*1e6/samples:0);
    return !samples || !accepted || !unguarded_bad || missing;
}
