#ifndef ACR_GEN1_FILM_H
#define ACR_GEN1_FILM_H
#include "acr_gen1_battle.h"

/* Generation I film effects. Game axes, Y down. A flight holds its
 * integer displacement so repeated draws never advance a simulation. */
int acr_gen1_film_velocity(const int16_t from[3], const int16_t to[3], unsigned speed, int16_t step[3]);
int acr_gen1_meteor_contact(const acr_gen1_battle *b, int32_t center[3]);

/* Return the current placement and shot, or NULL when not playing.
 * The shot never changes the AC's live animation or AI state. */
const acr_gen1_actor_shot *acr_gen1_film_actor(const acr_gen1_battle *b, const acr_gen1_unit **unit);
/* Sample the held actor in game axes, without stepping combat. */
int acr_gen1_film_actor_position(const acr_gen1_battle *b, float fraction, float pos[3]);
int acr_gen1_film_holds_combat(const acr_gen1_battle *b);

/* A pose is in game axes. Local Z follows forward. RGB 128 is unity
 * for a textured PS1 primitive. No pointer is retained between frames. */
enum { ACR_GEN1_FILM_MODELS = 65 };
typedef struct acr_gen1_film_model {
    float pos[3], forward[3], scale[3], roll;
    uint8_t slot, rgb[3], opacity;
} acr_gen1_film_model;

/* Interpolate the integer key samples for a rendered frame. */
float acr_gen1_film_key(int16_t from, int16_t to, float elapsed, unsigned duration);
uint8_t acr_gen1_meteor_flash(unsigned elapsed, int clearing);
float acr_gen1_film_fraction(const acr_gen1_battle *b, float alpha);
int acr_gen1_film_models(const acr_gen1_battle *b, float fraction, acr_gen1_film_model *out, int capacity);

#endif
