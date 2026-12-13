/*
 * enh_interp.c - Phase 4 M2: 60/120+ FPS Camera & Tactical Cursor Interpolation.
 */
#include "enh/enh_interp.h"
#include "enh/enh_config.h"
#include "enh/enh_scene.h"
#include "enh/gl_present.h"
#include "host/ddshim.h"
#include "host/hostlog.h"
#include "host/shims.h"

#include <windows.h>
#include <math.h>
#include <string.h>

#define G_U8(va)  (*(volatile uint8_t  *)(uintptr_t)(va))
#define G_I32(va) (*(volatile int32_t  *)(uintptr_t)(va))
#define G_U32(va) (*(volatile uint32_t *)(uintptr_t)(va))

#define TWO_PI_F 6.28318530717958647692f

typedef struct EnhCamPose {
    int     valid;
    int     tidx;
    int32_t pos_x;      /* 16.16 tile units (cam[1]) */
    int32_t pos_y;      /* 16.16 tile units (cam[2]) */
    int32_t bob_y;      /* 16.16 camera units (cam[0x2C] << 8) */
    uint8_t yaw;        /* 0..255 = 0..2pi (cam[0] & 0xFF) */
    uint8_t pitch_byte; /* 0..255 signed-mod-256 pitch angle */
} EnhCamPose;

static EnhCamPose s_scene_cam;
static float      s_alpha;
static float      s_scene_rot[9] = { 1,0,0, 0,1,0, 0,0,1 };
static float      s_mat[16] = {
    1.0f, 0.0f, 0.0f, 0.0f,
    0.0f, 1.0f, 0.0f, 0.0f,
    0.0f, 0.0f, 1.0f, 0.0f,
    0.0f, 0.0f, 0.0f, 1.0f
};

static LARGE_INTEGER s_qpc_freq;
static int           s_qpc_init;
static uint64_t      s_subframes_total;

/* Rolling 1-second FPS telemetry */
static LARGE_INTEGER s_fps_window_start;
static uint32_t      s_fps_window_frames;
static float         s_fps_current;

static void ensure_qpc(void) {
    if (!s_qpc_init) {
        QueryPerformanceFrequency(&s_qpc_freq);
        if (s_qpc_freq.QuadPart <= 0) s_qpc_freq.QuadPart = 1000000;
        QueryPerformanceCounter(&s_fps_window_start);
        s_qpc_init = 1;
    }
}

static void mat4_identity(float m[16]) {
    memset(m, 0, sizeof(float) * 16u);
    m[0] = 1.0f; m[5] = 1.0f; m[10] = 1.0f; m[15] = 1.0f;
}

static void extract_pose(const uint32_t *cam, int tidx, EnhCamPose *out) {
    out->valid = 0;
    if (!cam || tidx < 0 || tidx >= 10) return;
    out->valid = 1;
    out->tidx  = tidx;
    out->pos_x = (int32_t)cam[1];
    out->pos_y = (int32_t)cam[2];
    out->bob_y = (int32_t)(cam[0x2C] << 8);
    out->yaw   = (uint8_t)(cam[0] & 0xFFu);

    uint8_t pitch_idx = ((const uint8_t *)cam)[0x86];
    int32_t pitch_lut = ((const int32_t *)(uintptr_t)0x00492850u)[pitch_idx];
    out->pitch_byte = (uint8_t)((((0x780000u - (uint32_t)pitch_lut) >> 5) & 0xFF0000u) >> 16);
}

void enh_interp_reset(void) {
    memset(&s_scene_cam, 0, sizeof(s_scene_cam));
    s_alpha = 0.0f;
    mat4_identity(s_mat);
}

void enh_interp_set_identity(void) {
    s_alpha = 0.0f;
    mat4_identity(s_mat);
}

float enh_interp_get_alpha(void) {
    return s_alpha;
}

void enh_interp_world_delta_to_scene(const float d_world[3], float out_scene[3]) {
    out_scene[0] = s_scene_rot[0] * d_world[0] + s_scene_rot[3] * d_world[1] + s_scene_rot[6] * d_world[2];
    out_scene[1] = s_scene_rot[1] * d_world[0] + s_scene_rot[4] * d_world[1] + s_scene_rot[7] * d_world[2];
    out_scene[2] = s_scene_rot[2] * d_world[0] + s_scene_rot[5] * d_world[1] + s_scene_rot[8] * d_world[2];
}

