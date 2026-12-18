/* E02: large authored collision with deterministic reference comparisons. */
#include "acr_gen1_stage.h"
#include "acr_model.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

static int fail;
#define CHECK(x) do { if (!(x)) { fprintf(stderr,"FAIL %d: %s\n",__LINE__,#x); ++fail; } } while (0)
#ifdef LARGE_WORLD
#include "stage_fight.h"
#define SIDE 128
#define RUNS 3000
#define STRIDE 31
#else
#define SIDE 40
#define RUNS 30000
#define STRIDE 1
#endif
#define TILES (SIDE*SIDE)
#define SPACING 2500
static int center(int i) { return (i-SIDE/2)*SPACING; }

static int setup(acr_gen1_stage *s) {
    char *text=malloc(TILES*120+2048);
    if (!text) return 0;
    size_t n=(size_t)sprintf(text,ACR_GEN1_STAGE_WIDE_MARKER "\n");
    for(int z=0;z<SIDE;++z) for(int x=0;x<SIDE;++x) {
        int cx=center(x),cz=center(z);
        n+=(size_t)sprintf(text+n,"area %d -500 %d %d 0 %d %d 0 %d 0 0\n",cx-1250,cz-1250,cx+1250,cz+1250,cx,cz);
        const int32_t v[4][3]={{cx-1250,0,cz-1250},{cx+1250,0,cz-1250},{cx+1250,0,cz+1250},{cx-1250,0,cz+1250}};
        s->next_area=(int16_t)(z*SIDE+x);
        if (!acr_gen1_stage_add(s,v,4)) { free(text); return 0; }
    }
    sprintf(text+n,"model 0 4 1\nv -5000 0 -5000\nv 5000 0 -5000\nv -5000 0 5000\nv 5000 0 5000\np 33797 0 4096 0 0 1 8 16 24\n");
    int ok=acr_gen1_stage_parse_game(text,s);free(text);return ok;
}

static unsigned query(const acr_gen1_stage *s, unsigned i, int compare, const acr_gen1_stage *ref) {
    int x=center((int)(i*17%SIDE)),z=center((int)(i*7/SIDE%SIDE));
    int32_t p[3]={x,-30,z},a[3]={x,-200,z},b[3]={x,200,z},step[3]={0,40,0};
    int32_t floor=-999,of=-999,t=-999,ceil=-999;int area=-99,fa=-99;
    int f=acr_gen1_stage_floor_probe_area(s,p,37,212,5,&floor,&fa);
    int o=acr_gen1_stage_floor(s,x,z,-30,&of);
    int h=acr_gen1_stage_segment_area(s,a,b,&t,&area);
    int c=acr_gen1_stage_ceiling(s,x,z,100,&ceil);
    int m=acr_gen1_stage_try(s,p,step,100,212,5);
    if(compare) {
        int32_t v=-999,of2=-999,t2=-999,c2=-999,st[3]={0,40,0}; int ar=-99,fa2=-99;
        CHECK(f==acr_gen1_stage_floor_probe_area(ref,p,37,212,5,&v,&fa2)&&floor==v&&fa==fa2);
        CHECK(o==acr_gen1_stage_floor(ref,x,z,-30,&of2)&&of==of2);
        CHECK(h==acr_gen1_stage_segment_area(ref,a,b,&t2,&ar)&&t==t2&&area==ar);
        CHECK(c==acr_gen1_stage_ceiling(ref,x,z,100,&c2)&&ceil==c2);
        CHECK(m==acr_gen1_stage_try(ref,p,st,100,212,5)&&!memcmp(step,st,sizeof st));
        CHECK(f&&o&&h&&c&&floor==0&&of==0&&ceil==0&&t==512&&fa==area);
    }
    return (unsigned)(floor+of+t+ceil+area+fa+step[1]+m);
}
static char *load(const char *path) {
    FILE *f=fopen(path,"rb"); if(!f)return NULL;
    if(fseek(f,0,SEEK_END)){fclose(f);return NULL;}
    long n=ftell(f);rewind(f);char *s=n>=0?malloc((size_t)n+1):NULL;
    if(s){size_t got=fread(s,1,(size_t)n,f);s[got]=0;if(got!=(size_t)n){free(s);s=NULL;}}
    fclose(f);return s;
}
static void visual_check(const char *dir) {
    char path[1024];snprintf(path,sizeof path,"%s/visual.obj",dir);char *o=load(path);
    snprintf(path,sizeof path,"%s/visual.mtl",dir);char *m=load(path);
    acr_mtl mtl;acr_mesh mesh={0};
    int ok=o&&m&&acr_mtl_parse(m,&mtl)&&acr_obj_parse(o,&mtl,&mesh);
    CHECK(ok);
    if(ok){
        float lo[3]={0},hi[3]={0}; unsigned char seen[729]={0};int areas=0;
        for(int i=0;i<mesh.tri_count;++i){
            int a=mesh.area[i];if(a>=0&&a<729&&!seen[a]){seen[a]=1;++areas;}
            for(int j=0;j<3;++j)for(int k=0;k<3;++k){float v=mesh.v[3*i+j].p[k];if(v<lo[k])lo[k]=v;if(v>hi[k])hi[k]=v;}
        }
        printf("real visual import: %d triangles, %d materials, %d areas, x %.0f..%.0f, z %.0f..%.0f\n",mesh.tri_count,mtl.count,areas,lo[0],hi[0],lo[2],hi[2]);
        CHECK(areas==729&&mesh.tri_count>20000&&lo[0]<-49000&&hi[0]>49000&&lo[2]<-49000&&hi[2]>49000);
    }
    acr_mesh_free(&mesh);free(o);free(m);
}
/* Move records across unrelated subtrees, including the final partial leaf.
 * The linear view shares geometry but never consults a derived bound. */
