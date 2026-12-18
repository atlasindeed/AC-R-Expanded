/* Validate declarative career packs and native mission references. Optional
 * import directory checks existence of primary and borrowed stage assets;
 * this is a preflight, not proof that a scenario has been played. */
#include "acr_gen1_career.h"
#include "acr_gen1_custom.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static acr_gen1_mission_list missions;
static acr_gen1_mspec spec;
static g4_pack pack;
static int has_file(const char *root,int map,const char *file) {
    char path[2048];int n=snprintf(path,sizeof path,"%s/stages/%02d/%s",root,map,file);
    if(n<0||(size_t)n>=sizeof path)return 0;
    FILE *f=fopen(path,"rb");if(!f){fprintf(stderr,"missing: %s\n",path);return 0;}int c=fgetc(f);fclose(f);return c!=EOF;
}
int main(int argc,char **argv) {
    if(argc<2||argc>3){fprintf(stderr,"usage: acr-game4-check <pack.g4> [import-dir]\n");return 2;}
    FILE *f=fopen(argv[1],"rb");if(!f){perror(argv[1]);return 2;}
    char *text=malloc(65537);if(!text){fclose(f);return 2;}
    size_t n=fread(text,1,65536,f);int extra=fgetc(f);int bad=ferror(f);fclose(f);
    if(extra!=EOF||bad||memchr(text,0,n)){free(text);fprintf(stderr,"invalid or oversized pack\n");return 2;}
    text[n]=0;char err[128];g4_status r=g4_pack_read(&pack,text,err,sizeof err);free(text);
    if(r!=G4_OK){fprintf(stderr,"%s: %s\n",argv[1],err);return 1;}
    acr_gen1_missions_build(&missions,NULL);r=g4_pack_validate(&pack,&missions);
    if(r!=G4_OK){fprintf(stderr,"%s: unresolved or unsupported mission reference (%d)\n",argv[1],r);return 1;}
    int ok=1;for(unsigned i=0;i<pack.templates;i++){
        const g4_template *t=&pack.job[i];acr_gen1_custom c;
        if(!acr_gen1_custom_find(t->mission,&c)||!acr_gen1_custom_builtin_spec(&c,&spec,err,sizeof err)){fprintf(stderr,"%s: native spec unavailable\n",t->id);ok=0;continue;}
        int ready=1;if(argc==3){
            ready=has_file(argv[2],c.map,"stage.toml")&has_file(argv[2],c.map,"objects.toml")&has_file(argv[2],c.map,"collision.txt")&has_file(argv[2],c.map,"visual.obj");
            if(c.add_from>=0)ready &= has_file(argv[2],c.add_from,"objects.toml");
            if(c.add_from2>=0)ready &= has_file(argv[2],c.add_from2,"objects.toml");
            for(unsigned j=0;j<c.adds;j++)if(c.add[j].src==2)ready &= has_file(argv[2],c.add[j].umap,"objects.toml");
        }
        printf("%s -> %s map %d, window [%u,%u), %u ticks, %u C; %s\n",t->id,t->mission,c.map,t->opens,t->expires,t->duration,t->reward,argc==2?"native spec OK (assets unchecked)":ready?"stage-file preflight OK":"missing stage files");ok &= ready;
    }
    printf("%s v%u: %u organizations, %u regions, %u templates\n",pack.id,pack.version,pack.orgs,pack.regions,pack.templates);
    return ok?0:1;
}
