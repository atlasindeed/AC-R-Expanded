#ifndef ACR_CONTROL_PROFILE_H
#define ACR_CONTROL_PROFILE_H
/* Stable preference values: old controls.toml files use 0 and 1. */
typedef enum acr_control_profile {
    ACR_CONTROL_CLASSIC = 0, ACR_CONTROL_DUAL = 1, ACR_CONTROL_MODERN = 2
} acr_control_profile;
static inline acr_control_profile acr_control_profile_parse(int value) {
    return value >= ACR_CONTROL_CLASSIC && value <= ACR_CONTROL_MODERN
        ? (acr_control_profile)value : ACR_CONTROL_DUAL;
}
static inline acr_control_profile acr_control_profile_next(int value) {
    return (acr_control_profile)((acr_control_profile_parse(value) + 1) % 3);
}
/* Until the new controller is network-certified, use the existing dual
 * layout on the wire. AI never uses the human camera controller. */
static inline acr_control_profile acr_control_profile_effective(int value, int network, int ai) {
    const acr_control_profile p = acr_control_profile_parse(value);
    return p == ACR_CONTROL_MODERN && (network || ai) ? ACR_CONTROL_DUAL : p;
}
#endif