void enh_interp_record_scene_cam(const uint32_t *cam, int tidx) {
    extract_pose(cam, tidx, &s_scene_cam);
    s_alpha = 0.0f;
    mat4_identity(s_mat);
    if (s_scene_cam.valid) {
        float yaw0   = (float)s_scene_cam.yaw * (TWO_PI_F / 256.0f);
        float pitch0 = (float)(int8_t)s_scene_cam.pitch_byte * (TWO_PI_F / 256.0f);
        float ry0[9], rx0[9];
        float cy = cosf(yaw0), sy = sinf(yaw0);
        ry0[0] =  cy; ry0[1] = 0.0f; ry0[2] = sy;
        ry0[3] = 0.0f; ry0[4] = 1.0f; ry0[5] = 0.0f;
        ry0[6] = -sy; ry0[7] = 0.0f; ry0[8] = cy;
        float cx = cosf(pitch0), sx = sinf(pitch0);
        rx0[0] = 1.0f; rx0[1] = 0.0f; rx0[2] = 0.0f;
        rx0[3] = 0.0f; rx0[4] =  cx;  rx0[5] = -sx;
        rx0[6] = 0.0f; rx0[7] =  sx;  rx0[8] =  cx;
        for (int col = 0; col < 3; ++col) {
            for (int row = 0; row < 3; ++row) {
                s_scene_rot[col * 3 + row] =
                    rx0[0 * 3 + row] * ry0[col * 3 + 0] +
                    rx0[1 * 3 + row] * ry0[col * 3 + 1] +
                    rx0[2 * 3 + row] * ry0[col * 3 + 2];
            }
        }
    }
}

void enh_interp_get_mat4(float out_m16[16]) {
    memcpy(out_m16, s_mat, sizeof(float) * 16u);
}

/* Column-major 3x3 multiply: out = A * B */
static void mat3_mul(const float A[9], const float B[9], float out[9]) {
    for (int col = 0; col < 3; ++col) {
        for (int row = 0; row < 3; ++row) {
            out[col * 3 + row] =
                A[0 * 3 + row] * B[col * 3 + 0] +
                A[1 * 3 + row] * B[col * 3 + 1] +
                A[2 * 3 + row] * B[col * 3 + 2];
        }
    }
}

/* Retail Math_RotateYAndProjectPoints (0x00439484):
 *   x' =  cos(a)*x - sin(a)*z
 *   z' =  sin(a)*x + cos(a)*z */
static void mat3_rot_y(float rad, float out[9]) {
    float c = cosf(rad), s = sinf(rad);
    /* Column 0 */ out[0] =  c; out[1] = 0.0f; out[2] = s;
    /* Column 1 */ out[3] = 0.0f; out[4] = 1.0f; out[5] = 0.0f;
    /* Column 2 */ out[6] = -s; out[7] = 0.0f; out[8] = c;
}

/* Retail Math_RotateYXAndProjectPoints (0x0043951A):
 *   y' =  cos(a)*y + sin(a)*z
 *   z' = -sin(a)*y + cos(a)*z */
static void mat3_rot_x(float rad, float out[9]) {
    float c = cosf(rad), s = sinf(rad);
    /* Column 0 */ out[0] = 1.0f; out[1] = 0.0f; out[2] = 0.0f;
    /* Column 1 */ out[3] = 0.0f; out[4] =  c;   out[5] = -s;
    /* Column 2 */ out[6] = 0.0f; out[7] =  s;   out[8] =  c;
}

static void mat3_mul_vec3(const float M[9], const float v[3], float out[3]) {
    out[0] = M[0] * v[0] + M[3] * v[1] + M[6] * v[2];
    out[1] = M[1] * v[0] + M[4] * v[1] + M[7] * v[2];
    out[2] = M[2] * v[0] + M[5] * v[1] + M[8] * v[2];
}

