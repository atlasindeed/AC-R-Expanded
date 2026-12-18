/* Minimal POSIX file adapter for compiling the existing demo_data loader
 * in the headless benchmark. Not an SDL replacement for the game. */
#ifndef ACR_HEADLESS_DATA_IO_H
#define ACR_HEADLESS_DATA_IO_H
#include <ctype.h>
#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#define SDL_atoi atoi
#define SDL_strtol strtol
#define SDL_strncasecmp strncasecmp
#define SDL_zero(x) memset(&(x),0,sizeof(x))
#include <sys/stat.h>
#define SDLCALL
#define SDL_snprintf snprintf
#define SDL_strcmp strcmp
#define SDL_strncmp strncmp
#define SDL_strstr strstr
#define SDL_strchr strchr
#define SDL_strlen strlen
#define SDL_memcmp memcmp
#define SDL_memcpy memcpy
#define SDL_malloc malloc
#define SDL_free free
#define SDL_isalnum isalnum
#define SDL_max(a,b) ((a)>(b)?(a):(b))
#define SDL_clamp(a,l,h) ((a)<(l)?(l):((a)>(h)?(h):(a)))
#define SDL_Log(...) do { fprintf(stderr,__VA_ARGS__); fputc('\n',stderr); } while (0)
static inline size_t SDL_strlcpy(char *d,const char *s,size_t n) {
    size_t l=strlen(s); if(n){size_t k=l<n-1?l:n-1; memcpy(d,s,k); d[k]=0;} return l;
}
static inline void *SDL_LoadFile(const char *path,size_t *size) {
    FILE *f=fopen(path,"rb"); if(!f)return NULL;
    if(fseek(f,0,SEEK_END)){fclose(f);return NULL;}
    long n=ftell(f); if(n<0||fseek(f,0,SEEK_SET)){fclose(f);return NULL;}
    char *d=malloc((size_t)n+1); if(!d){fclose(f);return NULL;}
    if(fread(d,1,(size_t)n,f)!=(size_t)n){free(d);fclose(f);return NULL;}
    fclose(f); d[n]=0;if(size)*size=(size_t)n;return d;
}
typedef enum { SDL_ENUM_CONTINUE, SDL_ENUM_SUCCESS, SDL_ENUM_FAILURE } SDL_EnumerationResult;
typedef struct { int type; } SDL_PathInfo;
#define SDL_PATHTYPE_DIRECTORY 1
static inline int SDL_GetPathInfo(const char *p,SDL_PathInfo *i){
    struct stat st;if(stat(p,&st))return 0;i->type=S_ISDIR(st.st_mode)?SDL_PATHTYPE_DIRECTORY:0;return 1;
}
static inline int SDL_EnumerateDirectory(const char *p,SDL_EnumerationResult (*cb)(void *,const char *,const char *),void *u){
    DIR *d=opendir(p);if(!d)return 0;struct dirent *e;int ok=1;
    while((e=readdir(d))){if(!strcmp(e->d_name,".")||!strcmp(e->d_name,".."))continue;
        SDL_EnumerationResult r=cb(u,p,e->d_name);if(r!=SDL_ENUM_CONTINUE){ok=r==SDL_ENUM_SUCCESS;break;}}
    closedir(d);return ok;
}
#endif
