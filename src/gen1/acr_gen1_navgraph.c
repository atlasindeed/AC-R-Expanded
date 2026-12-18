#include "acr_gen1_navgraph.h"
#include <stdlib.h>
#include <string.h>
#include <limits.h>

static int in_range(const acr_gen1_stage *s, const int32_t p[3], int horizontal, int vertical) {
    if (s->wide_world) horizontal = vertical = ACR_GEN1_STAGE_WIDE_LIMIT;
    return p[0] >= -horizontal && p[0] <= horizontal && p[1] >= -vertical && p[1] <= vertical &&
           p[2] >= -horizontal && p[2] <= horizontal;
}

/* Probe from 50 above the requested feet with zero probe height, avoiding
 * the normal floor probe's clamp of floors above the query to its feet. */
static int support(const acr_gen1_stage *s, int32_t p[3], int *area) {
    int32_t q[3]={p[0],p[1]-50,p[2]}, y;
    int hit_area=-1;
    if (!acr_gen1_stage_floor_probe_area(s,q,ACR_GEN1_STAGE_PROBE_HALF,0,
            ACR_GEN1_STAGE_AC_MASK,&y,&hit_area) || y>p[1]+50) return 0;
    if (area) *area=hit_area;
    p[1]=y; return 1;
}
unsigned acr_gen1_navgraph_discover(const acr_gen1_stage *s,const int32_t focus[3],
        unsigned radius,unsigned max_polys,int32_t (*out)[3],unsigned capacity,
        acr_gen1_discovery_stats *stats) {
    acr_gen1_discovery_stats st={0}; unsigned count=0;
    if(stats) *stats=st;
    if(!s || !s->area || !s->gmodel || !focus || !out || !capacity ||
       capacity>ACR_GEN1_NAVGRAPH_MAX || !radius || radius>16000 || !max_polys) return 0;
    if(!in_range(s,focus,32000,32000)) return 0;
    for(uint32_t ai=0;ai<s->areas;++ai) {
        const acr_gen1_stage_area *a=&s->area[ai];
        if(a->model<0 || (unsigned)a->model>=s->gmodels) continue;
        int outside=0;
        for(unsigned k=0;k<3;++k) {
            int32_t f=k==0?ACR_GX(focus[k]):focus[k];
            if((int64_t)f+radius<a->lo[k] || (int64_t)f-radius>a->hi[k]) outside=1;
        }
        if(outside) continue;
        const acr_gen1_stage_gmodel *m=&s->gmodel[a->model];
        for(uint32_t pi=0;pi<m->polys;++pi) {
            if(st.visited==max_polys) {st.truncated=1;goto done;}
            ++st.visited;
            const acr_gen1_stage_gpoly *p=&m->p[pi];
            if(p->n[1]<=0 || ((p->c[1]&7)&ACR_GEN1_STAGE_AC_MASK)) continue;
            unsigned n=(p->flags&1)?4:3;
            int32_t v[4][3], mid[3]={0}; int valid=1;
            for(unsigned j=0;j<n;++j) {
                unsigned vi=(p->c[j]&0x7ff8)>>3;
                if(vi>=m->verts) {valid=0;break;}
                for(unsigned k=0;k<3;++k) {v[j][k]=m->v[vi][k];mid[k]+=v[j][k];}
            }
            if(!valid) continue;
            for(unsigned k=0;k<3;++k) mid[k]/=(int)n;
            for(unsigned j=0;j<=n;++j) {
                int32_t q[3];
                for(unsigned k=0;k<3;++k) q[k]=(j==n?mid[k]:(mid[k]+v[j][k])/2)/4;
                int32_t x=q[0],z=q[2];
                switch(a->quarter&3) {case 1:q[0]=-z;q[2]=x;break;case 2:q[0]=-x;q[2]=-z;break;case 3:q[0]=z;q[2]=-x;break;}
                for(unsigned k=0;k<3;++k) q[k]+=a->centre[k];
                q[0]=ACR_GX(q[0]);
                if(!in_range(s,q,32000,28000)) continue;
                int64_t dist=0;
                for(unsigned k=0;k<3;++k) {int64_t d=(int64_t)q[k]-focus[k];dist+=d*d;}
                if(dist>(int64_t)radius*radius) continue;
                ++st.probes;
                if(!support(s,q,NULL)) continue;
                dist=0;
                for(unsigned k=0;k<3;++k) {int64_t d=(int64_t)q[k]-focus[k];dist+=d*d;}
                if(dist>(int64_t)radius*radius) continue;
                int duplicate=0;
                for(unsigned k=0;k<count;++k) if(!memcmp(out[k],q,sizeof q)) {duplicate=1;break;}
                if(duplicate) continue;
                if(count==capacity) {st.truncated=1;goto done;}
                memcpy(out[count++],q,sizeof q);
            }
        }
    }
done:
    if(stats) *stats=st;
    return count;
}
static uint32_t link(const acr_gen1_stage *s,const int32_t a[3],const int32_t b[3],unsigned max_link) {
    const int64_t dx=(int64_t)b[0]-a[0], dz=(int64_t)b[2]-a[2];
    const uint64_t square=(uint64_t)(dx*dx+dz*dz);
    if (!square || square>(uint64_t)max_link*max_link) return 0;
    unsigned lo=1,hi=max_link;
    while(lo<hi) {unsigned mid=(lo+hi)/2; if((uint64_t)mid*mid<square) lo=mid+1; else hi=mid;}
    const unsigned d=lo, dy=(unsigned)llabs((long long)b[1]-a[1]);
    if (dy>d+50) return 0;
    unsigned n=(d+31)/32;
    int32_t prev[3]={a[0],a[1],a[2]};
    for (unsigned i=1;i<=n;++i) {
        int32_t p[3];
        for(int k=0;k<3;++k) p[k]=(int32_t)((int64_t)a[k]+((int64_t)b[k]-a[k])*i/n);
        if (!support(s,p,NULL) || llabs((long long)p[1]-prev[1])>50) return 0;
        int32_t pos[3]={prev[0],prev[1]-1,prev[2]}, step[3]={p[0]-prev[0],p[1]-prev[1],p[2]-prev[2]};
        int32_t wanted[3]; memcpy(wanted,step,sizeof step);
        acr_gen1_stage_move(s,pos,step,ACR_GEN1_STAGE_BOX_HALF,ACR_GEN1_STAGE_BOX_HEIGHT,ACR_GEN1_STAGE_AC_MASK);
        if (memcmp(step,wanted,sizeof step)) return 0;
        memcpy(prev,p,sizeof prev);
    }
    if (prev[1]!=b[1]) return 0;
    return d+dy;
}
int acr_gen1_navgraph_build(acr_gen1_navgraph *g,const acr_gen1_stage *s,const int32_t (*points)[3],unsigned count,unsigned max_link) {
    if (!g) return 0;
    memset(g,0,sizeof *g);
    if (!s || !s->areas || !points || !count || count>ACR_GEN1_NAVGRAPH_MAX || !max_link || max_link>4096) return 0;
    g->count=count;
    for(unsigned i=0;i<count;++i) {
        acr_gen1_navnode *n=&g->node[i]; n->area=-1;
        memcpy(n->pos,points[i],sizeof n->pos);
        /* Original collision uses signed 16-bit positions. Avoid wraparound. */
        if (!in_range(s,n->pos,32000,28000)) continue;
        n->supported=support(s,n->pos,&n->area);
    }
    for(unsigned i=0;i<count;++i) if(g->node[i].supported)
        for(unsigned j=0;j<count;++j) if(i!=j && g->node[j].supported)
            g->cost[i][j]=link(s,g->node[i].pos,g->node[j].pos,max_link);
    return 1;
}
unsigned acr_gen1_navgraph_path(const acr_gen1_navgraph *g,unsigned start,unsigned goal,unsigned *out,unsigned capacity) {
    if (!g || !out || g->count>ACR_GEN1_NAVGRAPH_MAX || start>=g->count || goal>=g->count || !g->node[start].supported || !g->node[goal].supported) return 0;
    uint32_t d[ACR_GEN1_NAVGRAPH_MAX]; unsigned parent[ACR_GEN1_NAVGRAPH_MAX],done[ACR_GEN1_NAVGRAPH_MAX]={0}, rev[ACR_GEN1_NAVGRAPH_MAX];
    for(unsigned i=0;i<g->count;++i) {d[i]=UINT32_MAX; parent[i]=g->count;}
    d[start]=0;
    for(unsigned i=0;i<g->count;++i) {
        unsigned u=g->count;
        for(unsigned j=0;j<g->count;++j) if(!done[j] && d[j]!=UINT32_MAX && (u==g->count || d[j]<d[u])) u=j;
        if(u==g->count || u==goal) break;
        done[u]=1;
        for(unsigned v=0;v<g->count;++v) if(g->cost[u][v] && !done[v] && g->cost[u][v]<UINT32_MAX-d[u] && d[u]+g->cost[u][v]<d[v]) {d[v]=d[u]+g->cost[u][v];parent[v]=u;}
    }
    if(d[goal]==UINT32_MAX) return 0;
    unsigned n=0;
    for(unsigned v=goal;;v=parent[v]) {if(n==g->count || v>=g->count) return 0;rev[n++]=v;if(v==start) break;}
    if(n>capacity) return 0;
    for(unsigned i=0;i<n;++i) out[i]=rev[n-1-i];
    return n;
}