int enh_interp_update_alpha(const uint32_t *target_cam, int target_tidx, float alpha) {
    if (!s_scene_cam.valid || !target_cam) {
        mat4_identity(s_mat);
        return 0;
    }
    if (alpha <= 0.0005f) {
        mat4_identity(s_mat);
        return 0;
    }
    if (alpha > 1.0f) alpha = 1.0f;

    EnhCamPose dst;
    extract_pose(target_cam, target_tidx, &dst);
    if (!dst.valid || dst.tidx != s_scene_cam.tidx) {
        mat4_identity(s_mat);
        return 0;
    }

    /* Snap guards: Terminator teleport (> 1.0 tile in one tick) or sudden snap turn (> 48/256) */
    int32_t dx_fp  = dst.pos_x - s_scene_cam.pos_x;
    int32_t dy_fp  = dst.pos_y - s_scene_cam.pos_y;
    int32_t dbob   = dst.bob_y - s_scene_cam.bob_y;
    int32_t dyaw   = ((int32_t)dst.yaw - (int32_t)s_scene_cam.yaw + 128) & 255;
    dyaw -= 128;
    int32_t dpitch = ((int32_t)dst.pitch_byte - (int32_t)s_scene_cam.pitch_byte + 128) & 255;
    dpitch -= 128;

    if (dx_fp > 0x10000 || dx_fp < -0x10000 ||
        dy_fp > 0x10000 || dy_fp < -0x10000 ||
        dyaw > 48 || dyaw < -48 ||
        dpitch > 32 || dpitch < -32) {
        mat4_identity(s_mat);
        return 0;
    }

    if (dx_fp == 0 && dy_fp == 0 && dbob == 0 && dyaw == 0 && dpitch == 0) {
        mat4_identity(s_mat);
        return 0;
    }

    /* Compute interpolated camera C(alpha) between C_scene (t=0) and C_dst (t=1).
     * Vertices in EnhScene are in C_scene space:
     *   p_world = Ry(-yaw_0) * Rx(-pitch_0) * p_scene
     *   d_world = (cam_0 - cam_alpha) in world units:
     *     dx_w = -(alpha * dx_fp / 65536.0) * 320.0
     *     dz_w = +(alpha * dy_fp / 65536.0) * 320.0
     *     dy_w = +(alpha * dbob  / 65536.0)
     *   p_alpha = Rx(pitch_alpha) * Ry(yaw_alpha) * (p_world + d_world)
     *           = M * p_scene + T */
    float yaw0   = (float)s_scene_cam.yaw * (TWO_PI_F / 256.0f);
    float pitch0 = (float)(int8_t)s_scene_cam.pitch_byte * (TWO_PI_F / 256.0f);
    float dyaw_r   = alpha * (float)dyaw * (TWO_PI_F / 256.0f);
    float dpitch_r = alpha * (float)dpitch * (TWO_PI_F / 256.0f);
    float yaw_a    = yaw0 + dyaw_r;
    float pitch_a  = pitch0 + dpitch_r;

    float rx_inv0[9], ry_delta[9], rx_a[9], tmp[9], M[9];
    mat3_rot_x(-pitch0, rx_inv0);
    mat3_rot_y(dyaw_r, ry_delta);
    mat3_rot_x(pitch_a, rx_a);
    mat3_mul(ry_delta, rx_inv0, tmp);
    mat3_mul(rx_a, tmp, M);

    float d_world[3];
    d_world[0] = -alpha * ((float)dx_fp * (320.0f / 65536.0f));
    d_world[1] =  alpha * ((float)dbob  * (1.0f / 65536.0f));
    d_world[2] =  alpha * ((float)dy_fp * (320.0f / 65536.0f));

    float ry_a[9], rot_a[9], T[3];
    mat3_rot_y(yaw_a, ry_a);
    mat3_mul(rx_a, ry_a, rot_a);
    mat3_mul_vec3(rot_a, d_world, T);

    /* Pack M (3x3) and T (3) into column-major mat4 */
    s_mat[0]  = M[0]; s_mat[1]  = M[1]; s_mat[2]  = M[2]; s_mat[3]  = 0.0f;
    s_mat[4]  = M[3]; s_mat[5]  = M[4]; s_mat[6]  = M[5]; s_mat[7]  = 0.0f;
    s_mat[8]  = M[6]; s_mat[9]  = M[7]; s_mat[10] = M[8]; s_mat[11] = 0.0f;
    s_mat[12] = T[0]; s_mat[13] = T[1]; s_mat[14] = T[2]; s_mat[15] = 1.0f;
    return 1;
}

void enh_interp_note_present(void) {
    ensure_qpc();
    s_fps_window_frames++;
    LARGE_INTEGER now;
    QueryPerformanceCounter(&now);
    double dt = (double)(now.QuadPart - s_fps_window_start.QuadPart) / (double)s_qpc_freq.QuadPart;
    if (dt >= 0.5) {
        s_fps_current = (float)((double)s_fps_window_frames / dt);
        s_fps_window_start = now;
        s_fps_window_frames = 0;
    }
}

float enh_interp_get_fps(void) {
    return s_fps_current;
}

uint64_t enh_interp_get_subframe_count(void) {
    return s_subframes_total;
}

