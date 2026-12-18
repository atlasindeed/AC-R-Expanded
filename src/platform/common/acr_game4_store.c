#define _POSIX_C_SOURCE 200809L
#include "acr_game4_store.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#ifdef _WIN32
#include <windows.h>
#include <io.h>
#else
#include <unistd.h>
#include <fcntl.h>
#endif
#define SNAPSHOT_MAX (2u*1024u*1024u)
static char *suffix(const char *base,const char *ext) {
    if (!base || !*base) return NULL;
    size_t n=strlen(base),m=strlen(ext);
    if(n>SIZE_MAX-m-1)return NULL;
    char *s=malloc(n+m+1);if(s){memcpy(s,base,n);memcpy(s+n,ext,m+1);}return s;
}
static g4_status read_file(const char *path,unsigned char **buf,size_t *n) {
    FILE *f=fopen(path,"rb");if(!f)return errno==ENOENT?G4_UNAVAILABLE:G4_IO;
    if(fseek(f,0,SEEK_END)){fclose(f);return G4_IO;}
    long len=ftell(f);if(len<=0||len>SNAPSHOT_MAX||fseek(f,0,SEEK_SET)){fclose(f);return G4_INVALID;}
    unsigned char *b=malloc((size_t)len);if(!b){fclose(f);return G4_CAPACITY;}
    size_t got=fread(b,1,(size_t)len,f);int extra=fgetc(f);int bad=ferror(f);fclose(f);
    if(got!=(size_t)len||extra!=EOF||bad){free(b);return G4_IO;}
    *buf=b;*n=got;return G4_OK;
}
static int sync_file(FILE *f) {
    if(fflush(f))return 0;
#ifdef _WIN32
    return _commit(_fileno(f))==0;
#else
    return fsync(fileno(f))==0;
#endif
}
static int replace(const char *tmp,const char *dest) {
#ifdef _WIN32
    return MoveFileExA(tmp,dest,MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH)!=0;
#else
    if(rename(tmp,dest))return 0;
    /* Best-effort parent sync after the commit point. Returning failure here
     * would make the live state disagree with the already-renamed snapshot. */
    char *dir=suffix(dest,"");if(dir){char *slash=strrchr(dir,'/');if(slash){if(slash==dir)slash[1]=0;else *slash=0;}else strcpy(dir,".");int fd=open(dir,O_RDONLY);if(fd>=0){(void)fsync(fd);close(fd);}free(dir);}
    return 1;
#endif
}
static int write_replace(const char *path,const unsigned char *b,size_t n) {
    char *tmp=suffix(path,".tmp");if(!tmp)return 0;
    /* Only one writer; stale .tmp is uncommitted and may be overwritten. */
    FILE *f=fopen(tmp,"wb");int ok=0;
    if(f){ok=fwrite(b,1,n,f)==n&&sync_file(f);if(fclose(f))ok=0;if(ok)ok=replace(tmp,path);}
    if(!ok)remove(tmp);
    free(tmp);return ok;
}
g4_status g4_store_load(const g4_store *store,int backup,g4_state *out) {
    if(!store||!store->pack||!store->path||!out)return G4_INVALID;
    char *path=suffix(store->path,backup?".bak":"");if(!path)return G4_CAPACITY;
    unsigned char *buf=NULL;size_t n=0;g4_status r=read_file(path,&buf,&n);free(path);
    if(r==G4_OK)r=g4_snapshot_read(out,store->pack,buf,n);
    free(buf);return r;
}
int g4_store_commit(const g4_state *s,void *ctx) {
    g4_store *store=ctx;if(!store||!store->pack||!store->path)return 0;
    store->last_error=g4_state_validate(store->pack,s);if(store->last_error!=G4_OK)return 0;
    unsigned char *old=NULL,*buf=NULL;size_t old_n=0,n=0;g4_state *prior=NULL;char *backup=NULL;
    g4_status r=read_file(store->path,&old,&old_n);
    if(r==G4_UNAVAILABLE){
        /* Missing primary with existing backup is recovery, not a new game. */
        backup=suffix(store->path,".bak");if(!backup){r=G4_CAPACITY;goto done;}
        unsigned char *bak=NULL;size_t bn=0;g4_status b=read_file(backup,&bak,&bn);free(bak);
        if(b!=G4_UNAVAILABLE||s->revision!=1){r=G4_CONFLICT;goto done;}
    }else if(r==G4_OK){
        prior=malloc(sizeof *prior);if(!prior){r=G4_CAPACITY;goto done;}
        r=g4_snapshot_read(prior,store->pack,old,old_n);if(r!=G4_OK)goto done;
        if(strcmp(prior->profile,s->profile)||prior->revision==UINT32_MAX||s->revision!=prior->revision+1){r=G4_CONFLICT;goto done;}
        backup=suffix(store->path,".bak");if(!backup){r=G4_CAPACITY;goto done;}
    }else goto done;
    n=g4_snapshot_write(s,NULL,0);if(!n||n>SNAPSHOT_MAX){r=G4_CAPACITY;goto done;}
    buf=malloc(n);if(!buf){r=G4_CAPACITY;goto done;}if(g4_snapshot_write(s,buf,n)!=n){r=G4_INVALID;goto done;}
    if(old&&!write_replace(backup,old,old_n)){r=G4_IO;goto done;}
    if(!write_replace(store->path,buf,n)){r=G4_IO;goto done;}
    r=G4_OK;
done:free(prior);free(old);free(buf);free(backup);store->last_error=r;return r==G4_OK;
}

g4_status g4_store_restore_backup(const g4_store *store,g4_state *out) {
    if(!store||!out)return G4_INVALID;
    g4_state *tmp=malloc(sizeof *tmp);if(!tmp)return G4_CAPACITY;
    g4_status r=g4_store_load(store,0,tmp);
    /* Do not overwrite an unsupported newer schema or inaccessible file. */
    if(r!=G4_INVALID&&r!=G4_UNAVAILABLE){free(tmp);return r==G4_OK?G4_CONFLICT:r;}
    r=g4_store_load(store,1,tmp);
    if(r==G4_OK){size_t n=g4_snapshot_write(tmp,NULL,0);unsigned char *b=n?malloc(n):NULL;
        if(!b)r=G4_CAPACITY;else if(g4_snapshot_write(tmp,b,n)!=n||!write_replace(store->path,b,n))r=G4_IO;
        free(b);if(r==G4_OK)*out=*tmp;}
    free(tmp);return r;
}
