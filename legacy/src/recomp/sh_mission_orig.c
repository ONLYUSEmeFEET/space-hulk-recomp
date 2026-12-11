/*
 * sh_mission_orig.c – 1:1 C99 Lift of HULKW95.EXE Mission Loader, Init & Grid Occupancy.
 */

#include "recomp/sh_mission_orig.h"

#include "formats/sh_mis.h"
#include "recomp/sh_globals.h"
#include "recomp/sh_hal_bridge.h"
#include "recomp/sh_voice_audio_orig.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void unpack_mis_image_to_runtime(const Orig_MissionImage *img) {
    g_sh.AmbientConst = (int32_t)img->Header[0];
    g_sh.MarineScale  = (int32_t)img->Header[1];
    g_sh.StealerScale = (int32_t)img->Header[2];
    g_sh.HulkWidth    = (int32_t)img->Header[3];
    g_sh.HulkHeight   = (int32_t)img->Header[4];

    memcpy(g_sh.Grid1,     img->Grid1, sizeof(g_sh.Grid1));
    memcpy(g_sh.Grid2,     img->Grid2, sizeof(g_sh.Grid2));
    memcpy(g_sh.Grid1Orig, img->Grid1, sizeof(g_sh.Grid1Orig));
    memcpy(g_sh.Grid2Orig, img->Grid2, sizeof(g_sh.Grid2Orig));

    /* Doors[41] (0x0046EF78) */
    memset(g_sh.Doors, 0, sizeof(g_sh.Doors));
    for (int i = 0; i < SH_MAX_DOORS; ++i) {
        g_sh.Doors[i].Cmn.Flags  = img->Doors[i].Cmn.Flags;
        g_sh.Doors[i].Cmn.X      = img->Doors[i].Cmn.X;
        g_sh.Doors[i].Cmn.Y      = img->Doors[i].Cmn.Y;
        g_sh.Doors[i].Requestor  = img->Doors[i].Requestor;
        g_sh.Doors[i].DeathCount = img->Doors[i].DeathCount;
    }

    /* EntryPoints[15] (0x0046F540) */
    memset(g_sh.EntryPoints, 0, sizeof(g_sh.EntryPoints));
    for (int i = 0; i < SH_MAX_ENTRY_POINTS; ++i) {
        g_sh.EntryPoints[i].HulkStd.Flags = img->EntryPoints[i].HulkStd.Flags;
        g_sh.EntryPoints[i].HulkStd.X     = img->EntryPoints[i].HulkStd.X;
        g_sh.EntryPoints[i].HulkStd.Y     = img->EntryPoints[i].HulkStd.Y;
        g_sh.EntryPoints[i].obj_weight     = img->EntryPoints[i].obj_weight;
        g_sh.EntryPoints[i].term_weight    = img->EntryPoints[i].term_weight;
        g_sh.EntryPoints[i].overall_weight = img->EntryPoints[i].overall_weight;
        if (g_sh.EntryPoints[i].HulkStd.Flags & 0x80000000u) {
            int tx = g_sh.EntryPoints[i].HulkStd.X >> 16;
            int ty = g_sh.EntryPoints[i].HulkStd.Y >> 16;
            if (tx >= 0 && ty >= 0 && tx < g_sh.HulkWidth && ty < g_sh.HulkHeight) {
                g_sh.EntryPoints[i].HulkStd.HulkPtr = &g_sh.Grid1[ty * g_sh.HulkWidth + tx];
            }
        }
    }

    /* Objectives[12] (0x0046F6E8) */
    memset(g_sh.Objectives, 0, sizeof(g_sh.Objectives));
    g_sh.ObjectivesCompleted = 0;
    g_sh.ObjectivesTotal = 0;
    for (int i = 0; i < SH_MAX_OBJECTIVES; ++i) {
        g_sh.Objectives[i].Flags     = img->Objectives[i].Flags;
        g_sh.Objectives[i].ObjFlags  = img->Objectives[i].ObjFlags;
        g_sh.Objectives[i].SoundFile = NULL;
        g_sh.Objectives[i].HulkArea  = img->Objectives[i].HulkArea;
        if ((g_sh.Objectives[i].Flags & 0x80000000u) &&
            (g_sh.Objectives[i].Flags & 0xFFu) != 4u) { /* type 4 = corridor/waypoint zone */
            g_sh.ObjectivesTotal++;
        }
    }

    /* OrderScripts[10][50] (0x0046F838) & Scripts[10] (0x00471778) */
    memcpy(g_sh.OrderScripts, img->OrderScripts, sizeof(g_sh.OrderScripts));
    for (int i = 0; i < SH_MAX_SCRIPTS; ++i) {
        g_sh.Scripts[i].Group          = img->Scripts[i].Group;
        g_sh.Scripts[i].Priority       = img->Scripts[i].Priority;
        g_sh.Scripts[i].Flags          = img->Scripts[i].Flags;
        g_sh.Scripts[i].ObjectRequired = img->Scripts[i].ObjectRequired;
        g_sh.Scripts[i].OrderPtr       = g_sh.OrderScripts[i];
    }

    /* SpawnParams[6] (0x004717C8..0x004717DF) */
    g_sh.SpawnMode      = (int32_t)img->SpawnParams[0];
    g_sh.SpawnTimer     = (int32_t)img->SpawnParams[1];
    g_sh.SpawnDelay     = (int32_t)img->SpawnParams[2];
    g_sh.SpawnDecrement = (int32_t)img->SpawnParams[3];
    g_sh.SpawnBatchSize = (int32_t)img->SpawnParams[4];
    g_sh.SpawnMaxActive = (int32_t)img->SpawnParams[5];

    /* Initial Stealers[20] (0x004717E0) */
    memset(g_sh.Stealers, 0, sizeof(g_sh.Stealers));
    g_sh.ActiveStealerCount = 0;
    for (int i = 0; i < SH_ORIG_MIS_STEALERS; ++i) {
        const Orig_Stealer *src = &img->Stealers[i];
        ShStealer *dst = &g_sh.Stealers[i];
        dst->Cmn.Flags   = src->Cmn.Flags;
        dst->Cmn.X       = src->Cmn.X;
        dst->Cmn.Y       = src->Cmn.Y;
        dst->FrameNum    = src->FrameNum;
        dst->AI_Count    = src->AI_Count;
        dst->BlipSize    = src->BlipSize > 0 ? src->BlipSize : 1;
        dst->AI_Flags    = src->AI_Flags;
        dst->GraphicNum  = src->GraphicNum;
        dst->AI_Energy   = src->AI_Energy > 0 ? src->AI_Energy : 1;
        dst->Aggression  = src->Aggression;
        dst->PathCount   = src->PathCount;
        dst->LastCommand = src->LastCommand;
        dst->StepCount   = src->StepCount;
        dst->StepsRetry  = src->StepsRetry;
        dst->Target.Flags = src->Target.Flags;
        dst->Target.X     = src->Target.X;
        dst->Target.Y     = src->Target.Y;
        dst->Height      = src->Height;
        dst->LastMoveHit = src->LastMoveHit;
        dst->WaitCount   = src->WaitCount;
        dst->TargetNum   = src->TargetNum;
        dst->WaitReason  = src->WaitReason;
        dst->SpawnEntryIdx = -1;
        if (dst->Cmn.Flags & 0x80000000u) {
            g_sh.ActiveStealerCount++;
        }
    }

    memcpy(g_sh.SquadHeaderFlags, img->SquadHeaderFlags, sizeof(g_sh.SquadHeaderFlags));

    /* Terminators[10] (0x00472008) */
    memset(g_sh.Terminators, 0, sizeof(g_sh.Terminators));
    for (int i = 0; i < SH_MAX_TERMINATORS; ++i) {
        const Orig_Terminator *src = &img->Terminators[i];
        ShTerminator *dst = &g_sh.Terminators[i];
        dst->Cmn.Flags        = src->Cmn.Flags;
        dst->Cmn.X            = src->Cmn.X;
        dst->Cmn.Y            = src->Cmn.Y;
        dst->LOSMask          = src->LOSMask ? src->LOSMask : (0x80000000u >> i);
        dst->RightWeapon      = src->RightWeapon;
        dst->LeftWeapon       = src->LeftWeapon;
        dst->ExtraFlags       = src->ExtraFlags;
        dst->HeldIcon         = src->HeldIcon;
        dst->FrameNum         = src->FrameNum;
        dst->GraphicNum       = src->GraphicNum;
        dst->Name             = src->Name;
        dst->CAFrameNum       = src->CAFrameNum;
        dst->PreferedDir      = src->PreferedDir;
        dst->RightAmmo        = src->RightAmmo;
        dst->LeftAmmo         = src->LeftAmmo;
        dst->JamCount         = src->JamCount;
        dst->SustainFire      = src->SustainFire;
        dst->ScriptNum        = src->ScriptNum;
        dst->Kills            = src->Kills;
        dst->LeftFired        = src->LeftFired;
        dst->RightFired       = src->RightFired;
        dst->Attrition        = src->Attrition;
        dst->Combat           = src->Combat;
        dst->LeftReLoads      = src->LeftReLoads;
        dst->RightReLoads     = src->RightReLoads;
        dst->Reloading        = src->Reloading;
        dst->ImMovingToX      = src->ImMovingToX;
        dst->ImMovingToY      = src->ImMovingToY;
        dst->ImMovingFromX    = src->ImMovingFromX;
        dst->ImMovingFromY    = src->ImMovingFromY;
        dst->ImMovingPriority = src->ImMovingPriority;
        dst->ImMovingRetries  = src->ImMovingRetries;
        dst->Num              = (uint8_t)i;
        dst->StepCount        = src->StepCount;
        dst->StepsRetry       = src->StepsRetry;
        dst->FireWait         = src->FireWait;
        dst->MoveDir          = src->MoveDir;
        dst->Target.Flags     = src->Target.Flags;
        dst->Target.X         = src->Target.X;
        dst->Target.Y         = src->Target.Y;
        dst->HitTerm          = src->HitTerm;
        dst->NamePosX         = src->NamePosX;
        dst->NamePosY         = src->NamePosY;
        dst->NamePixLen       = src->NamePixLen;
        dst->Height           = src->Height;
        dst->FiredCount       = src->FiredCount;
        dst->Voice            = src->Voice;
        dst->LastMoveHit      = src->LastMoveHit;
    }

    /* Objects[10] (0x00472740) */
    memset(g_sh.Objects, 0, sizeof(g_sh.Objects));
    for (int i = 0; i < SH_MAX_OBJECTS; ++i) {
        const Orig_Object *src = &img->Objects[i];
        ShObject *dst = &g_sh.Objects[i];
        dst->Cmn.Flags       = src->Cmn.Flags;
        dst->Cmn.X           = src->Cmn.X;
        dst->Cmn.Y           = src->Cmn.Y;
        dst->Height          = src->Height;
        dst->GraphicNum      = src->GraphicNum;
        dst->Type            = src->Type;
        dst->EffectSerialNum = src->EffectSerialNum;
        if (dst->Cmn.Flags & 0x80000000u) {
            (void)sh_calc_hulk_ptr(&dst->Cmn);
        }
    }

    /* Tail Metadata (0x00472918..0x0047292B) */
    g_sh.FreezeTimeCap = img->FreezeTimeCap;
    g_sh.HulkWallType  = img->WallsetId;
    g_sh.LightingScale = img->LightingScale;
    g_sh.MissionFlags  = img->MissionFlags;
}

