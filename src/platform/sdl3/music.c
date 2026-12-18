/* Music (2026-11-30): the disc's own songs, played from the import.
 *
 * Master of Arena's music is XA audio, GG/BGM/BGM00-03.XA, eight stereo songs
 * interleaved per file; song id = file x 16 + channel (ACG1PLUS
 * docs/research/sound-map.md section 6/7). The import keeps those files' raw
 * 2,352-byte sectors (<import>/disc/GG/BGM/BGMnn.XA.raw2352), so nothing new
 * is read from the disc: each song is decoded from there as it plays, on the
 * audio thread, and loops at its end-of-file sector.
 *
 * The menu (garage) song is not XA: it is a SEQ on the sound chip
 * (MENU_VAB.T 2-4), played by menu_song.c from the import (2026-11-30). */
#include "music.h"
#include "menu_song.h"

#include <SDL3/SDL.h>
#include <string.h>
#include <stdio.h>

#define SECTOR 2352
#define GROUPS 18

static SDL_AudioStream *g_stream, *g_voice;
static float g_voice_volume = 0.7f;
static int g_voice_cue[250], g_music_cue[250];
static int g_cues_loaded;

static SDL_IOStream *g_file;     /* the song's .raw2352, read by the audio thread */
static int g_channel = -1;       /* -1: silent */
static int g_song = -1;
static Sint64 g_sectors;
static Sint64 g_pos;             /* next sector */
static int g_stereo = 1, g_rate = 37800;
static int g_old[2], g_older[2]; /* decoder history, per side */
static float g_volume = 0.7f;
static char g_dir[1100];
static int g_menu;               /* the menu song is playing (menu_song.c) */
static int g_menu_loaded;
static Uint64 g_fade_at, g_fade_ms;   /* a fade-out in progress (music_fade_out) */        /* -1 tried and not in the import */

static const int k_k0[4] = { 0, 60, 115, 98 };
static const int k_k1[4] = { 0, 0, -52, -55 };

/* One 4-bit sound unit (28 samples) into out[step * j]. */
static void unit(const Uint8 *group, int u, int side, Sint16 *out, int step, int old[2], int older[2]) {
    const int head = group[4 + u];
    const int shift = head & 15, filter = (head >> 4) & 3;
    for (int j = 0; j < 28; ++j) {
        const Uint8 b = group[16 + j * 4 + (u >> 1)];
        int t = (Sint16)((u & 1 ? b >> 4 : b & 15) << 12) >> (shift > 12 ? 12 : shift);
        int s = t + ((old[side] * k_k0[filter] + older[side] * k_k1[filter] + 32) >> 6);
        s = SDL_clamp(s, -32768, 32767);
        older[side] = old[side];
        old[side] = s;
        out[j * step] = (Sint16)s;
    }
}

/* Shared 4-bit XA decoder; independent predictor history per stream. */
static int decode_sector(const Uint8 *s, Sint16 *pcm, int *stereo, int *rate, int old[2], int older[2]) {
    const Uint8 coding = s[19];
    if ((coding >> 4) & 3) return 0;
    *stereo = coding & 1;
    *rate = ((coding >> 2) & 3) ? 18900 : 37800;
    int frames = 0;
    for (int g = 0; g < GROUPS; ++g) {
        const Uint8 *group = s + 24 + g * 128;
        if (*stereo) {
            for (int u = 0; u < 8; u += 2) {
                unit(group, u, 0, pcm + frames * 2, 2, old, older);
                unit(group, u + 1, 1, pcm + frames * 2 + 1, 2, old, older);
                frames += 28;
            }
        } else {
            for (int u = 0; u < 8; ++u) {
                unit(group, u, 0, pcm + frames, 1, old, older);
                frames += 28;
            }
        }
    }
    return frames;
}

/* The next sector of the song's channel, decoded; 0 frames at its end. */
static int next_sector(Sint16 *pcm) {
    Uint8 s[SECTOR];
    while (g_pos < g_sectors) {
        SDL_SeekIO(g_file, g_pos * SECTOR, SDL_IO_SEEK_SET);
        ++g_pos;
        if (SDL_ReadIO(g_file, s, SECTOR) != SECTOR) return -1;
        const Uint8 channel = s[17], submode = s[18];
        if (channel != g_channel || !(submode & 0x04)) continue;   /* another song, or not audio */
        int frames = decode_sector(s, pcm, &g_stereo, &g_rate, g_old, g_older);
        if (!frames) continue;
        if (submode & 0x80) g_pos = g_sectors;   /* end of the song */
        return frames;
    }
    return -1;
}