/* Sample the entire candidate corridor with the actual directional box
 * solver. No teleporting, no mutation of stage or fighter. */
static int flight_leg(const acr_gen1_stage *s,const int32_t a[3],const int32_t b[3]) {
    unsigned span=0;
    for(int k=0;k<3;++k) {unsigned d=(unsigned)llabs((long long)b[k]-a[k]); if(d>span) span=d;}
    unsigned n=(span+15)/16;
    int32_t prev[3]; memcpy(prev,a,sizeof prev);
    for(unsigned i=1;i<=n;++i) {
        int32_t p[3],step[3];
        for(int k=0;k<3;++k) {p[k]=(int32_t)((int64_t)a[k]+((int64_t)b[k]-a[k])*i/n);step[k]=p[k]-prev[k];}
        if(acr_gen1_stage_move(s,prev,step,ACR_GEN1_STAGE_BOX_HALF,ACR_GEN1_STAGE_BOX_HEIGHT,ACR_GEN1_STAGE_AC_MASK)) return 0;
        memcpy(prev,p,sizeof prev);
    }
    return 1;
}
unsigned acr_gen1_flight_clearances(unsigned preferred,unsigned out[4]) {
    if(!out || !preferred || preferred>4096) return 0;
    const unsigned candidates[4]={preferred,preferred/2,preferred*2,preferred*4};
    unsigned n=0;
    for(unsigned i=0;i<4;++i) {
        unsigned v=candidates[i];
        if(v>4096) v=4096;
        if(!v) v=1;
        unsigned duplicate=0;
        for(unsigned j=0;j<n;++j) duplicate|=out[j]==v;
        if(!duplicate) out[n++]=v;
    }
    return n;
}
int acr_gen1_navgraph_flight(const acr_gen1_navgraph *g,const acr_gen1_stage *s,unsigned start,unsigned goal,
        const acr_gen1_flight_limits *l,acr_gen1_flight_candidate *out) {
    if(!g || !s || !s->areas || !l || !out || g->count>ACR_GEN1_NAVGRAPH_MAX || start>=g->count || goal>=g->count || start==goal ||
       !g->node[start].supported || !g->node[goal].supported || !l->clearance || l->clearance>4096 ||
       l->max_rise>16000 || l->max_drop>16000 || l->max_horizontal>16000) return 0;
    acr_gen1_flight_candidate c={0};
    memcpy(c.point[0],g->node[start].pos,sizeof c.point[0]);
    memcpy(c.point[3],g->node[goal].pos,sizeof c.point[3]);
    /* Validate ranges and current support, including stale moving surfaces. */
    for(unsigned i=0;i<4;i+=3) {
        int32_t *p=c.point[i], q[3]; memcpy(q,p,sizeof q);
        if(!in_range(s,p,32000,28000) || !support(s,q,NULL) || q[1]!=p[1]) return 0;
        --p[1];
    }
    int64_t dx=(int64_t)c.point[3][0]-c.point[0][0],dz=(int64_t)c.point[3][2]-c.point[0][2];
    uint64_t sq=(uint64_t)(dx*dx+dz*dz);
    if(sq>(uint64_t)l->max_horizontal*l->max_horizontal) return 0;
    unsigned lo=0,hi=l->max_horizontal;
    while(lo<hi) {unsigned mid=(lo+hi)/2;if((uint64_t)mid*mid<sq)lo=mid+1;else hi=mid;}
    c.horizontal=lo;
    int32_t top=(c.point[0][1]<c.point[3][1]?c.point[0][1]:c.point[3][1])-(int32_t)l->clearance;
    if(top<-(s->wide_world ? ACR_GEN1_STAGE_WIDE_LIMIT : 28000)) return 0;
    c.rise=(unsigned)(c.point[0][1]-top);c.drop=(unsigned)(c.point[3][1]-top);
    if(c.rise>l->max_rise || c.drop>l->max_drop) return 0;
    memcpy(c.point[1],c.point[0],sizeof c.point[1]);c.point[1][1]=top;
    memcpy(c.point[2],c.point[3],sizeof c.point[2]);c.point[2][1]=top;
    for(unsigned i=0;i<3;++i) if(!flight_leg(s,c.point[i],c.point[i+1])) return 0;
    *out=c;return 1;
}

