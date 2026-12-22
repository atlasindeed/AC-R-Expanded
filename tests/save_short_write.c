/* Linux only. Limit this test process to a file smaller than the write,
 * so even a successful buffered write cannot be committed in full. */
#include "save_replace.h"
#include <signal.h>
#include <stdio.h>
#include <sys/resource.h>

int main(void) {
    char path[96];
    SDL_PathInfo info;
    SDL_snprintf(path, sizeof path, "short-%llu.slot", (unsigned long long)SDL_GetPerformanceCounter());
    if (SDL_GetPathInfo(path, &info)) return 2;
    const struct rlimit limit = {1024, 1024};
    static const char payload[2048];
    if (signal(SIGXFSZ, SIG_IGN) == SIG_ERR || setrlimit(RLIMIT_FSIZE, &limit)) return 2;
    if (!save_replace(path, "safe", 4)) return 2;
    int accepted = save_replace(path, payload, sizeof payload);
    size_t n = 0;
    char *data = SDL_LoadFile(path, &n);
    int intact = data && n == 4 && !SDL_memcmp(data, "safe", 4);
    printf("write accepted=%d, bytes=%zu, original intact=%d\n", accepted, n, intact);
    SDL_free(data);
    return !SDL_RemovePath(path) || accepted || !intact;
}