static void motion_check(acr_gen1_stage *s, const acr_gen1_stage *ref) {
    unsigned state = 787;
    for (unsigned j=0;j<300;++j) {
        state = state*1664525u + 1013904223u;
        int id = j==0 ? TILES-1 : (int)(state%TILES);
        int x=center(id%SIDE), z=center(id/SIDE);
        int32_t step[3]={-x+173, -1000-(int32_t)j, -z-127};
        acr_gen1_stage_move_area(s,id,step);
        int32_t a[3]={173,-3400,-127}, b[3]={173,250,-127};
        int32_t t=-1,u=-1; int area=-1,other=-1;
        CHECK(acr_gen1_stage_segment_area(s,a,b,&t,&area));
        CHECK(acr_gen1_stage_segment_area(ref,a,b,&u,&other));
        CHECK(t==u && area==id && other==id);
        CHECK(acr_gen1_stage_floor_probe_area(s,a,37,212,5,&t,&area));
        CHECK(acr_gen1_stage_floor_probe_area(ref,a,37,212,5,&u,&other));
        CHECK(t==u && area==id && other==id);
        for(int k=0;k<3;++k)step[k]=-step[k];
        acr_gen1_stage_move_area(s,id,step);
        a[0]=b[0]=x; a[2]=b[2]=z;
        CHECK(acr_gen1_stage_segment_area(s,a,b,&t,&area)&&area==id);
        CHECK(acr_gen1_stage_floor_probe_area(s,a,37,212,5,&t,&area)&&area==id);
    }
}

/* Two vertical panels sharing one area but separated by many source records. */
static void wall_check(void) {
    acr_gen1_stage w={0};
    for(int i=0;i<1041;++i){
        int x=i*100;
        const int32_t v[4][3]={{x,-400,-400},{x,0,-400},{x,0,400},{x,-400,400}};
        w.next_area=i==1040?0:(int16_t)i;
        CHECK(acr_gen1_stage_add(&w,v,4));
    }
    CHECK(acr_gen1_stage_parse_game(ACR_GEN1_STAGE_WIDE_MARKER "\narea 0 -400 -400 0 0 400 0 0 0 0 0\nmodel 0 0 0\n",&w));
    CHECK(w.poly_blocks);
    acr_gen1_stage ref=w;ref.poly_blocks=NULL;ref.area_blocks=NULL;
    int32_t shift[3]={500,0,0};
    acr_gen1_stage_move_area(&w,0,shift);
    unsigned hits=0;
    for(int x=2;x<105000;x+=53){
        int32_t a=x,b=x,z=0,q=0;
        int h=acr_gen1_stage_push(&w,&a,&z,0,250,38,5);
        CHECK(h==acr_gen1_stage_push(&ref,&b,&q,0,250,38,5)&&a==b&&z==q);
        hits+=h!=0;
    }
    CHECK(hits>500);
    int32_t a[3]={104450,-100,0},b[3]={104550,-100,0},t;
    int id;
    CHECK(acr_gen1_stage_segment_area(&w,a,b,&t,&id)&&id==0&&t==512);
    acr_gen1_stage_free(&w);
}