uint16_t acr_gen1_flight_heading(const acr_gen1_flight_candidate *c) {
    const int32_t dx=c->point[3][0]-c->point[0][0], dz=c->point[3][2]-c->point[0][2];
    uint16_t yaw=0; int64_t best=INT64_MIN;
    for(unsigned angle=0;angle<4096;++angle) {
        int64_t dot=(int64_t)dx*acr_gen1_sin(angle)+(int64_t)dz*acr_gen1_cos(angle);
        if(dot>best) { best=dot;yaw=(uint16_t)angle; }
    }
    return yaw;
}
acr_gen1_input acr_gen1_flight_input(const acr_gen1_flight_candidate *c,const acr_gen1_ac *a,
        const acr_gen1_ac_def *def,uint16_t yaw,unsigned *phase) {
    const int32_t top=c->point[1][1]*64;
    acr_gen1_input in={0};
    int64_t xerr=(int64_t)c->point[3][0]-a->x/64, zerr=(int64_t)c->point[3][2]-a->z/64;
    int64_t dist2=xerr*xerr+zerr*zerr;
    /* A vertical brake estimate uses the ordinary gravity constant;
     * all actual movement, energy and collision come from ac_tick. */
    int64_t up=a->vy<0?-(int64_t)a->vy:0;
    int64_t coast=up*up/(2*ACR_GEN1_GRAVITY);
    if(*phase==0 && a->state==ACR_GEN1_AIR && a->y<=top+coast) *phase=1;
    if(*phase==1 && dist2<=10000) *phase=2;
    if(*phase==0) in.boost=1;
    /* Hold the launch column until the chosen lead height. Then
     * correct both body-relative axes. A sideways impulse must not turn a
     * fixed-heading flight into an irreversible lateral drift. */
    if(a->state==ACR_GEN1_AIR) {
        if(*phase==0 && a->y>top+coast+(int64_t)c->lead*64) {
            xerr=(int64_t)c->point[0][0]-a->x/64;
            zerr=(int64_t)c->point[0][2]-a->z/64;
        }
        const int64_t sn=acr_gen1_sin(yaw), cs=acr_gen1_cos(yaw);
        const int64_t along=(xerr*sn+zerr*cs)/4096;
        const int64_t cross=(xerr*cs-zerr*sn)/4096;
        const int64_t vel=((int64_t)a->vx*sn+(int64_t)a->vz*cs)/4096;
        const int64_t lateral=((int64_t)a->vx*cs-(int64_t)a->vz*sn)/4096;
        const int64_t scale=128*(def->motion.air_accel?def->motion.air_accel:1);
        const int64_t stop=vel*llabs(vel)/scale;
        const int64_t side_stop=lateral*llabs(lateral)/scale;
        if(llabs(along)>25 || llabs(stop)>25) {
            const int64_t err=along-stop;
            if(llabs(err)>12) in.move=err>0?1:-1;
        }
        if(llabs(cross)>25 || llabs(side_stop)>25) {
            const int64_t err=cross-side_stop;
            if(llabs(err)>12) in.strafe=err>0?1:-1;
        }
        if(*phase==1 && a->y>top && a->vy>=0) in.boost=1;
    }
    return in;
}

