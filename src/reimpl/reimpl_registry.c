/*
 * reimpl_registry.c - registers all Phase 2 replacement modules with ab_verify.
 */
#include "host/ab_verify.h"

void reimpl_register_math_rng_grid(void);
void reimpl_register_math_grid_b2a(void);
void reimpl_register_math_grid_b2b(void);
void reimpl_register_doors(void);
void reimpl_register_flames_fx(void);
void reimpl_register_objects(void);
void reimpl_register_objectives(void);
void reimpl_register_terminator(void);
void reimpl_register_orders_ai(void);
void reimpl_register_training_script(void);
void reimpl_register_mission(void);
void reimpl_register_stealer_ai_a(void);
void reimpl_register_stealer_ai_b(void);
void reimpl_register_combat_weapons(void);
void reimpl_register_close_assault(void);
void reimpl_register_wall_init(void);
void reimpl_register_sprites_parts(void);
void reimpl_register_renderer_3d(void);
void reimpl_register_raster_asm(void);
void reimpl_register_font_text(void);
void reimpl_register_tactical_ui_a(void);
void reimpl_register_tactical_ui_b(void);
void reimpl_register_scanner_a(void);
void reimpl_register_scanner_b(void);
void reimpl_register_hal_audio_sfx(void);
void reimpl_register_voice_speech(void);
void reimpl_register_fastfile(void);
void reimpl_register_tgv_video(void);
void reimpl_register_frontend_a(void);
void reimpl_register_frontend_b(void);
void reimpl_register_hal_system_crt(void);
void reimpl_register_hal_ddraw_input(void);
void reimpl_register_hal_audio_media(void);
void reimpl_register_hal_netplay_entry(void);
void reimpl_register_netplay_dplay(void);

void reimpl_register_all(void) {
    reimpl_register_math_rng_grid();
    reimpl_register_math_grid_b2a();
    reimpl_register_math_grid_b2b();
    reimpl_register_doors();
    reimpl_register_flames_fx();
    reimpl_register_objects();
    reimpl_register_objectives();
    reimpl_register_terminator();
    reimpl_register_orders_ai();
    reimpl_register_training_script();
    reimpl_register_mission();
    reimpl_register_stealer_ai_a();
    reimpl_register_stealer_ai_b();
    reimpl_register_combat_weapons();
    reimpl_register_close_assault();
    reimpl_register_wall_init();
    reimpl_register_sprites_parts();
    reimpl_register_renderer_3d();
    reimpl_register_raster_asm();
    reimpl_register_font_text();
    reimpl_register_tactical_ui_a();
    reimpl_register_tactical_ui_b();
    reimpl_register_scanner_a();
    reimpl_register_scanner_b();
    reimpl_register_hal_audio_sfx();
    reimpl_register_voice_speech();
    reimpl_register_fastfile();
    reimpl_register_tgv_video();
    reimpl_register_frontend_a();
    reimpl_register_frontend_b();
    reimpl_register_hal_system_crt();
    reimpl_register_hal_ddraw_input();
    reimpl_register_hal_audio_media();
    reimpl_register_hal_netplay_entry();
    reimpl_register_netplay_dplay();
}
