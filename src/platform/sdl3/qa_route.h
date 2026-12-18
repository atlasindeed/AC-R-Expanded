/* Local direct-sortie route file adapter. Navigation itself is in gen1.
 * Columns: x y z horizontal_radius vertical_radius use_period combat [confirm_point_id [flight_clearance]].
 * Flight rows use -1 for no confirmation and require zero Use/combat. */
#ifndef ACR_QA_ROUTE_H
#define ACR_QA_ROUTE_H
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <ctype.h>
#include <errno.h>
#include "../../gen1/acr_gen1_nav.h"
#include "../../gen1/acr_gen1_stage.h"
typedef acr_gen1_nav_point qa_point;
typedef acr_gen1_nav qa_route;
static int qa_route_parse(qa_route *r, FILE *f) {
    char line[256];
    memset(r,0,sizeof *r);
    if (!f) return 0;
    while (fgets(line,sizeof line,f)) {
        long v[8]; char *s=line;
        if (!strchr(line,'\n') && !feof(f)) goto invalid;
        while (isspace((unsigned char)*s)) ++s;
        if (*s=='#'||!*s) continue;
        if (r->count==ACR_GEN1_NAV_MAX_POINTS) goto invalid;
        for (unsigned k=0;k<7;++k) {
            char *end;
            errno=0; v[k]=strtol(s,&end,10);
            if (s==end || errno==ERANGE || (*end && !isspace((unsigned char)*end))) goto invalid;
            s=end;
        }
        while (isspace((unsigned char)*s)) ++s;
        unsigned confirm=0, flight=0;
        if (*s) {
            char *end;
            errno=0; v[7]=strtol(s,&end,10);
            if (s==end || errno==ERANGE || v[7]<-1 || v[7]>=ACR_GEN1_POINTS || (*end && !isspace((unsigned char)*end))) goto invalid;
            s=end; while (isspace((unsigned char)*s)) ++s;
            confirm=(unsigned)(v[7]+1);
            if (*s) {
                errno=0; long clearance=strtol(s,&end,10);
                if(s==end || errno==ERANGE || clearance<1 || clearance>4096 || v[7]!=-1 || v[5] || v[6]) goto invalid;
                flight=(unsigned)clearance;
                s=end; while(isspace((unsigned char)*s)) ++s;
            }
            if(v[7]==-1 && !flight) goto invalid;
        }
        if (*s || v[0]<-ACR_GEN1_STAGE_WIDE_LIMIT || v[0]>ACR_GEN1_STAGE_WIDE_LIMIT || v[1]<-ACR_GEN1_STAGE_WIDE_LIMIT || v[1]>ACR_GEN1_STAGE_WIDE_LIMIT || v[2]<-ACR_GEN1_STAGE_WIDE_LIMIT || v[2]>ACR_GEN1_STAGE_WIDE_LIMIT ||
            v[3]<50 || v[3]>4000 || v[4]<50 || v[4]>10000 || v[5]<0 || v[5]>600 || v[6]<0 || v[6]>1) goto invalid;
        qa_point p={(int)v[0],(int)v[1],(int)v[2],(int)v[3],(int)v[4],(int)v[5],(int)v[6],confirm,flight,0};
        r->p[r->count++]=p;
    }
    if (ferror(f)) goto invalid;
    return r->count!=0;
invalid:
    memset(r,0,sizeof *r); return 0;
}
static inline int qa_route_load(qa_route *r, const char *path) {
    FILE *f=fopen(path,"r");
    const int ok=qa_route_parse(r,f);
    if (f) fclose(f);
    return ok;
}
static inline int qa_route_combat(const qa_route *r) { return acr_gen1_nav_combat(r); }
static inline int qa_route_step(qa_route *r, const acr_gen1_battle *b, acr_gen1_input *in, acr_gen1_actions *act) {
    return acr_gen1_nav_step(r,b,0,in,act);
}
#endif