/* 1:1 lift of LoadMission (0x004154C0) */
int sh_orig_load_mission(const char *mission_stem) {
    if (!mission_stem || !mission_stem[0]) return -1;

    char rel[128];
    char full_path[512];
    snprintf(rel, sizeof(rel), "MISSIONS/%s.MIS", mission_stem);

    ShMissionBinary mis_bin;
    int loaded = 0;
    if (sh_fs_resolve(&g_sh.fs, rel, full_path, sizeof(full_path)) == 0) {
        if (sh_mis_load_file(full_path, &mis_bin) == 0) {
            loaded = 1;
        }
    }

    /* Fallback to compressed MISSIONS.HUF (0x0040F640) if loose file missing */
    if (!loaded && g_sh.assets.missions_huf_open) {
        int midx = sh_mission_find_by_name(mission_stem);
        if (midx >= 0 && (size_t)midx < g_sh.assets.missions_huf.chunk_count) {
            uint8_t tmp[SH_MIS_PC_SIZE];
            size_t out_sz = 0;
            const ShHuffChunk *ch = &g_sh.assets.missions_huf.chunks[midx];
            if (sh_huff_decompress(ch->compressed, ch->compressed_size,
                                   tmp, sizeof(tmp), &out_sz) == 0 &&
                out_sz == SH_MIS_PC_SIZE &&
                sh_mis_parse_pc(tmp, out_sz, &mis_bin) == 0) {
                loaded = 1;
            }
        }
    }

    if (!loaded) return -1;

    /* Copy raw 74,796-byte (0x1242C) image into 0x00460500 equivalent and unpack */
    memcpy(&g_sh.mis_raw, mis_bin.raw, sizeof(g_sh.mis_raw));
    unpack_mis_image_to_runtime(&g_sh.mis_raw);

    /* Exact CMP prefix flag rule (0x004155CF..0x004155EC) */
    if (mission_stem[0] == 'C' && mission_stem[1] == 'M' && mission_stem[2] == 'P') {
        g_sh.MissionFlags &= ~SH_MF_NON_CAMPAIGN;
    } else {
        g_sh.MissionFlags |= SH_MF_NON_CAMPAIGN;
    }

    snprintf(g_sh.ActiveMissionStem, sizeof(g_sh.ActiveMissionStem), "%s", mission_stem);
    sh_orig_scale_mission_difficulty(g_sh.Difficulty);
    return 0;
}