int main(void) {
    acr_gen1_world_mirror=1;acr_gen1_stage s={0};
    if(!setup(&s)) { acr_gen1_stage_free(&s); return 1; }
    CHECK(s.areas==TILES&&s.polys==TILES&&s.poly_blocks&&s.area_blocks);
    /* Shallow read-only view: original solver, with the derived index disabled. */
    acr_gen1_stage ref=s;ref.poly_blocks=NULL;ref.area_blocks=NULL;
    for(unsigned i=0;i<TILES;i+=STRIDE) query(&s,i,1,&ref);
    const int32_t tie[3]={center(15)+1250,-30,center(0)};
    int32_t fy;int fa;
    CHECK(acr_gen1_stage_floor_probe_area(&s,tie,37,212,5,&fy,&fa)&&fa==15);
    const int32_t shift[3]={180000,500,-20000};
    acr_gen1_stage_move_area(&s,0,shift);
    int32_t pos[3]={center(0)+shift[0],470,center(0)+shift[2]};
    CHECK(acr_gen1_stage_floor_probe_area(&s,pos,37,212,5,&fy,&fa)&&fy==500&&fa==0);
    int32_t a[3]={pos[0],300,pos[2]},b[3]={pos[0],700,pos[2]},t;
    CHECK(acr_gen1_stage_segment_area(&s,a,b,&t,&fa)&&t==512&&fa==0);
    pos[0]=center(0);pos[1]=-30;pos[2]=center(0);
    CHECK(!acr_gen1_stage_floor_probe(&s,pos,37,212,5,&fy));
    const int32_t back[3]={-180000,-500,20000}; acr_gen1_stage_move_area(&s,0,back);
    motion_check(&s,&ref);
    wall_check();
#ifdef LARGE_WORLD
    /* Same pilots and seed, beyond the legacy signed 16-bit map boundary. */
    const int32_t starts[2][4]={{60000,0,-1800,0},{60000,0,1800,2048}};
    int32_t far,low,ap[2];
    uint64_t trace[2];
    for(int k=0;k<2;++k){
        const acr_gen1_stage *map=k?&s:&ref;
        acr_gen1_ac_def def=make_def(map);
        clock_t start=clock();
        trace[k]=ai_fight(map,&def,starts,&far,&low,ap);
        printf("native AI %s AP %d/%d far %d lowest %d trace %llx CPU %.6fs\n",
               k?"indexed":"linear",ap[0],ap[1],far,low,(unsigned long long)trace[k],
               (double)(clock()-start)/CLOCKS_PER_SEC);
        CHECK(far>=59000 && low<100 && (ap[0]<8000||ap[1]<8000));
    }
    CHECK(trace[0]==trace[1]);
#endif
    unsigned sums[2]={0};double elapsed[2];
    for(int k=0;k<2;++k){clock_t start=clock(); for(unsigned i=0;i<RUNS;++i) sums[k]+=query(k?&s:&ref,i,0,NULL); elapsed[k]=(double)(clock()-start)/CLOCKS_PER_SEC;}
    CHECK(sums[0]==sums[1]);
    printf("%d areas, %d polygons, extent %d x %d; %d queries per path\n",TILES,TILES,SIDE*SPACING,SIDE*SPACING,5*RUNS);
    printf("linear %.6fs, indexed %.6fs, ratio %.2fx; checksums %u / %u\n",elapsed[0],elapsed[1],elapsed[1]>0?elapsed[0]/elapsed[1]:0,sums[0],sums[1]);
    const char *real=getenv("ACR_EVOLUTION_STAGE");if(real&&*real)visual_check(real);
    acr_gen1_stage_free(&s);return fail?1:0;
}