static void SDLCALL feed(void *user, SDL_AudioStream *stream, int additional, int total) {
    (void)user; (void)total;
    static Sint16 pcm[GROUPS * 8 * 28 * 2];
    if (g_menu) {
        const SDL_AudioSpec spec = { SDL_AUDIO_S16, 2, MENU_SONG_RATE };
        SDL_SetAudioStreamFormat(stream, &spec, NULL);
        while (additional > 0) {
            const int frames = 1024;
            menu_song_render(pcm, frames);
            SDL_PutAudioStreamData(stream, pcm, frames * 4);
            additional -= frames * 4;
        }
        return;
    }
    while (additional > 0 && g_file && g_channel >= 0) {
        int frames = next_sector(pcm);
        if (frames < 0) {   /* the end: round again */
            g_pos = 0;
            g_old[0] = g_old[1] = g_older[0] = g_older[1] = 0;
            if ((frames = next_sector(pcm)) < 0) { g_channel = -1; break; }
        }
        const SDL_AudioSpec spec = { SDL_AUDIO_S16, g_stereo ? 2 : 1, g_rate };
        SDL_SetAudioStreamFormat(stream, &spec, NULL);
        const int bytes = frames * (g_stereo ? 4 : 2);
        SDL_PutAudioStreamData(stream, pcm, bytes);
        additional -= bytes;
    }
}

int music_open(const char *import_dir) {
    if (SDL_strcmp(g_dir, import_dir ? import_dir : "")) { g_menu_loaded = 0; g_cues_loaded = 0; }   /* another import: read the song again */
    SDL_strlcpy(g_dir, import_dir ? import_dir : "", sizeof g_dir);
    if (g_stream) return 1;
    if (!SDL_WasInit(SDL_INIT_AUDIO) && !SDL_InitSubSystem(SDL_INIT_AUDIO)) return 0;
    const SDL_AudioSpec spec = { SDL_AUDIO_S16, 2, 37800 };
    g_stream = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec, feed, NULL);
    if (!g_stream) { SDL_Log("music: no output: %s", SDL_GetError()); return 0; }
    SDL_SetAudioStreamGain(g_stream, g_volume);
    SDL_ResumeAudioStreamDevice(g_stream);
    return 1;
}

void music_close(void) {
    if (g_stream) { SDL_DestroyAudioStream(g_stream); g_stream = NULL; }
    if (g_file) { SDL_CloseIO(g_file); g_file = NULL; }
    g_menu = 0;
    g_song = g_channel = -1;
    g_fade_at = 0;
    if (g_voice) { SDL_DestroyAudioStream(g_voice); g_voice = NULL; }
    g_cues_loaded = 0;
    menu_song_free();
    g_menu_loaded = 0;
}

void music_set_volume(float v) {
    g_volume = SDL_clamp(v, 0.0f, 1.0f);
    if (g_stream && !g_fade_at) SDL_SetAudioStreamGain(g_stream, g_volume);
}

int music_play(int song) {
    if (!g_stream || song < 0 || song > 63 || song % 16 >= 8) return 0;
    if (song == music_playing()) return 1;
    char path[1200];
    SDL_snprintf(path, sizeof path, "%s/disc/GG/BGM/BGM%02d.XA.raw2352", g_dir, song / 16);
    SDL_IOStream *f = SDL_IOFromFile(path, "rb");
    if (!f) { SDL_Log("music: no %s (import without the music)", path); return 0; }
    if (g_fade_at) { g_fade_at = 0; SDL_SetAudioStreamGain(g_stream, g_volume); }
    SDL_LockAudioStream(g_stream);
    if (g_file) SDL_CloseIO(g_file);
    g_file = f;
    g_menu = 0;
    g_sectors = SDL_GetIOSize(f) / SECTOR;
    g_pos = 0;
    g_channel = song % 16;
    g_song = song;
    g_old[0] = g_old[1] = g_older[0] = g_older[1] = 0;
    SDL_ClearAudioStream(g_stream);
    SDL_UnlockAudioStream(g_stream);
    SDL_Log("music: XA song %d", song);
    return 1;
}

void music_stop(void) {
    if (!g_stream) return;
    SDL_LockAudioStream(g_stream);
    g_channel = -1;
    g_song = -1;
    g_menu = 0;
    if (g_file) { SDL_CloseIO(g_file); g_file = NULL; }
    SDL_ClearAudioStream(g_stream);
    SDL_UnlockAudioStream(g_stream);
}

void music_fade_out(int ms) {
    if (!g_stream || g_fade_at || music_playing() < 0) return;
    g_fade_at = SDL_GetTicks();
    g_fade_ms = ms > 0 ? (Uint64)ms : 1;
}

void music_tick(void) {
    if (!g_stream || !g_fade_at) return;
    const Uint64 t = SDL_GetTicks() - g_fade_at;
    if (t >= g_fade_ms || music_playing() < 0) {   /* faded (or stopped meanwhile): silent, gain back */
        music_stop();
        g_fade_at = 0;
        SDL_SetAudioStreamGain(g_stream, g_volume);
        return;
    }
    SDL_SetAudioStreamGain(g_stream, g_volume * (1.0f - (float)t / (float)g_fade_ms));
}

int music_playing(void) {
    if (!g_stream) return -1;
    SDL_LockAudioStream(g_stream);
    const int song = g_menu ? MUSIC_MENU : g_channel >= 0 ? g_song : -1;
    SDL_UnlockAudioStream(g_stream);
    return song;
}