static int trial_valid(const acr_gen1_stage *s,const acr_gen1_ac_def *def,
        const acr_gen1_flight_candidate *c,unsigned max_ticks,const acr_gen1_flight_trial *out) {
    if(!s || !s->areas || !def || !c || c->lead>c->rise || !out || !max_ticks || max_ticks>2048) return 0;
    for(unsigned i=0;i<4;++i)
        if(!in_range(s,c->point[i],28000,28000)) return 0;
    if(c->point[0][0]!=c->point[1][0] || c->point[0][2]!=c->point[1][2] ||
       c->point[2][0]!=c->point[3][0] || c->point[2][2]!=c->point[3][2] ||
       c->point[1][1]!=c->point[2][1] || c->point[1][1]>c->point[0][1] || c->point[2][1]>c->point[3][1]) return 0;
    for(unsigned i=0;i<4;i+=3) {
        int32_t p[3]; memcpy(p,c->point[i],sizeof p); ++p[1];
        if(!support(s,p,NULL) || p[1]!=c->point[i][1]+1) return 0;
    }
    return 1;
}
/* A private movement rollout. Neither the supplied AC nor stage is changed. */
static int trial_run(const acr_gen1_stage *s,const acr_gen1_ac_def *def,
        const acr_gen1_flight_candidate *c,const acr_gen1_ac *initial,unsigned max_ticks,acr_gen1_flight_trial *out) {
    acr_gen1_ac_def d=*def; d.stage=s;
    acr_gen1_ac a=*initial;
    const uint16_t yaw=a.yaw;
    acr_gen1_flight_trial t={0}; t.min_energy=a.energy;
    const int32_t start_y=a.y;
    for(unsigned n=0;n<max_ticks;++n) {
        acr_gen1_input in=acr_gen1_flight_input(c,&a,&d,yaw,&t.phase);
        acr_gen1_ac_tick(&a,&d,in);
        t.ticks=n+1;
        if(a.energy<t.min_energy) t.min_energy=a.energy;
        if(a.drained) t.drained=1;
        if((start_y-a.y)/64>t.max_ascent) t.max_ascent=(start_y-a.y)/64;
        t.final_pos[0]=a.x/64;t.final_pos[1]=a.y/64;t.final_pos[2]=a.z/64;
        if(t.phase>=1 && (a.state==ACR_GEN1_GROUND || a.state==ACR_GEN1_LANDING)) {
            int64_t xerr=(int64_t)c->point[3][0]-a.x/64, zerr=(int64_t)c->point[3][2]-a.z/64;
            if(xerr*xerr+zerr*zerr<=10000 &&
               llabs((long long)a.y/64-c->point[3][1])<=50) t.phase=3;
            break;
        }
        if(!in_range(s,t.final_pos,28000,28000)) break;
    }
    *out=t;return t.phase==3;
}

