/*
 * ed_ui.h - Hand-rolled pure-C11 OpenGL 3.3 Blood Angels Gothic UI for hulk_editor_x64.exe.
 */
#ifndef SH_ED_UI_H
#define SH_ED_UI_H

#include "editor/ed_state.h"

/* Render all chrome (toolbar, left dock, right inspector, status bar, modals)
 * and process immediate-mode UI clicks for the current frame. */
void ed_ui_render_and_update(EdApp *app);

#endif /* SH_ED_UI_H */