/* 1:1 lift of ScaleMissionDifficulty (0x00415610) */
void sh_orig_scale_mission_difficulty(int32_t diff) {
    int32_t iVar1 = 0x280 - diff;
    int32_t iVar2 = (diff + 0x180) * 0x80;

    g_sh.SpawnDelay     = (int32_t)(((int64_t)g_sh.SpawnDelay     * iVar1 * 0x80 + 0x8000) >> 16);
    g_sh.SpawnDecrement = (int32_t)(((int64_t)g_sh.SpawnDecrement * iVar2 + 0x8000) >> 16);
    g_sh.SpawnMaxActive = (int32_t)(((int64_t)g_sh.SpawnMaxActive * iVar2 + 0x8000) >> 16);
    g_sh.SpawnBatchSize = (int32_t)(((int64_t)g_sh.SpawnBatchSize * iVar2 + 0x8000) >> 16);
    g_sh.MarineScale    = (int32_t)(((int64_t)g_sh.MarineScale    * iVar1 * 0x80 + 0x8000) >> 16);
    g_sh.StealerScale   = (int32_t)(((int64_t)g_sh.StealerScale   * iVar2 + 0x8000) >> 16);

    g_sh.DiffThresholdA = (iVar1 * 0xC80) >> 16;
    g_sh.DiffThresholdB = (iVar1 * 0xA00) >> 16;
    g_sh.DiffThresholdC = (iVar1 * 0x500) >> 16;
}

