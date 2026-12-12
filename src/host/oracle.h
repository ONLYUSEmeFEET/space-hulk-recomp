/*
 * oracle.h - deterministic virtual clock, virtual WinMM timer queue, mission direct-jump,
 * and .shrec per-frame input + state/framebuffer hash recorder and verifier.
 */
#ifndef ORACLE_H
#define ORACLE_H

#include <windows.h>
#include <stdint.h>

#define SHREC_MAGIC   0x43455248u /* 'HREC' */
#define SHREC_VERSION 1u

typedef struct ShrecHeader {
    uint32_t magic;
    uint32_t version;
    uint8_t  mission_idx;
    uint8_t  player_term;
    uint8_t  pad[2];
    uint32_t rng_seed;
    uint32_t frame_count;
    char     mission_name[12];
    char     exe_sha256[65];
    uint8_t  reserved[3];
} ShrecHeader;

typedef struct ShrecFrame {
    uint32_t frame_num;   /* DAT_0047A994 at start of MissionFrameLoop */
    uint32_t in_b8;       /* DAT_004734B8 */
    uint32_t in_bc;       /* DAT_004734BC */
    uint32_t term_idx;    /* DAT_0047A98C */
    uint32_t term_in;     /* (&DAT_0049D410)[term_idx] */
    uint32_t mouse_x;     /* DAT_0045A8DC */
    uint32_t mouse_y;     /* DAT_0045A8E0 */
    uint32_t click_cc;    /* DAT_004734CC */
    uint32_t click_d0;    /* DAT_004734D0 */
    uint32_t click_f58;   /* DAT_004A4F58 */
    uint32_t vclock_ms;   /* virtual clock (ms) at end of frame */
    uint32_t pad;         /* explicit 8-byte alignment for hashes */
    uint64_t sim_hash;    /* FNV-1a 64-bit of mission sim state */
    uint64_t fb_hash;     /* FNV-1a 64-bit of 320x240 front buffer + palette */
} ShrecFrame;

/* Initialize oracle state (loads replay file if --replay is set). Call before pe_load. */
int  oracle_init(void);

/* Install guest hooks after pe_load maps HULKW95.EXE at 0x00400000. */
void oracle_install_hooks(void);

/* Virtual clock API used by kernel32/winmm shims in deterministic mode. */
uint64_t oracle_vclock_ms(void);
void     oracle_vclock_advance(uint32_t delta_ms);
void     oracle_get_local_time(SYSTEMTIME *st);
int      oracle_is_mission_active(void);

/* Deterministic WinMM timer virtualization (returns 0 if timer should pass through to real winmm). */
void oracle_register_sim_timer_cb(void *cb_proc);
UINT oracle_timer_set(UINT delay_ms, void *cb_proc, DWORD_PTR user, UINT fuEvent);
int  oracle_timer_kill(UINT timer_id);

/* Deterministic VoiceSpeech virtualization (prevents background audio thread from
 * racing on 0x0045B184 / *done_ptr and perturbing CRT rand() across CPU speeds). */
typedef struct OracleVoiceSnap {
    int      active;
    uint32_t done_ptr_va;
    uint32_t done_bit;
    uint64_t fire_ms;
} OracleVoiceSnap;

void oracle_register_voice_thread_proc(void *proc);
int  oracle_voice_virtualize_thread(void *proc);
int  oracle_voice_on_set_event(HANDLE h);
void oracle_voice_save(OracleVoiceSnap *out);
void oracle_voice_restore(const OracleVoiceSnap *in);

/* FNV-1a 64-bit helper shared with ddshim. */
uint64_t fnv1a_update(uint64_t h, const void *data, size_t len);
#define FNV1A_OFFSET 0xCBF29CE484222325ull

/* Entry points used by reimpl_MissionFrameLoop and reimpl_MainGame so oracle hooks stay active. */
void     oracle_sample_input(void);
void     oracle_play_intro_tgv(const char *name, char flag);
uint32_t oracle_hall_menu(void);
uint32_t oracle_start_mission(void);
uint32_t oracle_mission_frame_loop(void);

#endif