int acr_gen1_navgraph_trial(const acr_gen1_stage *s,const acr_gen1_ac_def *def,
        const acr_gen1_flight_candidate *c,unsigned energy,unsigned max_ticks,acr_gen1_flight_trial *out) {
    if(!trial_valid(s,def,c,max_ticks,out) || !energy || energy>def->stats.energy_capacity) return 0;
    acr_gen1_ac a;
    acr_gen1_ac_spawn(&a,def,c->point[0][0]*64,c->point[0][2]*64,acr_gen1_flight_heading(c));
    a.y=a.py=a.sy=c->point[0][1]*64; a.energy=(int32_t)energy;
    return trial_run(s,def,c,&a,max_ticks,out);
}
int acr_gen1_navgraph_trial_from(const acr_gen1_stage *s,const acr_gen1_ac_def *def,
        const acr_gen1_flight_candidate *c,const acr_gen1_ac *initial,unsigned max_ticks,acr_gen1_flight_trial *out) {
    if(!trial_valid(s,def,c,max_ticks,out) || !initial || initial->state!=ACR_GEN1_GROUND ||
       initial->energy<=0 || initial->energy>def->stats.energy_capacity || initial->drained ||
       initial->vx || initial->vy || initial->vz || initial->turn_rate || initial->gb || initial->coast ||
       initial->gb_held || initial->boost_was_down || initial->quick_ticks || initial->quick_pending) return 0;
    const int32_t pos[3]={initial->x/64,initial->y/64,initial->z/64};
    for(unsigned i=0;i<3;++i) if(llabs((long long)pos[i]-c->point[0][i])>2) return 0;
    return trial_run(s,def,c,initial,max_ticks,out);
}

