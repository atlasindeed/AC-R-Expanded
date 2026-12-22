#include "acr_control_profile.h"
#include <stdio.h>
#define CHECK(x) do { if (!(x)) { fprintf(stderr, "failed: %s\n", #x); return 1; } } while (0)
int main(void) {
    CHECK(acr_control_profile_parse(0) == ACR_CONTROL_CLASSIC);
    CHECK(acr_control_profile_parse(1) == ACR_CONTROL_DUAL);
    CHECK(acr_control_profile_parse(2) == ACR_CONTROL_MODERN);
    CHECK(acr_control_profile_parse(-1) == ACR_CONTROL_DUAL);
    CHECK(acr_control_profile_parse(99) == ACR_CONTROL_DUAL);
    CHECK(acr_control_profile_next(0) == 1);
    CHECK(acr_control_profile_next(1) == 2);
    CHECK(acr_control_profile_next(2) == 0);
    for (int p = 0; p < 3; ++p) for (int net = 0; net < 2; ++net) for (int ai = 0; ai < 2; ++ai)
        CHECK(acr_control_profile_effective(p, net, ai) == (acr_control_profile)(p == 2 && (net || ai) ? 1 : p));
    return 0;
}