static uint32_t weapon_id_to_mask(int32_t wpn) {
    switch (wpn) {
        case 0: case 9: return 0x01000000u;
        case 1:         return 0x00800000u;
        case 2:         return 0x00200000u;
        case 3:         return 0x00100000u;
        case 4:         return 0x00080000u;
        case 5:         return 0x00010000u;
        case 6:         return 0x00020000u;
        case 7:         return 0x00040000u;
        case 8:         return 0x00400000u;
        default:        return 0u;
    }
}

/* 1:1 lift of InitWeaponMasks (0x00414CC0) */
uint32_t sh_orig_init_weapon_masks(void) {
    uint32_t mask = 0x40000000u;
    for (int i = 0; i < SH_MAX_TERMINATORS; ++i) {
        if (g_sh.Terminators[i].Cmn.Flags & 0x80000000u) {
            mask |= weapon_id_to_mask(g_sh.Terminators[i].LeftWeapon);
            mask |= weapon_id_to_mask(g_sh.Terminators[i].RightWeapon);
        }
    }
    if (g_sh.SquadHeaderFlags[1] & 0x04u) mask |= 0x20000000u;
    if (g_sh.SquadHeaderFlags[1] & 0x08u) mask |= 0x08000000u;
    if (g_sh.SquadHeaderFlags[2] & 0x08u) mask |= 0x04000000u;
    if (g_sh.SquadHeaderFlags[2] & 0x10u) mask |= 0x02000000u;
    if (g_sh.SquadHeaderFlags[1] & 0x10u) mask |= 0x10000000u;
    return mask;
}

/* 1:1 lift of InitDoors (0x00432DB0) */
void sh_orig_init_doors(void) {
    for (int i = 0; i < SH_MAX_DOORS; ++i) {
        ShHulkDoor *d = &g_sh.Doors[i];
        if ((d->Cmn.Flags & 0x80000000u) == 0) continue;

        uint32_t door_type = d->Cmn.Flags & 0x0F00u;
        uint32_t *g1 = sh_calc_hulk_ptr(&d->Cmn);
        *sh_grid2_from_grid1(g1) |= 0x02000000u;

        uint32_t *adj = sh_step_hulk_ptr(g1, (int)(d->Cmn.Flags & 0xC0u));
        d->Cmn.DestHulkPtr[0] = adj;
        *sh_grid2_from_grid1(adj) |= 0x01000000u;

        if (door_type == 0x0500u && (g_sh.MissionFlags & SH_MF_BULKHEAD_UPG)) {
            door_type = 0x0700u;
            d->DeathCount = (int32_t)((sh_rand_tag(0x14) & 0x7Fu) + 1000u);
            d->Cmn.Flags = (d->Cmn.Flags & 0xFFFFB0FFu) | 0x0703u;
        } else if (door_type == 0x0700u || (d->Cmn.Flags & 0x4F00u) == 0x4700u) {
            d->DeathCount = (int32_t)((sh_rand_tag(0x13) & 0x7Fu) + 500u);
        } else {
            d->DeathCount = (int32_t)((sh_rand_tag(0x15) & 0x7Fu) + 200u);
        }

        if (g_sh.HulkWallType == 2u) {
            if (door_type == 0x0100u || door_type == 0x0200u || door_type == 0x0300u) {
                d->Cmn.Flags = (d->Cmn.Flags & 0xFFFFDFFFu) | 0x00040000u;
            }
            d->Cmn.Flags |= 0x00001000u;
        }
    }
}

/* 1:1 lift of InitStealersOnGrid (0x00432610) */
void sh_orig_init_stealers_on_grid(void) {
    for (int i = 0; i < SH_MAX_STEALERS; ++i) {
        if (g_sh.Stealers[i].Cmn.Flags & 0x80000000u) {
            (void)sh_calc_hulk_ptr(&g_sh.Stealers[i].Cmn);
        }
    }
}