acr_gen1_mixed_status acr_gen1_navgraph_mixed_step(acr_gen1_mixed_search *q,unsigned slice,
        const acr_gen1_navgraph *g,const acr_gen1_stage *s,const acr_gen1_ac_def *def,unsigned start,
        const unsigned *goals,unsigned *selected,const acr_gen1_mixed_policy *p,acr_gen1_mixed_route *out,unsigned *probes) {
    if(!q || !slice) return ACR_GEN1_MIXED_INVALID;
    if(probes) *probes=q->used;
    if(!g || !s || !s->areas || !def || !p || !out || g->count>ACR_GEN1_NAVGRAPH_MAX ||
       start>=g->count || !goals || !selected || !p->clearance_count ||
       p->clearance_count>ACR_GEN1_MIXED_CLEARANCES || !p->energy ||
       p->energy>def->stats.energy_capacity || p->min_reserve>p->energy ||
       !p->max_ticks || p->max_ticks>2048 || !p->max_probes || p->max_probes>65536 ||
       (p->excluded_count && !p->excluded) || p->excluded_count>128 ||
       !p->ground_units_per_tick || p->ground_units_per_tick>4096 || p->flight_overhead>65535 ||
       p->limits.max_rise>16000 || p->limits.max_drop>16000 || p->limits.max_horizontal>16000)
        return ACR_GEN1_MIXED_INVALID;
    for(unsigned i=0;i<p->clearance_count;++i)
        if(!p->clearances[i] || p->clearances[i]>4096) return ACR_GEN1_MIXED_INVALID;
    if(!q->initialized) {
    for(unsigned i=0;i<g->count;++i) {
        int32_t pos[3]; memcpy(pos,g->node[i].pos,sizeof pos);
        q->supported[i]=g->node[i].supported && in_range(s,pos,28000,28000) &&
            support(s,pos,NULL) && pos[1]==g->node[i].pos[1];
        q->d[i]=UINT32_MAX;
    }
    if(!q->supported[start]) return ACR_GEN1_MIXED_NO_PATH;
    unsigned valid=0;
    for(unsigned i=0;i<g->count;++i) valid+=!!(goals[i] && q->supported[i]);
    if(!valid) return ACR_GEN1_MIXED_NO_PATH;
    q->d[start]=0;
        q->initialized=1;q->u=g->count;
    }
    unsigned goal=g->count, spent=0;
    for(;;) {
        if(q->u==g->count) {
            unsigned u=g->count;
            for(unsigned j=0;j<g->count;++j)
                if(!q->done[j] && q->d[j]!=UINT32_MAX && (u==g->count || q->d[j]<q->d[u])) u=j;
            if(u==g->count) return ACR_GEN1_MIXED_NO_PATH;
            if(goals[u]) {goal=u;break;}
            q->done[u]=1;q->u=u;q->v=0;q->k=0;
        }
        unsigned u=q->u,v=q->v;
        if(v==g->count) {q->u=g->count;continue;}
        if(!q->k) {
            if(q->done[v] || !q->supported[v] || v==u) {++q->v;continue;}
            unsigned excluded=0;
            for(unsigned k=0;k<p->excluded_count;++k)
                if(!memcmp(p->excluded[k].from,g->node[u].pos,sizeof g->node[u].pos) &&
                   !memcmp(p->excluded[k].to,g->node[v].pos,sizeof g->node[v].pos)) {excluded=1;break;}
            if(excluded) {++q->v;continue;}
            q->edge=(acr_gen1_mixed_leg){0};q->edge.from=u;q->edge.to=v;q->best=UINT_MAX;
            unsigned ground=g->cost[u][v]?link(s,g->node[u].pos,g->node[v].pos,4096):0;
            if(ground) {q->best=(ground+p->ground_units_per_tick-1)/p->ground_units_per_tick;q->edge.ticks=q->best;q->k=p->clearance_count;}
            else {
                int64_t dx=(int64_t)g->node[v].pos[0]-g->node[u].pos[0],dz=(int64_t)g->node[v].pos[2]-g->node[u].pos[2];
                if((uint64_t)(dx*dx+dz*dz)>(uint64_t)p->limits.max_horizontal*p->limits.max_horizontal) {++q->v;continue;}
            }
        }
        while(q->k<p->clearance_count) {
            if(q->used==p->max_probes) return ACR_GEN1_MIXED_BUDGET;
            if(spent==slice) return ACR_GEN1_MIXED_PENDING;
            ++spent;++q->used;if(probes)*probes=q->used;
            acr_gen1_flight_limits l=p->limits;l.clearance=p->clearances[q->k++];
            acr_gen1_flight_candidate c;acr_gen1_flight_trial t;
            if(!acr_gen1_navgraph_flight(g,s,u,v,&l,&c) || !acr_gen1_navgraph_trial(s,def,&c,p->energy,p->max_ticks,&t) || t.drained || t.min_energy<(int32_t)p->min_reserve) continue;
            unsigned cost=t.ticks+p->flight_overhead;
            if(cost<q->best) {q->best=cost;q->edge.flight=1;q->edge.ticks=t.ticks;q->edge.clearance=l.clearance;q->edge.candidate=c;q->edge.trial=t;}
        }
        if(q->best!=UINT_MAX && q->best<UINT32_MAX-q->d[u] && q->d[u]+q->best<q->d[v]) {q->d[v]=q->d[u]+q->best;q->parent[v]=q->edge;}
        ++q->v;q->k=0;
    }
    acr_gen1_mixed_route route={0};route.estimated_ticks=q->d[goal];
    for(unsigned v=goal;v!=start;v=q->parent[v].from) {
        if(route.count>=g->count-1 || q->parent[v].to!=v) return ACR_GEN1_MIXED_INVALID;
        route.leg[route.count++]=q->parent[v];
    }
    for(unsigned i=0;i<route.count/2;++i) {
        acr_gen1_mixed_leg tmp=route.leg[i];route.leg[i]=route.leg[route.count-1-i];route.leg[route.count-1-i]=tmp;
    }
    *out=route;*selected=goal;return ACR_GEN1_MIXED_FOUND;
}

