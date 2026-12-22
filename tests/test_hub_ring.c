#include "nest_loading.h"
#include "nest_ring.h"
#include <stdio.h>
static int failures;
#define EXPECT(c) do { if (!(c)) { fprintf(stderr,"FAIL line %d: %s\n",__LINE__,#c); ++failures; } } while (0)
int main(void) {
    for (int w = 640; w <= 853; w += 213) {
        EXPECT(nest_margin(w, 0) == w/2.f);
        EXPECT(nest_margin(w, 0.5f) >= w/4.f - 0.5f && nest_margin(w, 0.5f) <= w/4.f + 0.5f);
        EXPECT(nest_margin(w, 1) == 0);
    }
    EXPECT(nest_margin(854, 0.5f) == 214);
    float progress = nest_progress(0, 500.f/1000);
    EXPECT(nest_progress(progress, 500.f/1500) == 0.5f);
    EXPECT(nest_progress(progress, 900.f/1500) > progress);
    EXPECT(nest_progress(progress, 1600.f/1500) == 1);
    for (int n=1;n<=9;++n) {
        EXPECT(nest_row_height(n)>=32);
        EXPECT(NEST_ROW_Y+n*nest_row_height(n)<408);
    }
    EXPECT(NEST_ROW_X+NEST_ROW_W<NEST_AC_X-2);
    EXPECT(NEST_AC_X+NEST_AC_W+2<640 && NEST_AC_Y+NEST_AC_H+2<408);
    float pos = X_MAIL;
    int col = acr_hub_step(X_MAIL, 1, X_COLS, &pos);
    EXPECT(col == X_SYSTEM && pos == -1);
    pos = 0;
    col = acr_hub_step(X_SYSTEM, -1, X_COLS, &pos);
    EXPECT(col == X_MAIL && pos == X_COLS);
    pos = X_MAIL + 0.5f;
    col = acr_hub_step(X_MAIL, 1, X_COLS, &pos);
    EXPECT(col == X_SYSTEM && pos == -0.5f);
    pos = X_GARAGE;
    col = acr_hub_step(X_GARAGE, 1, X_COLS, &pos);
    EXPECT(col == X_SHOP);
    col = acr_hub_step(col, 1, X_COLS, &pos);
    EXPECT(col == X_MISSION);
    col = acr_hub_step(col, 1, X_COLS, &pos);
    EXPECT(col == X_MAIL);
    for (int i = -80; i < 80; ++i) {
        int n = acr_hub_index(i, X_COLS);
        EXPECT(n >= 0 && n < X_COLS && (i-n)%X_COLS == 0);
    }
    EXPECT(nest_slot(NEST_EX)==nest_slot(X_ARENA)+1);
    EXPECT(nest_advance(75,0,100)==0 && nest_advance(200,1,500)==NEST_DOCK_MS);
    EXPECT(nest_advance(nest_advance(0,1,137),0,137)==0);
    /* Splitting a turn over different frame rates preserves the arc.
     * Time left in the final frame can go towards docking. */
    int dt=120;
    float half=nest_turn(0,1,&dt);
    EXPECT(dt==0 && fabsf(half-0.75f)<0.0001f);
    float split=0;
    for (int i=0;i<12;++i) { dt=10; split=nest_turn(split,1,&dt); }
    EXPECT(fabsf(split-half)<0.0001f);
    dt=170;
    EXPECT(nest_turn(half,1,&dt)==1 && dt==50);
    dt=20;
    EXPECT(nest_turn(half,0,&dt)<half);
    for (int step=-48;step<=48;++step) {
        nest_card cards[NEST_COUNT];
        nest_layout(cards,step/48.f,X_SYSTEM,0);
        for (int i=0;i<NEST_COUNT;++i) {
            const nest_card *p=&cards[i];
            const nest_point a=nest_project(p,0,0), b=nest_project(p,160,0);
            const nest_point d=nest_project(p,0,96);
            EXPECT((b.x-a.x)*(d.y-a.y)>(d.x-a.x)*(b.y-a.y));
            if (p->depth<0.5f) EXPECT(p->pitch<0.38f);
            for (int j=0;j<4;++j) {
                const nest_point corner=nest_project(p,(j&1)*160,(j>>1)*96);
                EXPECT(corner.x>=0 && corner.x<=640 && corner.y>=0 && corner.y<=480);
            }
        }
    }
    for (int slot=0;slot<NEST_COUNT;++slot) {
        const int selected=nest_column(slot);
        EXPECT(nest_slot(selected)==slot);
        nest_card cards[NEST_COUNT];
        nest_layout(cards,(float)slot,selected,0);
        const nest_card front=cards[NEST_COUNT-1];
        EXPECT(front.col==selected && front.x==320 && front.y>300 && front.pitch==1);
        const nest_point l=nest_project(&front,0,0), r=nest_project(&front,160,0);
        EXPECT(l.y==r.y && r.x-l.x>170);
        for (int i=NEST_COUNT-3;i<NEST_COUNT-1;++i) {
            const nest_point a=nest_project(&cards[i],0,0), b=nest_project(&cards[i],160,0);
            EXPECT(cards[i].x<320 ? a.y<b.y : a.y>b.y);
        }
        EXPECT(front.size>cards[0].size && front.alpha>cards[0].alpha);
        for (int ms=0;ms<=NEST_DOCK_MS;ms+=5) {
            nest_layout(cards,(float)slot,selected,ms);
            unsigned seen=0;
            for (int i=0;i<NEST_COUNT;++i) {
                const nest_card p=cards[i];
                EXPECT(!i || cards[i-1].depth<=p.depth);
                EXPECT(p.x>=p.size/2 && p.x+p.size/2<=640);
                EXPECT(p.y>=p.size*0.29f && p.y+p.size*0.29f<=480);
                EXPECT(p.alpha>=0 && p.alpha<=1);
                if (ms==NEST_DOCK_MS && p.col!=selected) EXPECT(!p.alpha);
                seen|=1u<<p.col;
            }
            EXPECT(seen==(1u<<NEST_COUNT)-1);
        }
        EXPECT(cards[NEST_COUNT-1].x==115 && cards[NEST_COUNT-1].y==72);
    }
    return failures ? 1 : 0;
}