/* 1:1 lift of InitTerminators (0x0041F7C0 + 0x0041F9A0) */
void sh_orig_init_terminators(void) {
    g_sh.AliveTermCount = 0;
    g_sh.DeadTermCount  = 0;
    g_sh.ActiveTermIdx  = -1;
    g_sh.ActiveTermPtr  = NULL;

    for (int i = 0; i < SH_MAX_TERMINATORS; ++i) {
        ShTerminator *t = &g_sh.Terminators[i];
        t->Num = (uint8_t)i;
        if ((t->Cmn.Flags & 0x80000000u) == 0) continue;

        /* Default Name slot & Voice (0x0041F9A0 + 0x0041F7C0) */
        if (t->Name >= SH_TERM_NAME_COUNT) {
            t->Name = (uint8_t)i;
        }
        if (g_sh.ActiveMissionIdx >= 13 && g_sh.ActiveMissionIdx <= 16 && i == 0) {
            t->Name = 25; /* Amael for Training TUT1..TUT4 */
        } else if (g_sh.ActiveMissionIdx >= 13 && g_sh.ActiveMissionIdx <= 16 && i == 1) {
            t->Name = 26; /* Bethor */
        } else if (g_sh.ActiveMissionIdx >= 13 && g_sh.ActiveMissionIdx <= 16 && i == 2) {
            t->Name = 27; /* Sabathius */
        }
        t->Voice = g_sh_term_voices[t->Name % SH_TERM_NAME_COUNT];
        t->NamePixLen = (int32_t)(strlen(g_sh_term_names[t->Name % SH_TERM_NAME_COUNT]) * 6u);

        g_sh.AliveTermCount++;
        t->Attrition = 0x7F; /* 127 full health (0x0041F9A0: puVar5[0x18] = 0x7f) */
        (void)sh_calc_hulk_ptr(&t->Cmn);
        t->ExtraFlags |= 0x04000000u; /* Auto-Overwatch active */

        /* Default sensible ammo if .MIS leaves zero for Storm Bolter / Heavy Flamer / Assault Cannon */
        if (t->RightWeapon == SH_WPN_STORM_BOLTER && t->RightAmmo <= 0) {
            t->RightAmmo = 30;
            t->RightReLoads = 99;
        } else if (t->RightWeapon == SH_WPN_HEAVY_FLAMER && t->RightAmmo <= 0) {
            t->RightAmmo = 6;
            t->RightReLoads = 1;
        } else if (t->RightWeapon == SH_WPN_ASSAULT_CANNON && t->RightAmmo <= 0) {
            t->RightAmmo = 10;
            t->RightReLoads = 0;
        }

        if (g_sh.ActiveTermIdx < 0) {
            g_sh.ActiveTermIdx = i;
            g_sh.ActiveTermPtr = t;
            t->ExtraFlags |= 0x05000020u; /* Player-controlled Terminator (bit 0x20!) */
            t->StepCount  = 1;
            t->StepsRetry = 1;
        }

        /* Bind mission standing script if present (0x0041F9A0: MissionFlags & 1) */
        if ((g_sh.MissionFlags & SH_MF_HAS_SCRIPTS) &&
            (g_sh.Scripts[i].Flags & 0x40u) == 0 &&
            g_sh.OrderScripts[i][0].Flags != 0) {
            g_sh.Scripts[i].OrderPtr = g_sh.OrderScripts[i];
            t->ExtraFlags |= 0x20000000u;
            t->ScriptNum = i;
        } else {
            t->ScriptNum = -1;
        }

        if (t->RightWeapon != SH_WPN_STORM_BOLTER && t->RightWeapon != SH_WPN_ASSAULT_CANNON) {
            t->ExtraFlags |= 0x40000000u;
        }
    }
}

/* Casts Terminator visibility/Overwatch LOS cone onto Grid2 (1:1 lift of 0x0041CC50 / 0x0041CD30) */
static void cast_terminator_los(const ShTerminator *t, uint32_t los_bits) {
    int tx = t->Cmn.X >> 16;
    int ty = t->Cmn.Y >> 16;
    int w = g_sh.HulkWidth;
    int h = g_sh.HulkHeight;
    if (tx < 0 || ty < 0 || tx >= w || ty >= h) return;

    g_sh.Grid2[ty * w + tx] |= los_bits;

    /* Forward ray + flanking rays matching Terminator 90-degree corridor FOV */
    uint32_t dir = ((t->Cmn.Flags & 0xFFu) + 0x20u) & 0xC0u;
    int dx = 0, dy = 0;
    if (dir == 0x00u)      { dx = 0;  dy = -1; }
    else if (dir == 0x40u) { dx = 1;  dy = 0;  }
    else if (dir == 0x80u) { dx = 0;  dy = 1;  }
    else                   { dx = -1; dy = 0;  }

    int rx = -dy, ry = dx;
    for (int step = 1; step <= 14; ++step) {
        int cx = tx + dx * step;
        int cy = ty + dy * step;
        if (cx < 0 || cy < 0 || cx >= w || cy >= h) break;
        uint32_t g1 = g_sh.Grid1[cy * w + cx];
        if (g1 & 0x01u) break; /* Solid wall */
        g_sh.Grid2[cy * w + cx] |= los_bits;
        /* Lateral tiles 1 step left/right for rooms & T-junctions */
        for (int side = -1; side <= 1; side += 2) {
            int sx = cx + rx * side;
            int sy = cy + ry * side;
            if (sx >= 0 && sy >= 0 && sx < w && sy < h && (g_sh.Grid1[sy * w + sx] & 0x01u) == 0) {
                g_sh.Grid2[sy * w + sx] |= los_bits;
            }
        }
        if (g1 & 0x08u) break; /* Closed door blocks further LOS */
    }
}

