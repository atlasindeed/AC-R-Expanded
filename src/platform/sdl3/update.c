/* Expanded has no update service. Never download or install upstream builds.
 * Retain the interface so the shared frontend can be reused when a dedicated
 * release service is established. No network or install code is linked. */
#include "update.h"
#include <SDL3/SDL.h>
#ifndef ACR_BUILD_NUMBER
#define ACR_BUILD_NUMBER 0
#endif
int update_supported(void) { return 0; }
void update_open(update_ui *ui) { ui->cur = 0; }
int update_input(update_ui *ui, garage_action a) { (void)ui; (void)a; return 1; }
void update_draw(update_ui *ui, float hud_w) { (void)ui; (void)hud_w; }
int update_selftest(const char *report) {
    const char *message = "Expanded updater: disabled (manual releases only)\n";
    SDL_Log("%s", message);
    return report && !SDL_SaveFile(report, message, SDL_strlen(message)) ? 1 : 0;
}
int update_build_number(void) { return ACR_BUILD_NUMBER; }