acr_gen1_mixed_status acr_gen1_navgraph_mixed_any(const acr_gen1_navgraph *g,const acr_gen1_stage *s,const acr_gen1_ac_def *def,unsigned start,const unsigned *goals,unsigned *selected,const acr_gen1_mixed_policy *p,acr_gen1_mixed_route *out,unsigned *probes) {
    acr_gen1_mixed_search q={0};
    return acr_gen1_navgraph_mixed_step(&q,UINT_MAX,g,s,def,start,goals,selected,p,out,probes);
}

acr_gen1_mixed_status acr_gen1_navgraph_mixed(const acr_gen1_navgraph *g,
        const acr_gen1_stage *s,const acr_gen1_ac_def *def,unsigned start,
        unsigned goal,const acr_gen1_mixed_policy *p,acr_gen1_mixed_route *out,
        unsigned *probes) {
    unsigned goals[ACR_GEN1_NAVGRAPH_MAX]={0},selected;
    if(!g || goal>=g->count || goal>=ACR_GEN1_NAVGRAPH_MAX) {
        if(probes) *probes=0;
        return ACR_GEN1_MIXED_INVALID;
    }
    goals[goal]=1;
    return acr_gen1_navgraph_mixed_any(g,s,def,start,goals,&selected,p,out,probes);
}