/* 1:1 lift of UpdateGridOccupancy (0x0041C580) */
void sh_orig_update_grid_occupancy(void) {
    int total = g_sh.HulkWidth * g_sh.HulkHeight;
    if (total <= 0 || total > SH_GRID_CELLS) return;

    uint32_t clear_g1 = g_sh.PhaseFlagB ? 0x0028003Cu : 0x00287F3Cu;
    for (int i = 0; i < total; ++i) {
        g_sh.Grid1[i] &= ~clear_g1;
    }

    /* Stamp Terminators (0x004200B0) */
    for (int i = 0; i < SH_MAX_TERMINATORS; ++i) {
        ShTerminator *t = &g_sh.Terminators[i];
        if ((t->Cmn.Flags & 0x80000000u) == 0) continue;
        uint32_t *p = sh_calc_hulk_ptr(&t->Cmn);
        *p |= 0x00080010u;
        for (int k = 0; k < 3; ++k) {
            if (t->Cmn.DestHulkPtr[k]) *t->Cmn.DestHulkPtr[k] |= 0x00000010u;
        }
    }

    /* Stamp Stealers (0x00432790) */
    for (int i = 0; i < SH_MAX_STEALERS; ++i) {
        ShStealer *s = &g_sh.Stealers[i];
        if ((s->Cmn.Flags & 0x80000000u) == 0 || (s->AI_Flags & 0x00800000u) != 0) continue;
        uint32_t *p = sh_calc_hulk_ptr(&s->Cmn);
        *p |= 0x00000004u;
        for (int k = 0; k < 3; ++k) {
            if (s->Cmn.DestHulkPtr[k]) *s->Cmn.DestHulkPtr[k] |= 0x00000004u;
        }
    }

    /* Stamp Closed/Locked Doors (0x00432EE0) */
    for (int i = 0; i < SH_MAX_DOORS; ++i) {
        ShHulkDoor *d = &g_sh.Doors[i];
        uint32_t flags = d->Cmn.Flags;
        uint32_t dtype = flags & 0x0F00u;
        if ((flags & 0x80000000u) == 0) continue;
        if (((flags & 0x00800000u) == 0 || dtype == 0x0800u) && (flags & 0x3Fu) != 3u) {
            if (d->Cmn.HulkPtr) *d->Cmn.HulkPtr |= 0x00000008u;
            if (d->Cmn.DestHulkPtr[0]) *d->Cmn.DestHulkPtr[0] |= 0x00000008u;
            if (dtype == 0x0400u) {
                if (d->Cmn.HulkPtr) *d->Cmn.HulkPtr |= 0x00000080u;
            } else if (dtype == 0x0200u || dtype == 0x0500u || dtype == 0x0600u) {
                if (d->Cmn.HulkPtr) *d->Cmn.HulkPtr |= 0x00000040u;
            } else if (dtype == 0x0800u) {
                if (d->Cmn.HulkPtr) *d->Cmn.HulkPtr |= 0x000000C0u;
            }
        }
    }

    /* Stamp Objects (0x00409970) */
    for (int i = 0; i < SH_MAX_OBJECTS; ++i) {
        ShObject *o = &g_sh.Objects[i];
        if ((o->Cmn.Flags & 0x80000100u) != 0x80000000u) continue;
        uint32_t bit = (o->Type == 6u && (o->Cmn.Flags & 0x200u)) ? 0x000000E0u : 0x00000020u;
        uint32_t *p = sh_calc_hulk_ptr(&o->Cmn);
        *p |= bit;
    }

    /* Stamp Flames (0x0040C530) */
    for (int i = 0; i < SH_MAX_FLAMES; ++i) {
        ShFlame *f = &g_sh.Flames[i];
        if ((f->Cmn.Flags & 0x80000000u) == 0) continue;
        uint32_t *p = sh_calc_hulk_ptr(&f->Cmn);
        *p |= 0x00200000u;
    }

    /* Clear & recompute Grid2 LOS/Overwatch bits (0x0041C580 -> 0x0041CC50) */
    if (!g_sh.PhaseFlagB) {
        for (int i = 0; i < total; ++i) {
            g_sh.Grid2[i] &= ~0xF0000000u;
        }
        for (int i = 0; i < SH_MAX_TERMINATORS; ++i) {
            ShTerminator *t = &g_sh.Terminators[i];
            if ((t->Cmn.Flags & 0x80800000u) != 0x80000000u) continue;
            uint32_t los = 0x80000000u;
            if ((t->ExtraFlags & 0x48428800u) == 0) los |= 0x40000000u;
            if (t->FiredCount != 0)                los |= 0x10000000u;
            cast_terminator_los(t, los);
        }
    }
}

