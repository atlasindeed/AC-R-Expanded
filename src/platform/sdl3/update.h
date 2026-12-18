/* Expanded desktop builds deliberately disable the upstream updater. */
#ifndef UPDATE_H
#define UPDATE_H

#include "garage.h"

/* Keep in step with Updater.java. */
enum {
    UPDATE_IDLE, UPDATE_CHECKING, UPDATE_UP_TO_DATE, UPDATE_AVAILABLE, UPDATE_DOWNLOADING,
    UPDATE_CONFIRM, UPDATE_FAILED, UPDATE_NEEDS_PERMISSION, UPDATE_NEWER_HERE
};

/* 0 until an independent Expanded update service exists. */
int  update_supported(void);

typedef struct update_ui {
    int cur;
} update_ui;

/* Inert compatibility interface. */
void update_open(update_ui *ui);
/* Returns 1 when the page is left. */
int  update_input(update_ui *ui, garage_action a);
void update_draw(update_ui *ui, float hud_w);
/* `--update-selftest [report.txt]`: writes the disabled status without network access. */
int  update_selftest(const char *report);
/* This build's number, 0 if unknown (MAIL's update mail). */
int  update_build_number(void);

#endif