void enh_interp_wait_loop(uint32_t start_ms, uint32_t target_ms,
                          void (*pump_msgs_fn)(void),
                          void (*update_cursor_fn)(void),
                          uint32_t (*get_time_ms_fn)(void)) {
    if (!get_time_ms_fn || target_ms <= start_ms) return;
    ensure_qpc();

    double total_sec = (double)(target_ms - start_ms) * 0.001;
    if (total_sec < 0.004) {
        while (get_time_ms_fn() < target_ms) {
            Sleep(0);
            if (pump_msgs_fn) pump_msgs_fn();
        }
        return;
    }

    LARGE_INTEGER q_start, q_last_present, q_now;
    QueryPerformanceCounter(&q_start);
    q_last_present = q_start;

    /* Minimum interval between sub-frame presents (respects fps_cap; when vsync=1
     * and fps_cap=0, SwapBuffers itself paces to monitor refresh). */
    double min_step_sec = 0.0;
    if (g_enh.fps_cap > 0) {
        min_step_sec = 1.0 / (double)g_enh.fps_cap;
    } else if (!g_enh.vsync) {
        min_step_sec = 1.0 / 120.0; /* sensible default when VSync is off and uncapped */
    }

    int can_3d = sh_enh_gpu_3d_active() &&
                 g_enh_scene.has_3d_frame &&
                 !g_enh_scene.death_static_active &&
                 !g_enh_scene.fade_out_active &&
                 !g_enh_scene.is_tactical_or_ca &&
                 G_U32(0x0045D4C4u) == 0u &&
                 G_U32(0x0045D4C8u) == 0u;

    int can_death = sh_enh_gpu_3d_active() && g_enh_scene.death_static_active;

    /* Check once per wait window whether any captured 3D sprite entity or weapon overlay moved */
    int has_world_motion = 0;
    if (can_3d) {
        if (g_enh_scene.shake_x != 0.0f || g_enh_scene.shake_y != 0.0f) {
            has_world_motion = 1;
        }
        for (int i = 0; !has_world_motion && i < g_enh_scene.overlay_count; ++i) {
            if (g_enh_scene.overlays[i].has_interp) has_world_motion = 1;
        }
        for (int i = 0; !has_world_motion && i < g_enh_scene.count; ++i) {
            const EnhQuad *q = &g_enh_scene.quads[i];
            if (q->ent_va != 0u) {
                const uint32_t *e = (const uint32_t *)q->ent_va;
                if ((*e & 0x80000000u) != 0u &&
                    ((int32_t)e[1] != q->ent_x0 || (int32_t)e[2] != q->ent_y0)) {
                    has_world_motion = 1;
                }
            }
        }
    }

    int tidx = G_I32(0x0047A98Cu);
    if (tidx == -1) tidx = G_I32(0x004A5058u);
    const uint32_t *live_cam = (tidx >= 0 && tidx < 10)
        ? ((const uint32_t *)(uintptr_t)0x00472008u + tidx * 0x2E)
        : NULL;

    for (;;) {
        uint32_t now_ms = get_time_ms_fn();
        if (now_ms >= target_ms) break;

        if (pump_msgs_fn) pump_msgs_fn();

        QueryPerformanceCounter(&q_now);
        double elapsed = (double)(q_now.QuadPart - q_start.QuadPart) / (double)s_qpc_freq.QuadPart;
        double since_last = (double)(q_now.QuadPart - q_last_present.QuadPart) / (double)s_qpc_freq.QuadPart;

        /* Leave a small 3ms margin before target_ms so the sim-tick flip is never delayed */
        double remaining = total_sec - elapsed;
        if (remaining > 0.003 && since_last >= min_step_sec) {
            float alpha = (float)(elapsed / total_sec);
            if (alpha > 0.98f) alpha = 0.98f;

            int presented = 0;
            if (can_3d) {
                int cam_moved = (live_cam && enh_interp_update_alpha(live_cam, tidx, alpha)) ? 1 : 0;
                if (cam_moved || has_world_motion) {
                    s_alpha = alpha;
                    ddshim_repaint();
                    s_subframes_total++;
                    presented = 1;
                }
            } else if (can_death) {
                s_alpha = alpha;
                enh_interp_set_identity();
                s_alpha = alpha;
                ddshim_repaint();
                s_subframes_total++;
                presented = 1;
            } else if (G_U8(0x004A4F34u) != 0 && update_cursor_fn && g_enh_scene.has_3d_frame) {
                /* Tactical Map / briefing cursor smoothing at monitor refresh */
                update_cursor_fn();
                enh_interp_set_identity();
                ddshim_repaint();
                s_subframes_total++;
                presented = 1;
            }
            if (presented) {
                if (s_subframes_total == 60 || (s_subframes_total > 0 && (s_subframes_total % 240) == 0)) {
                    hl_log("enh_interp: subframes=%llu live_fps=%.1f (alpha=%.2f)",
                           (unsigned long long)s_subframes_total, (double)s_fps_current, (double)alpha);
                }
                QueryPerformanceCounter(&q_last_present);
                continue;
            }
        }
        Sleep(1);
    }

    enh_interp_set_identity();
}
