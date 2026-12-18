#ifndef ACR_CAREER_UI_H
#define ACR_CAREER_UI_H
#include "garage.h"
#include "acr_gen1_career.h"
/* Native terminal projection and host adapter. No legacy save ownership. */
void career_ui_init(const uint8_t starter[ACR_GEN1_SLOT_COUNT], const uint8_t colours[4][3], char names[ACR_GEN1_CAT_COUNT][ACR_GEN1_PART_MAX][24]);
void career_ui_open(const char *import_dir, const acr_gen1_catalog *, const acr_gen1_mission_list *);
/* 0 stay, 1 leave, 2 prepare native sortie. */
int career_ui_input(garage_action);
void career_ui_draw(float width);
const g4_contract *career_ui_selected(void);
int career_ui_consort_template(void);
int career_ui_has_consort(void);
const acr_gen1_hangar *career_ui_build(void);
int career_ui_bind(struct acr_gen1_weapon *,int count);
int career_ui_begin(void);
void career_ui_unavailable(const char *reason);
void career_ui_finish(const struct acr_gen1_battle *, int time_up, int aborted, uint32_t addition);
#endif
