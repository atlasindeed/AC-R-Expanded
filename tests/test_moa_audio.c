/* Synthetic XA sectors only: one-shot playback and cue handling, no disc. */
#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>
#include "music.h"
#include <stdio.h>
#include <string.h>

static int failures;
#define CHECK(x) do { if (!(x)) { fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #x); ++failures; } } while (0)
static void sector(FILE *f, unsigned channel, unsigned coding, int end) {
    unsigned char b[2352] = {0};
    b[17] = b[21] = (unsigned char)channel;
    b[18] = b[22] = (unsigned char)(4 | (end ? 128 : 0));
    b[19] = b[23] = (unsigned char)coding;
    for (int g = 0; g < 18; ++g) {
        memset(b + 24 + g * 128, 0, 16);
        memset(b + 40 + g * 128, 0x11, 112);
    }
    CHECK(fwrite(b, 1, sizeof b, f) == sizeof b);
}
int main(int argc, char **argv) {
    if (argc != 2) return 2;
    const char *dir = argv[1];
    char p[1200];
    const char *sub[] = {"", "/disc", "/disc/GG", "/disc/GG/BGM", "/missions"};
    for (unsigned i = 0; i < sizeof sub / sizeof sub[0]; ++i) {
        snprintf(p, sizeof p, "%s%s", dir, sub[i]);
        CHECK(SDL_CreateDirectory(p));
    }
    snprintf(p, sizeof p, "%s/disc/GG/BGM/TALK00.XA.raw2352", dir);
    FILE *f = fopen(p, "wb");
    if (!f) return 2;
    sector(f, 0, 0, 0);     /* clip 64: two 37.8 kHz mono sectors */
    sector(f, 1, 4, 1);     /* clip 65: one 18.9 kHz mono sector */
    sector(f, 0, 0, 1);
    sector(f, 2, 0, 0);     /* clip 66: missing EOF, must not play */
    sector(f, 0, 0, 1);     /* beyond clip 64's EOF, must not decode */
    sector(f, 3, 0x10, 1);  /* unsupported 8-bit coding */
    fclose(f);
    snprintf(p, sizeof p, "%s/disc/GG/BGM/BGM01.XA.raw2352", dir);
    f = fopen(p, "wb"); if (!f) return 2;
    sector(f, 0, 1, 1); fclose(f);
    snprintf(p, sizeof p, "%s/missions/radio-audio-moa.txt", dir);
    f = fopen(p, "wb"); if (!f) return 2;
    fputs("0 64 16\n1 -1 255\n", f); fclose(f);
    SDL_SetHint(SDL_HINT_AUDIO_DRIVER, "dummy");
    CHECK(music_open(dir));
    CHECK(music_voice_play(64) == 8064);
    CHECK(music_voice_play(65) == 4032);
    CHECK(music_voice_play(66) == 0);
    CHECK(music_voice_play(67) == 0);
    CHECK(music_voice_play(79) == 0);
    CHECK(music_voice_play(63) == 0);
    CHECK(music_voice_play(368) == 0);
    music_radio_line(0);
    CHECK(music_playing() == 16);
    CHECK(!music_play(24));  /* channel 8 is not a MoA BGM channel */
    CHECK(music_playing() == 16);
    music_radio_line(1);
    CHECK(music_playing() == -1);
    music_close();
    CHECK(music_playing() == -1);
    SDL_Quit();
    return failures ? 1 : 0;
}
