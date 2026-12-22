#pragma once
#include <SDL3/SDL.h>

/* Stage beside the destination so a failed write cannot truncate a slot.
 * This does not guarantee durability across a power loss. */
static inline int save_replace(const char *path, const char *text, size_t bytes) {
    char temp[1280];
    SDL_PathInfo info;
    int n = SDL_snprintf(temp, sizeof temp, "%s.tmp-%llu", path,
                         (unsigned long long)SDL_GetPerformanceCounter());
    if (n < 0 || (size_t)n >= sizeof temp || SDL_GetPathInfo(temp, &info)) return 0;
    /* SDL_SaveFile in SDL 3.2.30 discards the close result. A buffered
     * write can fail only when the stream closes (e.g. quota exceeded). */
    SDL_IOStream *stream = SDL_IOFromFile(temp, "wb");
    if (!stream) return 0;
    const int written = SDL_SaveFile_IO(stream, text, bytes, false);
    const int closed = SDL_CloseIO(stream);
    if (written && closed && SDL_GetPathInfo(temp, &info) && info.size == bytes &&
        SDL_RenamePath(temp, path)) return 1;
    SDL_RemovePath(temp);
    return 0;
}
