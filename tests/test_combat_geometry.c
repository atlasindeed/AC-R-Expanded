/* Render-independent regression fixture for shared weapon geometry. */
#include "demo_combat_geometry.h"
#include <stdio.h>
#include <string.h>
#define CHECK(x) do {if(!(x)){fprintf(stderr,"line %d: %s\n",__LINE__,#x);return 1;}}while(0)
static demo_model m;
static demo_ac d;
static acr_gen1_fighter f;
static void node(int i,int kind,int piece){
    m.skel.node[i].parent=-1;m.skel.node[i].draw_kind=(uint8_t)kind;m.skel.node[i].draw_piece=(uint8_t)piece;
}
static void tube(int kind,int piece,int n,short x,short y,short z){
    demo_part_model *p=&m.part[kind];p->present=1;if(p->pieces<=piece)p->pieces=piece+1;
    if(p->tubes[piece]<=n)p->tubes[piece]=n+1;
    short t[6]={x,y,z,x,y,(short)(z+64)};memcpy(p->tube[piece][n],t,sizeof t);
}
int main(void){
    m.ok=1;m.skel.count=4;
    node(0,ACR_PART_ARMS,0);node(1,ACR_PART_ARMS,4);node(2,ACR_PART_BACK_LEFT,0);node(3,ACR_PART_CORE,0);
    /* The model's right is -x; pieces intentionally arrive in reverse side order. */
    tube(ACR_PART_ARMS,0,0,-160,400,120);
    tube(ACR_PART_ARMS,4,0,160,400,120);
    tube(ACR_PART_ARMS,4,1,176,400,120);
    tube(ACR_PART_BACK_LEFT,0,0,128,320,96);
    m.part[ACR_PART_CORE].present=1;m.part[ACR_PART_CORE].pieces=1;m.part[ACR_PART_CORE].has_intercept[0]=1;
    m.part[ACR_PART_CORE].intercept[0][1]=320;
    acr_pose pose;acr_pose_bind(&m.skel,&pose);float out[4][3];memset(out,0xcc,sizeof out);
    CHECK(demo_weapon_barrels(&m,&pose,ACR_GEN1_MOUNT_ARMS,0,out)==7);
    CHECK(out[0][0]==-40&&out[1][0]==-44&&out[2][0]==40);
    CHECK(out[3][0]==0&&out[3][1]==0&&out[3][2]==0);
    CHECK(demo_weapon_barrels(&m,&pose,ACR_GEN1_MOUNT_BACK,0,out)==1);
    CHECK(out[0][0]==-32&&out[0][1]==80&&out[0][2]==24);
    d.weapons=1;d.weapon[0].mount=ACR_GEN1_MOUNT_ARMS;d.weapon[0].aim_table=255;
    demo_weapon_muzzles(&m,&d);
    CHECK(d.weapon[0].barrel_ok==7&&d.weapon[0].muzzle_ok&&d.weapon[0].muzzle[0]==-40);
    f.weapons=1;f.weapon[0].kind=ACR_GEN1_MISSILE;f.weapon[0].mount=ACR_GEN1_MOUNT_BACK;
    f.weapon[0].aim_table=255;f.weapon[0].volley_a=1;
    demo_fighter_tubes(&m,&f);CHECK(f.weapon[0].tubes_posed&&f.weapon[0].tubes[0]==1);
    CHECK(f.weapon[0].tube[0][0][0]==-32&&f.weapon[0].tube[0][0][1]==80&&f.weapon[0].tube[0][0][2]==24);
    CHECK(f.weapon[0].tube[0][0][3]==0&&f.weapon[0].tube[0][0][4]==0);
    demo_fighter_intercept(&m,&f);CHECK(f.intercept_at_ok&&f.intercept_at[1]==80);
    m.ok=0;demo_weapon_muzzles(&m,&d);demo_fighter_intercept(&m,&f);
    CHECK(!d.weapon[0].muzzle_ok&&!d.weapon[0].barrel_ok&&!f.intercept_at_ok);
    puts("shared combat geometry: reversed asymmetric arm barrels, deterministic missing slots, back tube, interceptor, invalid model passed");return 0;
}