/* 1:1 lift of StartMission (0x00414930) */
int sh_orig_start_mission(int mission_idx, int difficulty, int is_campaign, int load_gfx) {
    if (mission_idx < 0 || mission_idx >= SH_MISSION_COUNT) return -1;

    g_sh.ActiveMissionIdx = mission_idx;
    g_sh.Difficulty       = (difficulty > 0) ? difficulty : 128; /* 0x80 = Normal 1.0x */
    g_sh.IsCampaignRun    = is_campaign ? 1 : 0;
    g_sh.MissionEndFlags  = SH_END_NONE;
    g_sh.QuitMissionLoop  = 0;
    g_sh.ScreenShakeTimer = 0;
    sh_orig_voice_reset();
    g_sh.DeathDissolveTicks = 0;
    g_sh.GameMode         = SH_GM_NORMAL;
    g_sh.GameFrozen       = 0;
    g_sh.TacticalMode     = 0;
    g_sh.TacticalIsFreeze = 0;
    g_sh.GameTicks        = 0;
    g_sh.PhaseFlagA       = 0;
    g_sh.PhaseFlagB       = 0;
    g_sh.PhaseFlagC       = 0;
    g_sh.StealerDeaths    = 0;
    g_sh.HybridDeaths     = 0;
    g_sh.ChaosDeaths      = 0;
    g_sh.MagusDeaths      = 0;
    g_sh.PatriarchDeaths  = 0;
    g_sh.TotalStealersSpawned = 0;
    g_sh.StatusMsg[0]     = '\0';
    g_sh.StatusMsgTicks   = 0;
    memset(g_sh.Flames, 0, sizeof(g_sh.Flames));
    memset(g_sh.TermInputBits, 0, sizeof(g_sh.TermInputBits));

    sh_srand((uint32_t)(0x54484B00u ^ ((uint32_t)mission_idx * 2654435761u) ^ (uint32_t)g_sh.Difficulty));

    if (sh_orig_load_mission(g_sh_mission_catalog[mission_idx].file_stem) != 0) {
        return -2;
    }

    /* Wall_Init (0x00427800) */
    if (load_gfx) {
        (void)sh_hal_wall_init(g_sh.HulkWallType);
    }

    /* Freeze Time pool scaled from .MIS FreezeTimeCap (+0x12418) */
    int32_t fcap = (g_sh.FreezeTimeCap > 0) ? (int32_t)g_sh.FreezeTimeCap : 127;
    g_sh.FreezeTimeMax   = fcap * 16; /* ~68 seconds max at 30 Hz for cap=127 */
    g_sh.FreezeTimeTicks = g_sh.FreezeTimeMax;

    /* Spawn pool counters (0x00410600) */
    g_sh.PendingSpawnBatch = (g_sh.SpawnBatchSize > 0) ? g_sh.SpawnBatchSize : 1;
    g_sh.StealerSpawnCap   = (g_sh.SpawnMaxActive > 0) ? g_sh.SpawnMaxActive : 12;

    sh_orig_init_doors();
    sh_orig_init_stealers_on_grid();
    sh_orig_init_terminators();
    g_sh.WeaponMask = sh_orig_init_weapon_masks();
    sh_orig_update_grid_occupancy();

    /* Initialize tactical cursor to active Terminator's tile */
    if (g_sh.ActiveTermPtr) {
        g_sh.TacCursorX      = g_sh.ActiveTermPtr->Cmn.X >> 16;
        g_sh.TacCursorY      = g_sh.ActiveTermPtr->Cmn.Y >> 16;
        g_sh.TacSelectedTerm = g_sh.ActiveTermIdx;
    } else {
        g_sh.TacCursorX      = g_sh.HulkWidth / 2;
        g_sh.TacCursorY      = g_sh.HulkHeight / 2;
        g_sh.TacSelectedTerm = 0;
    }
    g_sh.TacOrderMode = 0;
    g_sh.TacZoom      = 1;

    if (load_gfx) {
        sh_hal_play_music_track((mission_idx % 8) + 1);

        /* Play authentic spoken briefing from CAMPAIGN.FF (Campaign_RunBriefingScreen 0x0041A420) */
        if (g_sh_mission_catalog[mission_idx].is_campaign) {
            char wav_name[32];
            snprintf(wav_name, sizeof(wav_name), "%sB.WAV", g_sh.ActiveMissionStem);
            sh_hal_play_campaign_wav(wav_name);
        }

        /* Announce primary mission objective from g_sh.Objectives[] (Briefing_StartObjectiveWalkthrough 0x00416830) */
        const char *obj_desc = "PURGE THE SPACE HULK";
        for (int o = 0; o < SH_MAX_OBJECTIVES; ++o) {
            const ShObjective *obj = &g_sh.Objectives[o];
            if ((obj->Flags & 0x80000000u) == 0) continue;
            switch (obj->Flags & 0x0Fu) {
                case SH_OBJ_AREA:  obj_desc = "OBJ: REACH EXTRACTION ZONE"; break;
                case SH_OBJ_KILL:  obj_desc = "OBJ: EXTERMINATE ALL ALIENS"; break;
                case SH_OBJ_FLAME: obj_desc = "OBJ: CLEANSE TARGET ROOM"; break;
                case SH_OBJ_SURV:  obj_desc = "OBJ: HOLD POSITION / SURVIVE"; break;
                case SH_OBJ_RELIC: obj_desc = "OBJ: RECOVER ARTIFACT"; break;
                case SH_OBJ_POWER: obj_desc = "OBJ: DESTROY POWER CORE"; break;
                case SH_OBJ_EXPL:  obj_desc = "OBJ: DETONATE EXPLOSIVES"; break;
                case SH_OBJ_SWCH:  obj_desc = "OBJ: ACTIVATE CONTROL PANEL"; break;
                case SH_OBJ_SEAL:  obj_desc = "OBJ: SEAL BULKHEADS"; break;
                case SH_OBJ_CAT:   obj_desc = "OBJ: RETRIEVE C.A.T. UNIT"; break;
                case SH_OBJ_CNTCT: obj_desc = "OBJ: MAKE CONTACT / RESCUE"; break;
                default:           break;
            }
            break;
        }
        sh_set_status_msg(obj_desc, 120);
    }

    g_sh.AppScreen = SH_APP_PLAYING;
    return 0;
}

