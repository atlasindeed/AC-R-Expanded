#ifndef ACR_NEST_RING_H
#define ACR_NEST_RING_H
#include "hub_ring.h"
#include <math.h>

/* EX is a shortcut next to Arena. Keep the hangar's category IDs stable. */
enum { NEST_EX = X_COLS, NEST_COUNT, NEST_DOCK_MS = 300 };
static inline int nest_slot(int col) {
    return col == NEST_EX ? X_ARENA+1 : col + (col>X_ARENA);
}
static inline int nest_column(int slot) {
    return slot == X_ARENA+1 ? NEST_EX : slot - (slot>X_ARENA+1);
}
static inline int nest_advance(int ms, int open, int elapsed) {
    if (elapsed<0) return ms;
    if (open) return elapsed>=NEST_DOCK_MS-ms ? NEST_DOCK_MS : ms+elapsed;
    return elapsed>=ms ? 0 : ms-elapsed;
}
/* The bezel sits two HUD units outside the model viewport. */
enum { NEST_AC_X=354, NEST_AC_Y=56, NEST_AC_W=244, NEST_AC_H=338,
       NEST_ROW_X=54, NEST_ROW_W=276, NEST_ROW_Y=101 };
static inline int nest_row_height(int count) {
    return count>6 ? (396-NEST_ROW_Y)/count : 48;
}
typedef struct nest_card {
    int col;
    float x,y,size,depth,alpha;
    float cosine,sine,pitch;
} nest_card;

/* Decelerate over 240 ms for one slot. Remaining distance is quadratic
 * in time, so reversing mid-turn does not require a phase reset. */
static inline float nest_turn(float pos,float target,int *elapsed) {
    if (pos==target || *elapsed<=0) return pos;
    const float left=240*sqrtf(fabsf(target-pos));
    if (*elapsed>=left) {
        *elapsed-=(int)ceilf(left);
        return target;
    }
    const float step=(left-*elapsed)/240;
    *elapsed=0;
    return target+copysignf(step*step,pos-target);
}

typedef struct nest_point { float x,y; } nest_point;

/* Local artwork uses a 160 x 96 canvas. Rotate in the plane of the
 * ring, then foreshorten depth. Positive depth points at the viewer. */
static inline nest_point nest_project(const nest_card *p,float x,float y) {
    const float u=(x-80)/160, v=(y-48)/160;
    const float across=p->cosine*u+p->sine*v;
    const float away=p->cosine*v-p->sine*u;
    const float scale=p->size/(1-0.22f*(1-p->pitch)*away);
    return (nest_point){p->x+scale*across,p->y+scale*away*p->pitch};
}

/* Logical 640x480, centered in a widescreen viewport. Draw far to near. */
static inline void nest_layout(nest_card cards[NEST_COUNT], float pos, int col, int ms) {
    const float t=(float)ms/NEST_DOCK_MS;
    const float dock=t*t*(3-2*t);
    for (int i=0;i<NEST_COUNT;++i) {
        const float angle=(i-pos)*(6.28318530718f/NEST_COUNT);
        const float c=cosf(angle), sn=sinf(angle);
        const float z=(1+c)*0.5f;
        const float view=1/(1-0.28f*c);
        /* The front card stands up only in the last part of a turn.
         * The rest remain on the sloped carousel, including at the seam. */
        const float f=fminf(1,fmaxf(0,(c-0.77f)/0.23f));
        const float lift=f*f*(3-2*f);
        nest_card p={nest_column(i),320+222*sn*view,207+75*c*view,
                     (99+18*c)*view+12*lift,z,0.38f+0.48f*z*z+0.14f*lift,
                     c,sn,0.29f+0.15f*z+0.56f*lift};
        if (p.col==col) {
            p.x+=(115-p.x)*dock;
            p.y+=(72-p.y)*dock;
            p.size+=(126-p.size)*dock;
        } else {
            p.y+=dock*128;
            p.alpha*=1-dock;
            p.size*=1-dock*0.7f;
        }
        int j=i;
        while (j>0 && cards[j-1].depth>z) { cards[j]=cards[j-1]; --j; }
        cards[j]=p;
    }
}
#endif