int music_play_menu(void) {
    if (!g_stream) return 0;
    if (g_menu) return 1;
    if (!g_menu_loaded) {
        g_menu_loaded = menu_song_load(g_dir) ? 1 : -1;
        if (g_menu_loaded < 0) SDL_Log("music: no menu song in %s/unpacked/GG/MS/MENU_VAB (re-import?)", g_dir);
    }
    if (g_menu_loaded < 0) return 0;
    if (g_fade_at) { g_fade_at = 0; SDL_SetAudioStreamGain(g_stream, g_volume); }
    SDL_LockAudioStream(g_stream);
    if (g_file) { SDL_CloseIO(g_file); g_file = NULL; }
    g_channel = -1;
    g_song = -1;
    menu_song_restart();
    g_menu = 1;
    SDL_ClearAudioStream(g_stream);
    SDL_UnlockAudioStream(g_stream);
    return 1;
}

int music_fight_song(Uint32 seed) {
    /* The ten the disc picks from for VS and the Arena (VS START 0x800B348C). */
    static const int k_fight[10] = { 16, 17, 19, 20, 23, 32, 33, 38, 50, 54 };
    return k_fight[seed % 10];
}

/* Voices are one-shot XA clips, not BGM. Decode only the selected channel,
 * respecting each clip's coding rate and EOF. A separate SDL stream allows
 * original music and speech to overlap; no state enters the simulation. */
void music_voice_stop(void) {
    if (g_voice) SDL_ClearAudioStream(g_voice);
}
void music_voice_volume(float v) {
    g_voice_volume = SDL_clamp(v, 0.0f, 1.0f);
    if (g_voice) SDL_SetAudioStreamGain(g_voice, g_voice_volume);
}
int music_voice_play(int id) {
    music_voice_stop();
    if (!g_stream || id < 64 || id >= 368) return 0;
    char path[1200];
    if (id < 176) SDL_snprintf(path, sizeof path, "%s/disc/GG/BGM/TALK%02d.XA.raw2352", g_dir, (id - 64) / 16);
    else SDL_snprintf(path, sizeof path, "%s/disc/GG/BGM/CPU%d%d.XA.raw2352", g_dir, (id - 176) / 64, ((id - 176) / 16) % 4);
    SDL_IOStream *f = SDL_IOFromFile(path, "rb");
    if (!f) return 0;
    Uint8 sector[SECTOR];
    Sint16 pcm[GROUPS * 8 * 28];
    int old[2] = {0}, older[2] = {0}, frames = 0, first_rate = 0, first_stereo = 0, good = 1, ended = 0;
    /* Paused while filling so playback starts only once the full clip is queued. */
    if (g_voice) SDL_PauseAudioStreamDevice(g_voice);
    while (SDL_ReadIO(f, sector, SECTOR) == SECTOR) {
        if (sector[17] != (id & 15) || !(sector[18] & 4)) continue;
        int stereo, rate;
        int n = decode_sector(sector, pcm, &stereo, &rate, old, older);
        if (!n) { good = 0; break; }
        if (!frames) {
            first_rate = rate; first_stereo = stereo;
            const SDL_AudioSpec spec = { SDL_AUDIO_S16, stereo ? 2 : 1, rate };
            if (!g_voice) {
                g_voice = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec, NULL, NULL);
                if (!g_voice) { good = 0; break; }
            } else if (!SDL_SetAudioStreamFormat(g_voice, &spec, NULL)) { good = 0; break; }
            SDL_SetAudioStreamGain(g_voice, g_voice_volume);
        } else if (rate != first_rate || stereo != first_stereo) { good = 0; break; }
        if (!SDL_PutAudioStreamData(g_voice, pcm, n * (stereo ? 4 : 2))) { good = 0; break; }
        frames += n;
        if (sector[18] & 128) { ended = 1; break; }
    }
    SDL_CloseIO(f);
    if (!good || !frames || !ended) { music_voice_stop(); return 0; }
    SDL_FlushAudioStream(g_voice);
    SDL_ResumeAudioStreamDevice(g_voice);
    SDL_Log("radio audio: XA %d, %d frames at %d Hz", id, frames, first_rate);
    return frames;
}
static void load_cues(void) {
    if (g_cues_loaded) return;
    g_cues_loaded = 1;
    for (int i = 0; i < 250; ++i) g_voice_cue[i] = g_music_cue[i] = -1;
    char path[1200];
    SDL_snprintf(path, sizeof path, "%s/missions/radio-audio-moa.txt", g_dir);
    FILE *f = fopen(path, "r");
    if (!f) return;
    char line[128];
    while (fgets(line, sizeof line, f)) {
        int i, voice, music;
        if (sscanf(line, "%d %d %d", &i, &voice, &music) == 3 && i >= 0 && i < 250) {
            g_voice_cue[i] = voice;
            g_music_cue[i] = music;
        }
    }
    fclose(f);
}
void music_radio_line(int line) {
    music_voice_stop();
    if (line < 0 || line >= 250) return;
    load_cues();
    if (g_music_cue[line] == 255) music_stop();
    else if (g_music_cue[line] >= 0) music_play(g_music_cue[line]);
    if (g_voice_cue[line] >= 64) music_voice_play(g_voice_cue[line]);
}