int sh_orig_load_mission_preview(int mission_idx) {
    if (mission_idx < 0 || mission_idx >= SH_MISSION_COUNT) return -1;
    if (g_sh.PreviewLoadedIdx == mission_idx) return 0;

    char rel[128];
    char full_path[512];
    snprintf(rel, sizeof(rel), "MISSIONS/%s.MIS", g_sh_mission_catalog[mission_idx].file_stem);

    ShMissionBinary mis_bin;
    int loaded = 0;
    if (sh_fs_resolve(&g_sh.fs, rel, full_path, sizeof(full_path)) == 0 &&
        sh_mis_load_file(full_path, &mis_bin) == 0) {
        loaded = 1;
    } else if (g_sh.assets.missions_huf_open &&
               (size_t)mission_idx < g_sh.assets.missions_huf.chunk_count) {
        uint8_t tmp[SH_MIS_PC_SIZE];
        size_t out_sz = 0;
        const ShHuffChunk *ch = &g_sh.assets.missions_huf.chunks[mission_idx];
        if (sh_huff_decompress(ch->compressed, ch->compressed_size,
                               tmp, sizeof(tmp), &out_sz) == 0 &&
            sh_mis_parse_pc(tmp, out_sz, &mis_bin) == 0) {
            loaded = 1;
        }
    }
    if (!loaded) return -1;

    Orig_MissionImage img;
    memcpy(&img, mis_bin.raw, sizeof(img));
    g_sh.PreviewLoadedIdx = mission_idx;
    g_sh.PreviewWidth     = (int32_t)img.Header[3];
    g_sh.PreviewHeight    = (int32_t)img.Header[4];
    memcpy(g_sh.PreviewGrid1, img.Grid1, sizeof(g_sh.PreviewGrid1));

    g_sh.PreviewTermCount = 0;
    for (int i = 0; i < SH_MAX_TERMINATORS; ++i) {
        if (img.Terminators[i].Cmn.Flags & 0x80000000u) {
            g_sh.PreviewTermX[g_sh.PreviewTermCount] = img.Terminators[i].Cmn.X >> 16;
            g_sh.PreviewTermY[g_sh.PreviewTermCount] = img.Terminators[i].Cmn.Y >> 16;
            g_sh.PreviewTermCount++;
        }
    }
    g_sh.PreviewEntryCount = 0;
    for (int i = 0; i < SH_MAX_ENTRY_POINTS; ++i) {
        if (img.EntryPoints[i].HulkStd.Flags & 0x80000000u) {
            g_sh.PreviewEntryX[g_sh.PreviewEntryCount] = img.EntryPoints[i].HulkStd.X >> 16;
            g_sh.PreviewEntryY[g_sh.PreviewEntryCount] = img.EntryPoints[i].HulkStd.Y >> 16;
            g_sh.PreviewEntryCount++;
        }
    }
    return 0;
}
