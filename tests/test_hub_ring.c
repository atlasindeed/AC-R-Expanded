#include "hub_ring.h"
#include <stdio.h>
static int failures;
#define EXPECT(c) do { if (!(c)) { fprintf(stderr,"FAIL line %d: %s\n",__LINE__,#c); ++failures; } } while (0)
int main(void) {
    float pos = X_MAIL;
    int col = acr_hub_step(X_MAIL, 1, X_COLS, &pos);
    EXPECT(col == X_SYSTEM && pos == -1);
    pos = 0;
    col = acr_hub_step(X_SYSTEM, -1, X_COLS, &pos);
    EXPECT(col == X_MAIL && pos == X_COLS);
    pos = X_MAIL + 0.5f;
    col = acr_hub_step(X_MAIL, 1, X_COLS, &pos);
    EXPECT(col == X_SYSTEM && pos == -0.5f);
    pos = X_GARAGE;
    col = acr_hub_step(X_GARAGE, 1, X_COLS, &pos);
    EXPECT(col == X_SHOP);
    col = acr_hub_step(col, 1, X_COLS, &pos);
    EXPECT(col == X_MISSION);
    col = acr_hub_step(col, 1, X_COLS, &pos);
    EXPECT(col == X_MAIL);
    for (int i = -80; i < 80; ++i) {
        int n = acr_hub_index(i, X_COLS);
        EXPECT(n >= 0 && n < X_COLS && (i-n)%X_COLS == 0);
    }
    return failures ? 1 : 0;
}
