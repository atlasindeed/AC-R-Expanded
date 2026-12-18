/* No original assets or network access required. Checks stay enabled in Release. */
#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>
#include "pref_path.h"
#include "net_relay.h"
#include "update.h"
#include <stdio.h>
#include <string.h>
static int failures;
#define CHECK(x) do { if (!(x)) { fprintf(stderr, "FAIL %d: %s\n", __LINE__, #x); ++failures; } } while (0)
int main(int argc, char **argv) {
    if (argc != 3) return 2;
    SDL_Environment *env = SDL_GetEnvironment();
    SDL_UnsetEnvironmentVariable(env, "ACR_PREF_DIR");
    char *pref = acr_pref_path();
    char *save = acr_save_path();
    CHECK(pref && strstr(pref, "Armored-CoreR-Expanded"));
    CHECK(pref && save && strcmp(pref, save) == 0);
    SDL_free(pref); SDL_free(save);
    CHECK(SDL_SetEnvironmentVariable(env, "ACR_PREF_DIR", argv[1], true));
    pref = acr_pref_path(); save = acr_save_path();
    CHECK(pref && strncmp(pref, argv[1], strlen(argv[1])) == 0);
    CHECK(pref && save && strcmp(pref, save) == 0);
    SDL_free(pref); SDL_free(save);
    if (strcmp(argv[2], "legacy") == 0)
        CHECK(SDL_SetEnvironmentVariable(env, "ACR_RELAY", "https://acr-relay.surreal64.workers.dev/", true));
    else if (strcmp(argv[2], "private") == 0)
        CHECK(SDL_SetEnvironmentVariable(env, "ACR_RELAY", "https://expanded.invalid/", true));
    else SDL_UnsetEnvironmentVariable(env, "ACR_RELAY");
    if (strcmp(argv[2], "private") == 0) CHECK(strcmp(relay_url(), "https://expanded.invalid") == 0);
    else {
        CHECK(relay_url()[0] == 0);
        CHECK(relay_start("GET", "/v1/lobbies", NULL, NULL) == NULL);
    }
    CHECK(!update_supported());
    update_ui ui; update_open(&ui); CHECK(update_input(&ui, GA_OK) == 1);
    CHECK(update_selftest(NULL) == 0);
    return failures ? 1 : 0;
}
