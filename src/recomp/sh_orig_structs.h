/*
 * sh_orig_structs.h – Exact 1:1 Krisalis Engine Structs (HULKW95.EXE & Saturn COFF Rosetta Stone)
 *
 * Every binary-wire 32-bit struct (`Orig_*`) preserves exact byte size and field offsets
 * verified against `HULKW95.EXE` (`0x00460500..0x0047292C`) and `SATURN_HULK.EXE` COFF records
 * (`docs/reverse_engineering/05_saturn_symbols_and_structs.md`), enforced at compile time via
 * `_Static_assert`.
 *
 * Runtime 64-bit-safe engine structs (`Sh*`) mirror every original field 1:1 while using native
 * 64-bit pointers so the recompiled engine runs cleanly under Windows 11 x64 `--high-entropy-va`.
 */

#ifndef SH_ORIG_STRUCTS_H
#define SH_ORIG_STRUCTS_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Original 32-bit pointer slot in HULKW95.EXE / .MIS binary files */
typedef uint32_t sh_ptr32_t;
typedef int32_t  sh_frac16_t; /* 16.16 signed fixed-point (0x10000 = 1.0 tile) */

/* ============================================================================
 * 1. Exact 32-bit Engine Enums (Saturn COFF 0xB1005..0xB1104 & HULKW95.EXE)
 * ============================================================================ */

typedef enum ShFrameRate {
    SH_FR_NORMAL   = 0,
    SH_FR_DOUBLE   = 1,
    SH_FR_STREAMER = 2
} ShFrameRate;

typedef enum ShGameAction {
    SH_GA_NORMAL = 0,
    SH_GA_STOP   = 1,
    SH_GA_QUIT   = 2
} ShGameAction;

typedef enum ShGameMode {
    SH_GM_NORMAL    = 0, /* Live gameplay (CoreSimAndRender 0x00414E20) */
    SH_GM_QUIT_MENU = 1, /* Quit confirmation / turning state (0x00415FE0) */
    SH_GM_DEATH_FX  = 2, /* Terminator death pixelation dissolve (0x004158D0) */
    SH_GM_STREAMING = 3, /* TGV / scripted stream (0x004162B0) */
    SH_GM_NOVIEW    = 4, /* Mission ended / no visor */
    SH_GM_PAUSED    = 5  /* Paused (0x00416150) */
} ShGameMode;

/* ============================================================================
 * 2. Exact 32-bit Binary-Wire Structs (`Orig_*`) – All 55 COFF + PC Structs
 * ============================================================================ */

typedef struct Orig_AllocRem {
    sh_ptr32_t AllocPtr;
    uint32_t   AllocSize;
    sh_ptr32_t AllocNext;
} Orig_AllocRem;

typedef struct Orig_Area {
    uint8_t XPos;
    uint8_t YPos;
    uint8_t XSize;
    uint8_t YSize;
} Orig_Area;

typedef struct Orig_BestMission {
    uint32_t Time;
    uint32_t StealerDeaths;
    uint32_t HybridDeaths;
    uint32_t ChaosDeaths;
    uint32_t MagusDeaths;
    uint32_t PatriarchDeaths;
    uint32_t TerminatorDeaths;
    int32_t  Objects;
    uint32_t Rating;
} Orig_BestMission;

typedef struct Orig_Bitmap {
    sh_ptr32_t bm_Buffer;
    int32_t    bm_Width;
    int32_t    bm_Height;
    int32_t    bm_VerticalOffset;
    int32_t    bm_Flags;
    int32_t    bm_ClipWidth;
    int32_t    bm_ClipHeight;
    int32_t    bm_ClipX;
    int32_t    bm_ClipY;
    int32_t    bm_WatchDogCtr;
    int32_t    bm_SysMalloc;
    int32_t    bm_CEControl;
    int32_t    bm_REGCTL0;
    int32_t    bm_REGCTL1;
    int32_t    bm_REGCTL2;
    int32_t    bm_REGCTL3;
} Orig_Bitmap;

typedef struct Orig_CCB {
    uint32_t   ccb_Flags;
    sh_ptr32_t ccb_NextPtr;
    sh_ptr32_t ccb_SourcePtr;
    sh_ptr32_t ccb_PLUTPtr;
    int32_t    ccb_XPos;
    int32_t    ccb_YPos;
    int32_t    ccb_HDX;
    int32_t    ccb_HDY;
    int32_t    ccb_VDX;
    int32_t    ccb_VDY;
    int32_t    ccb_HDDX;
    int32_t    ccb_HDDY;
    uint32_t   ccb_PIXC;
    uint32_t   ccb_PRE0;
    uint32_t   ccb_PRE1;
    int32_t    ccb_Width;
    int32_t    ccb_Height;
} Orig_CCB;

/* PC HULKW95.EXE in-RAM CCB header (84 B payload inside 92 B "CCB " chunk, DrawCel 0x004338E0) */
typedef struct Orig_PC_CCB {
    sh_frac16_t x0;
    sh_frac16_t y0;
    sh_frac16_t x1;
    sh_frac16_t y1;
    sh_frac16_t x2;
    sh_frac16_t y2;
    sh_frac16_t x3;
    sh_frac16_t y3;
    sh_ptr32_t  plut_ptr;   /* +0x20: 256-byte PLUT or .BRT brightness row pointer */
    sh_ptr32_t  pdat_ptr;   /* +0x24: raw 8-bit indexed pixel buffer */
    uint32_t    reserved0;  /* +0x28 */
    uint32_t    reserved1;  /* +0x2C */
    uint32_t    reserved2;  /* +0x30 */
    uint32_t    flags;      /* +0x34: bit 0x40 = H-flip, blend/translucency flags */
    int32_t     width;      /* +0x38: pixel width */
    uint32_t    width_mask; /* +0x3C: ((width - 1) << 16) | 0xFFFF */
    uint32_t    reserved3;  /* +0x40 */
    int32_t     height;     /* +0x44: pixel height */
    uint32_t    height_mask;/* +0x48 */
    uint32_t    reserved4;  /* +0x4C */
    uint32_t    init_flags; /* +0x50 */
} Orig_PC_CCB;

typedef struct Orig_CharTbl {
    uint16_t addr;
    uint16_t xySize;
    uint16_t mode;
    uint16_t size;
} Orig_CharTbl;

typedef struct Orig_CloseAnim {
    int32_t  X;
    int32_t  Y;
    uint32_t Flags;
} Orig_CloseAnim;

typedef struct Orig_Common {
    uint32_t    Flags;
    sh_frac16_t X;
    sh_frac16_t Y;
    sh_ptr32_t  HulkPtr;
    sh_ptr32_t  DestHulkPtr[3];
} Orig_Common;

typedef struct Orig_ControlPadEventData {
    uint32_t cped_ButtonBits;
} Orig_ControlPadEventData;

typedef struct Orig_DosTime {
    uint8_t Hour;
    uint8_t Minute;
    uint8_t Second;
    uint8_t HSecond;
} Orig_DosTime;

typedef struct Orig_Element {
    uint16_t ToSprite;
    int16_t  X;
    int16_t  Y;
    uint16_t Flags;
    uint16_t Next;
} Orig_Element;

typedef struct Orig_HulkStd {
    uint32_t    Flags;
    sh_frac16_t X;
    sh_frac16_t Y;
    sh_ptr32_t  HulkPtr;
} Orig_HulkStd;

typedef struct Orig_EntryPoint {
    Orig_HulkStd HulkStd;
    int32_t      obj_weight;
    int32_t      term_weight;
    int32_t      overall_weight;
} Orig_EntryPoint;

typedef struct Orig_FontDescriptor {
    uint32_t   fd_fontFlags;
    uint32_t   fd_charHeight;
    uint32_t   fd_charWidth;
    uint32_t   fd_bitsPerPixel;
    uint32_t   fd_firstChar;
    uint32_t   fd_lastChar;
    uint32_t   fd_charExtra;
    uint32_t   fd_ascent;
    uint32_t   fd_descent;
    uint32_t   fd_leading;
    uint32_t   fd_reserved[4];
    sh_ptr32_t fd_userData;
    sh_ptr32_t fd_fontHeader;
    sh_ptr32_t fd_charInfo;
    sh_ptr32_t fd_charData;
} Orig_FontDescriptor;

typedef struct Orig_Frame {
    uint16_t FirstElement;
    uint8_t  SWidth;
    uint8_t  SHeight;
    uint8_t  FX;
    uint8_t  Flags;
    uint16_t Next;
} Orig_Frame;

typedef struct Orig_GrafCon {
    uint16_t rgb0;
    uint16_t pad0;
    uint32_t x;
    uint32_t y;
} Orig_GrafCon;

typedef struct Orig_HL {
    uint8_t HByte;
    uint8_t LByte;
} Orig_HL;

typedef struct Orig_HulkArea {
    sh_frac16_t XPos;
    sh_frac16_t YPos;
    sh_frac16_t XSize;
    sh_frac16_t YSize;
} Orig_HulkArea;

typedef struct Orig_HulkDoor {
    Orig_Common Cmn;
    uint32_t    Requestor;
    int32_t     DeathCount;
} Orig_HulkDoor;

typedef struct Orig_HulkNode {
    sh_ptr32_t HulkPtr;
    int32_t    Danger;
    int32_t    LocalDanger;
    int32_t    LocalDistOnly;
    uint8_t    NumPaths[4];
    uint8_t    TotalPaths;
    uint8_t    ExtraPaths;
    uint8_t    X;
    uint8_t    Y;
    uint8_t    Flags;
    uint8_t    EntryDir;
    uint16_t   pad0;
    uint32_t   FastPathFlags;
    sh_ptr32_t From;
    sh_ptr32_t PathPtr;
    sh_ptr32_t PathToFollow;
} Orig_HulkNode;

typedef struct Orig_HulkPath {
    sh_ptr32_t NodePtr;
    int32_t    Distance;
    int32_t    DistOnly;
    int32_t    Danger;
    int32_t    EntryDir;
    int32_t    XDist;
    int32_t    YDist;
} Orig_HulkPath;

typedef struct Orig_IOBuf {
    sh_ptr32_t iob_Buffer;
    int32_t    iob_Len;
} Orig_IOBuf;

typedef struct Orig_IOInfo {
    uint8_t    ioi_Command;
    uint8_t    ioi_Flags;
    uint8_t    ioi_Unit;
    uint8_t    ioi_Flags2;
    uint32_t   ioi_CmdOptions;
    uint32_t   ioi_User;
    int32_t    ioi_Offset;
    Orig_IOBuf ioi_Send;
    Orig_IOBuf ioi_Recv;
} Orig_IOInfo;

typedef struct Orig_LoadFiles {
    uint8_t    FName[28];
    sh_ptr32_t Start;
    sh_ptr32_t SEnd;
    uint32_t   SLength;
    uint16_t   Flags;
    uint16_t   Spare;
} Orig_LoadFiles;

typedef struct Orig_mmv3m33d {
    sh_ptr32_t dest;
    sh_ptr32_t src;
    sh_ptr32_t mat;
    int32_t    n;
    uint32_t   count;
} Orig_mmv3m33d;

typedef struct Orig_MouseBuffer {
    int16_t    MouseX;
    int16_t    MouseY;
    int16_t    MouseWidth;
    int16_t    MouseHeight;
    sh_ptr32_t Buffer;
    uint32_t   MemOffset;
} Orig_MouseBuffer;

typedef struct Orig_MouseData {
    int16_t    MouseX;
    int16_t    MouseY;
    int16_t    MouseWidth;
    int16_t    MouseHeight;
    sh_ptr32_t Buffer;
    int16_t    MouseBufferWidth;
    int16_t    pad0;
} Orig_MouseData;

typedef union Orig_MultiPtr {
    sh_ptr32_t AsByte;
    sh_ptr32_t AsWord;
    sh_ptr32_t AsLong;
} Orig_MultiPtr;

typedef struct Orig_Music {
    uint8_t  Name[14];
    uint16_t pad0;
    uint32_t Segs;
    uint32_t Data;
    uint32_t DOffset;
    uint32_t DLength;
    uint8_t  Pri;
    uint8_t  Flags;
    uint16_t pad1;
} Orig_Music;

typedef struct Orig_ShortTerm {
    sh_frac16_t X;
    sh_frac16_t Y;
    uint8_t     Flags;
    uint8_t     RightAmmo;
    uint8_t     RightReLoads;
    uint8_t     LeftAmmo;
    uint8_t     LeftReLoads;
    uint8_t     HeldType;
    uint8_t     HeldFlags;
    uint8_t     Name;
    int32_t     Kills;
    int32_t     Attrition;
    int32_t     Combat;
} Orig_ShortTerm;

typedef struct Orig_ShortObjective {
    uint32_t Flags;
    uint32_t ObjFlags;
} Orig_ShortObjective;

typedef struct Orig_NVRAMData {
    Orig_ShortTerm Terminators[10];
    uint32_t       DeadNames;
    uint8_t        MissionNum;
    uint8_t        PlayerNum;
    uint8_t        PlayerName;
    uint8_t        Sergeant;
    uint32_t       CheatFlags;
    uint32_t       XVolume_SFX;
    uint32_t       XVolume_MUS;
    uint32_t       XVolume_SPC;
    uint32_t       XVolume_STE;
    uint32_t       XDifficulty;
    uint32_t       CheckSum;
} Orig_NVRAMData;

typedef struct Orig_DataTransfer {
    Orig_NVRAMData      Save;
    Orig_ShortObjective Objectives[12];
    uint32_t            StealerDeaths;
    uint32_t            HybridDeaths;
    uint32_t            ChaosDeaths;
    uint32_t            MagusDeaths;
    uint32_t            PatriarchDeaths;
    uint32_t            TerminatorDeaths;
    uint32_t            GameEndType;
    uint32_t            GameEndTime;
    char                Command[64];
    uint32_t            CheatFlags;
} Orig_DataTransfer;

typedef struct Orig_Object {
    Orig_Common Cmn;
    int32_t     Height;
    uint8_t     GraphicNum;
    uint8_t     Type;
    uint16_t    pad0;
    uint32_t    EffectSerialNum;
} Orig_Object;

typedef struct Orig_Objective {
    uint32_t      Flags;
    uint32_t      ObjFlags;
    sh_ptr32_t    SoundFile;
    Orig_HulkArea HulkArea;
} Orig_Objective;

typedef struct Orig_pd_set {
    uint32_t pds_bits[1];
} Orig_pd_set;

typedef struct Orig_PolyPoint {
    int32_t  AX;
    int32_t  AY;
    int32_t  BX;
    int32_t  BY;
    int32_t  CX;
    int32_t  CY;
    int32_t  DX;
    int32_t  DY;
    uint16_t Reori;
    uint16_t Block;
    int32_t  AShade;
    int32_t  BShade;
    int32_t  CShade;
    int32_t  DShade;
} Orig_PolyPoint;

typedef struct Orig_Rectangle {
    sh_ptr32_t LinkPtr;
    Orig_Area  Area;
} Orig_Rectangle;

typedef struct Orig_RectLink {
    sh_ptr32_t RectPtr;
    Orig_Area  Area;
} Orig_RectLink;

typedef struct Orig_SampleInfo {
    int16_t PeepNo;
    int16_t SampleNo;
} Orig_SampleInfo;

typedef struct Orig_ScaleSprite {
    sh_ptr32_t DataPtr;
    uint8_t    Width;
    uint8_t    Height;
    uint8_t    ColorInfo;
    uint8_t    AnimCount;
    uint8_t    AnimDelay;
    uint8_t    Class;
    uint16_t   CacheElem;
} Orig_ScaleSprite;

typedef struct Orig_ScreenContext {
    int32_t    sc_ScreenGroup;
    uint32_t   sc_DisplayType;
    uint32_t   sc_NumScreens;
    uint32_t   sc_CurrentScreen;
    int32_t    sc_ScreenItems[6];
    int32_t    sc_BitmapItems[6];
    sh_ptr32_t sc_Bitmaps[6];
    uint32_t   sc_NumBitmapPages;
    uint32_t   sc_NumBitmapBytes;
    uint32_t   sc_BitmapBank;
    uint32_t   sc_BitmapWidth;
    uint32_t   sc_BitmapHeight;
} Orig_ScreenContext;

typedef struct Orig_SillyText {
    int32_t    xpos;
    sh_ptr32_t str;
} Orig_SillyText;

typedef struct Orig_SillyMenu {
    uint32_t       num;
    uint32_t       curselect;
    sh_ptr32_t     onplut;
    sh_ptr32_t     offplut;
    sh_ptr32_t     row;
    Orig_SillyText txt[4];
} Orig_SillyMenu;

typedef struct Orig_SlotData {
    uint8_t MYfree;
    uint8_t num;
    char    name[8];
} Orig_SlotData;

typedef struct Orig_Sound {
    uint8_t  Name[14];
    uint16_t pad0;
    uint32_t Segs;
    uint32_t Data;
    uint32_t DOffset;
    uint32_t DLength;
    uint8_t  Pri;
    uint8_t  Flags;
    uint16_t pad1;
} Orig_Sound;

typedef struct Orig_Stealer {
    Orig_Common  Cmn;
    sh_ptr32_t   AI_Terminator;
    int32_t      FrameNum;
    int32_t      AI_Count;
    int32_t      BlipSize;
    uint32_t     AI_Flags;
    int32_t      GraphicNum;
    sh_ptr32_t   AI_TargPtr;
    int32_t      AI_Energy;
    int32_t      Aggression;
    uint8_t      PathCount;
    uint8_t      LastCommand;
    uint8_t      StepCount;
    uint8_t      StepsRetry;
    Orig_HulkStd Target;
    int32_t      Height;
    sh_ptr32_t   JumpPtr;
    int32_t      LastMoveHit;
    sh_ptr32_t   WaitHulkPtr;
    uint8_t      WaitCount;
    int8_t       TargetNum;
    uint8_t      WaitReason;
    uint8_t      Spare2;
} Orig_Stealer;

typedef struct Orig_stmobj {
    sh_ptr32_t grp;
    sh_ptr32_t alias;
    sh_ptr32_t sfadlst;
    sh_ptr32_t fltlst;
    sh_ptr32_t gfs;
    sh_ptr32_t flow;
    sh_ptr32_t trfunc;
    sh_ptr32_t obj;
    sh_ptr32_t trsrc;
    int32_t    adlt;
    int32_t    trfad;
    uint8_t    atr;
    uint8_t    svrstat;
    uint16_t   pad0;
} Orig_stmobj;

typedef struct Orig_TagArg {
    uint32_t   ta_Tag;
    sh_ptr32_t ta_Arg;
} Orig_TagArg;

typedef struct Orig_Terminator {
    Orig_Common  Cmn;              /* +0x00 */
    uint32_t     LOSMask;          /* +0x1C */
    int32_t      RightWeapon;      /* +0x20 */
    int32_t      LeftWeapon;       /* +0x24 */
    uint32_t     ExtraFlags;       /* +0x28 */
    int32_t      HeldIcon;         /* +0x2C */
    uint8_t      FrameNum;         /* +0x30 */
    uint8_t      GraphicNum;       /* +0x31 */
    uint8_t      Name;             /* +0x32 */
    uint8_t      CAFrameNum;       /* +0x33 */
    int32_t      PreferedDir;      /* +0x34 */
    int32_t      RightAmmo;        /* +0x38 */
    int32_t      LeftAmmo;         /* +0x3C */
    int32_t      JamCount;         /* +0x40 */
    int32_t      SustainFire;      /* +0x44 */
    int32_t      ScriptNum;        /* +0x48 */
    sh_ptr32_t   StealerPtr;       /* +0x4C */
    int32_t      Kills;            /* +0x50 */
    sh_ptr32_t   CloseArrayPtr;    /* +0x54 */
    int32_t      LeftFired;        /* +0x58 */
    int32_t      RightFired;       /* +0x5C */
    int32_t      Attrition;        /* +0x60 */
    int32_t      Combat;           /* +0x64 */
    int32_t      LeftReLoads;      /* +0x68 */
    int32_t      RightReLoads;     /* +0x6C */
    int32_t      Reloading;        /* +0x70 */
    int32_t      ImMovingToX;      /* +0x74 */
    int32_t      ImMovingToY;      /* +0x78 */
    int32_t      ImMovingFromX;    /* +0x7C */
    int32_t      ImMovingFromY;    /* +0x80 */
    uint8_t      ImMovingPriority; /* +0x84 */
    uint8_t      ImMovingRetries;  /* +0x85 */
    uint8_t      Num;              /* +0x86 */
    uint8_t      StepCount;        /* +0x87 */
    uint8_t      StepsRetry;       /* +0x88 */
    uint8_t      FireWait;         /* +0x89 */
    uint16_t     pad0;             /* +0x8A */
    int32_t      MoveDir;          /* +0x8C */
    Orig_HulkStd Target;           /* +0x90 */
    uint32_t     HitTerm;          /* +0xA0 */
    int32_t      NamePosX;         /* +0xA4 */
    int32_t      NamePosY;         /* +0xA8 */
    int32_t      NamePixLen;       /* +0xAC */
    int32_t      Height;           /* +0xB0 */
    uint8_t      FiredCount;       /* +0xB4 */
    uint8_t      Voice;            /* +0xB5 */
    uint8_t      LastMoveHit;      /* +0xB6 */
    uint8_t      Spare3;           /* +0xB7 */
} Orig_Terminator;

typedef struct Orig_TerminatorScript {
    uint8_t    Group;
    uint8_t    Priority;
    uint8_t    Flags;
    uint8_t    ObjectRequired;
    sh_ptr32_t OrderPtr;
} Orig_TerminatorScript;

/* 16-byte pre-scripted order command in 10 x 800 B order buffers (0x0046F838..0x00471777) */
typedef struct Orig_Order {
    uint32_t    Flags;
    sh_frac16_t X;
    sh_frac16_t Y;
    uint32_t    Param;
} Orig_Order;

/* 52-byte Flame instance in HULKW95.EXE (0x0045C190..0x0045C7A7, 30 slots, Handle_Flames 0x0040C550) */
typedef struct Orig_Flame {
    Orig_Common Cmn;
    uint32_t    Duration;
    uint32_t    SpreadTimer;
    uint32_t    OwnerIdx;
    uint32_t    Frame;
    uint32_t    Flags2;
    uint8_t     Intensity;
    uint8_t     Radius;
    uint8_t     FadeCount; /* +0x32 checked at 0x0040C572 */
    uint8_t     Pad;
} Orig_Flame;

typedef struct Orig_TextCel {
    sh_ptr32_t tc_CCB;
    sh_ptr32_t tc_userData;
    sh_ptr32_t tc_fontDesc;
    int32_t    tc_fontAdjustSpacing;
    int32_t    tc_fontAdjustLeading;
    uint32_t   tc_formatFlags;
    sh_ptr32_t tc_formatBuffer;
    uint32_t   tc_formatBufferSize;
    int32_t    tc_XPosInCel;
    int32_t    tc_YPosInCel;
    int32_t    tc_leftMargin;
    int32_t    tc_topMargin;
    int32_t    tc_penNumber;
    int32_t    tc_celRowBytes;
    uint32_t   tc_bgColor;
    uint32_t   tc_fgColor[4];
    uint32_t   tc_tabStops[16];
} Orig_TextCel;

typedef struct Orig_timeval {
    int32_t tv_sec;
    int32_t tv_usec;
} Orig_timeval;

typedef struct Orig_TMapCoords {
    int16_t TlX;
    int16_t TlY;
    int16_t TrX;
    int16_t TrY;
    int16_t BrX;
    int16_t BrY;
    int16_t BlX;
    int16_t BlY;
} Orig_TMapCoords;

typedef struct Orig_XAFile {
    uint32_t startpos;
    uint32_t size;
    char     name[12];
} Orig_XAFile;

/* Multi-part articulated sprite definitions (Construct_Object, Saturn Wall.c / HULKW95.EXE) */
typedef struct Orig_single_part {
    int32_t part_num;
    int32_t x_off;
    int32_t y_off;
    int32_t z_off;
    int32_t flags;
} Orig_single_part;

typedef struct Orig_Part_Layout {
    int32_t          num_parts;
    Orig_single_part parts[12];
} Orig_Part_Layout;

/* Complete 74,796-byte (0x1242C) HULKW95.EXE .MIS binary image (`0x00460500..0x0047292C`) */
typedef struct Orig_MissionImage {
    uint32_t              Header[6];                 /* +0x00000: [0]=ambient, [1]=marine, [2]=stealer, [3]=W, [4]=H, [5]=0 */
    uint32_t              Grid1[7500];               /* +0x00018: 30,000 B */
    uint32_t              Grid2[7500];               /* +0x07548: 30,000 B */
    Orig_HulkDoor         Doors[41];                 /* +0x0EA78: 41 x 36 = 1,476 B (+4 B pad = 1,480 B) */
    uint32_t              DoorsPad;                  /* +0x0F03C */
    Orig_EntryPoint       EntryPoints[15];           /* +0x0F040: 15 x 28 = 420 B (+4 B pad = 424 B) */
    uint32_t              EntryPointsPad;            /* +0x0F1E4 */
    Orig_Objective        Objectives[12];            /* +0x0F1E8: 12 x 28 = 336 B */
    Orig_Order            OrderScripts[10][50];      /* +0x0F338: 10 x 800 = 8,000 B */
    Orig_TerminatorScript Scripts[10];               /* +0x11278: 10 x 8 = 80 B */
    uint32_t              SpawnParams[6];            /* +0x112C8: 24 B (0x004717C8..0x004717DF) */
    Orig_Stealer          Stealers[20];              /* +0x112E0: 20 x 104 = 2,080 B */
    uint8_t               SquadHeaderFlags[8];       /* +0x11B00: 8 B (0x00472000..0x00472007) */
    Orig_Terminator       Terminators[10];           /* +0x11B08: 10 x 184 = 1,840 B */
    uint32_t              ObjectHeader[2];           /* +0x12238: 8 B */
    Orig_Object           Objects[10];               /* +0x12240: 10 x 40 = 400 B */
    uint32_t              ReinforceFlags[2];         /* +0x123D0: 8 B */
    sh_frac16_t           BlipCoords[16];            /* +0x123D8: 64 B */
    uint32_t              FreezeTimeCap;             /* +0x12418 */
    uint32_t              TailReserved;              /* +0x1241C */
    uint32_t              WallsetId;                 /* +0x12420 (1..16) */
    uint32_t              LightingScale;             /* +0x12424 */
    uint32_t              MissionFlags;              /* +0x12428 */
} Orig_MissionImage;

/* ============================================================================
 * 3. Compile-Time Exact Size & Offset Verification (`_Static_assert`)
 * ============================================================================ */

_Static_assert(sizeof(Orig_AllocRem)            == 12,    "AllocRem size mismatch");
_Static_assert(sizeof(Orig_Area)                == 4,     "Area size mismatch");
_Static_assert(sizeof(Orig_BestMission)         == 36,    "BestMission size mismatch");
_Static_assert(sizeof(Orig_Bitmap)              == 64,    "Bitmap size mismatch");
_Static_assert(sizeof(Orig_CCB)                 == 68,    "CCB size mismatch");
_Static_assert(sizeof(Orig_PC_CCB)              == 84,    "PC_CCB size mismatch");
_Static_assert(sizeof(Orig_CharTbl)             == 8,     "CharTbl size mismatch");
_Static_assert(sizeof(Orig_CloseAnim)           == 12,    "CloseAnim size mismatch");
_Static_assert(sizeof(Orig_Common)              == 28,    "Common size mismatch");
_Static_assert(sizeof(Orig_ControlPadEventData) == 4,     "ControlPadEventData size mismatch");
_Static_assert(sizeof(Orig_DataTransfer)        == 512,   "DataTransfer size mismatch");
_Static_assert(sizeof(Orig_DosTime)             == 4,     "DosTime size mismatch");
_Static_assert(sizeof(Orig_Element)             == 10,    "Element size mismatch");
_Static_assert(sizeof(Orig_EntryPoint)          == 28,    "EntryPoint size mismatch");
_Static_assert(sizeof(Orig_FontDescriptor)      == 72,    "FontDescriptor size mismatch");
_Static_assert(sizeof(Orig_Frame)               == 8,     "Frame size mismatch");
_Static_assert(sizeof(Orig_GrafCon)             == 12,    "GrafCon size mismatch");
_Static_assert(sizeof(Orig_HL)                  == 2,     "HL size mismatch");
_Static_assert(sizeof(Orig_HulkArea)            == 16,    "HulkArea size mismatch");
_Static_assert(sizeof(Orig_HulkDoor)            == 36,    "HulkDoor size mismatch");
_Static_assert(sizeof(Orig_HulkNode)            == 44,    "HulkNode size mismatch");
_Static_assert(sizeof(Orig_HulkPath)            == 28,    "HulkPath size mismatch");
_Static_assert(sizeof(Orig_HulkStd)             == 16,    "HulkStd size mismatch");
_Static_assert(sizeof(Orig_IOBuf)               == 8,     "IOBuf size mismatch");
_Static_assert(sizeof(Orig_IOInfo)              == 32,    "IOInfo size mismatch");
_Static_assert(sizeof(Orig_LoadFiles)           == 44,    "LoadFiles size mismatch");
_Static_assert(sizeof(Orig_mmv3m33d)            == 20,    "mmv3m33d size mismatch");
_Static_assert(sizeof(Orig_MouseBuffer)         == 16,    "MouseBuffer size mismatch");
_Static_assert(sizeof(Orig_MouseData)           == 16,    "MouseData size mismatch");
_Static_assert(sizeof(Orig_MultiPtr)            == 4,     "MultiPtr size mismatch");
_Static_assert(sizeof(Orig_Music)               == 36,    "Music size mismatch");
_Static_assert(sizeof(Orig_NVRAMData)           == 316,   "NVRAMData size mismatch");
_Static_assert(sizeof(Orig_Object)              == 40,    "Object size mismatch");
_Static_assert(sizeof(Orig_Objective)           == 28,    "Objective size mismatch");
_Static_assert(sizeof(Orig_pd_set)              == 4,     "pd_set size mismatch");
_Static_assert(sizeof(Orig_PolyPoint)           == 52,    "PolyPoint size mismatch");
_Static_assert(sizeof(Orig_Rectangle)           == 8,     "Rectangle size mismatch");
_Static_assert(sizeof(Orig_RectLink)            == 8,     "RectLink size mismatch");
_Static_assert(sizeof(Orig_SampleInfo)          == 4,     "SampleInfo size mismatch");
_Static_assert(sizeof(Orig_ScaleSprite)         == 12,    "ScaleSprite size mismatch");
_Static_assert(sizeof(Orig_ScreenContext)       == 108,   "ScreenContext size mismatch");
_Static_assert(sizeof(Orig_ShortObjective)      == 8,     "ShortObjective size mismatch");
_Static_assert(sizeof(Orig_ShortTerm)           == 28,    "ShortTerm size mismatch");
_Static_assert(sizeof(Orig_SillyMenu)           == 52,    "SillyMenu size mismatch");
_Static_assert(sizeof(Orig_SillyText)           == 8,     "SillyText size mismatch");
_Static_assert(sizeof(Orig_SlotData)            == 10,    "SlotData size mismatch");
_Static_assert(sizeof(Orig_Sound)               == 36,    "Sound size mismatch");
_Static_assert(sizeof(Orig_Stealer)             == 104,   "Stealer size mismatch");
_Static_assert(sizeof(Orig_stmobj)              == 48,    "stmobj size mismatch");
_Static_assert(sizeof(Orig_TagArg)              == 8,     "TagArg size mismatch");
_Static_assert(sizeof(Orig_Terminator)          == 184,   "Terminator size mismatch");
_Static_assert(sizeof(Orig_TerminatorScript)    == 8,     "TerminatorScript size mismatch");
_Static_assert(sizeof(Orig_Order)               == 16,    "Order size mismatch");
_Static_assert(sizeof(Orig_Flame)               == 52,    "Flame size mismatch");
_Static_assert(sizeof(Orig_TextCel)             == 140,   "TextCel size mismatch");
_Static_assert(sizeof(Orig_timeval)             == 8,     "timeval size mismatch");
_Static_assert(sizeof(Orig_TMapCoords)          == 16,    "TMapCoords size mismatch");
_Static_assert(sizeof(Orig_XAFile)              == 20,    "XAFile size mismatch");
_Static_assert(sizeof(Orig_MissionImage)        == 74796, "MissionImage must be exactly 0x1242C bytes");

/* Critical HULKW95.EXE field offset checks */
_Static_assert(offsetof(Orig_Terminator, ExtraFlags)  == 0x28, "Terminator.ExtraFlags offset");
_Static_assert(offsetof(Orig_Terminator, FrameNum)    == 0x30, "Terminator.FrameNum offset");
_Static_assert(offsetof(Orig_Terminator, Name)        == 0x32, "Terminator.Name offset");
_Static_assert(offsetof(Orig_Terminator, JamCount)    == 0x40, "Terminator.JamCount offset");
_Static_assert(offsetof(Orig_Terminator, ScriptNum)   == 0x48, "Terminator.ScriptNum offset");
_Static_assert(offsetof(Orig_Terminator, Reloading)   == 0x70, "Terminator.Reloading offset");
_Static_assert(offsetof(Orig_Terminator, Num)         == 0x86, "Terminator.Num offset");
_Static_assert(offsetof(Orig_Terminator, MoveDir)     == 0x8C, "Terminator.MoveDir offset");
_Static_assert(offsetof(Orig_Terminator, Target)      == 0x90, "Terminator.Target offset");
_Static_assert(offsetof(Orig_Terminator, NamePixLen)  == 0xAC, "Terminator.NamePixLen offset");
_Static_assert(offsetof(Orig_Terminator, Voice)       == 0xB5, "Terminator.Voice offset");

_Static_assert(offsetof(Orig_Stealer, AI_Terminator)  == 0x1C, "Stealer.AI_Terminator offset");
_Static_assert(offsetof(Orig_Stealer, AI_Flags)       == 0x2C, "Stealer.AI_Flags offset");
_Static_assert(offsetof(Orig_Stealer, Target)         == 0x44, "Stealer.Target offset");
_Static_assert(offsetof(Orig_Stealer, WaitHulkPtr)    == 0x60, "Stealer.WaitHulkPtr offset");
_Static_assert(offsetof(Orig_Stealer, WaitCount)      == 0x64, "Stealer.WaitCount offset");
_Static_assert(offsetof(Orig_Stealer, TargetNum)      == 0x65, "Stealer.TargetNum offset");
_Static_assert(offsetof(Orig_Stealer, WaitReason)     == 0x66, "Stealer.WaitReason offset");

_Static_assert(offsetof(Orig_MissionImage, Grid1)       == 0x00018, "MissionImage.Grid1 offset");
_Static_assert(offsetof(Orig_MissionImage, Grid2)       == 0x07548, "MissionImage.Grid2 offset");
_Static_assert(offsetof(Orig_MissionImage, Doors)       == 0x0EA78, "MissionImage.Doors offset");
_Static_assert(offsetof(Orig_MissionImage, EntryPoints) == 0x0F040, "MissionImage.EntryPoints offset");
_Static_assert(offsetof(Orig_MissionImage, Objectives)  == 0x0F1E8, "MissionImage.Objectives offset");
_Static_assert(offsetof(Orig_MissionImage, OrderScripts)== 0x0F338, "MissionImage.OrderScripts offset");
_Static_assert(offsetof(Orig_MissionImage, Scripts)     == 0x11278, "MissionImage.Scripts offset");
_Static_assert(offsetof(Orig_MissionImage, SpawnParams) == 0x112C8, "MissionImage.SpawnParams offset");
_Static_assert(offsetof(Orig_MissionImage, Stealers)    == 0x112E0, "MissionImage.Stealers offset");
_Static_assert(offsetof(Orig_MissionImage, Terminators) == 0x11B08, "MissionImage.Terminators offset");
_Static_assert(offsetof(Orig_MissionImage, Objects)     == 0x12240, "MissionImage.Objects offset");
_Static_assert(offsetof(Orig_MissionImage, WallsetId)   == 0x12420, "MissionImage.WallsetId offset");
_Static_assert(offsetof(Orig_MissionImage, MissionFlags)== 0x12428, "MissionImage.MissionFlags offset");

/* ============================================================================
 * 4. Native 64-bit Pointer-Safe Runtime Structs (`Sh*`)
 * ============================================================================ */

struct ShTerminator;
struct ShStealer;
struct ShHulkNode;
struct ShHulkPath;

typedef struct ShCommon {
    uint32_t    Flags;
    sh_frac16_t X;
    sh_frac16_t Y;
    uint32_t   *HulkPtr;
    uint32_t   *DestHulkPtr[3];
} ShCommon;

typedef struct ShHulkStd {
    uint32_t    Flags;
    sh_frac16_t X;
    sh_frac16_t Y;
    uint32_t   *HulkPtr;
} ShHulkStd;

typedef struct ShHulkDoor {
    ShCommon Cmn;
    uint32_t Requestor;
    int32_t  DeathCount;
} ShHulkDoor;

typedef struct ShEntryPoint {
    ShHulkStd HulkStd;
    int32_t   obj_weight;
    int32_t   term_weight;
    int32_t   overall_weight;
} ShEntryPoint;

typedef struct ShObjective {
    uint32_t      Flags;
    uint32_t      ObjFlags;
    const char   *SoundFile;
    Orig_HulkArea HulkArea;
} ShObjective;

typedef struct ShObject {
    ShCommon Cmn;
    int32_t  Height;
    uint8_t  GraphicNum;
    uint8_t  Type;
    uint32_t EffectSerialNum;
} ShObject;

typedef struct ShTerminatorScript {
    uint8_t     Group;
    uint8_t     Priority;
    uint8_t     Flags;
    uint8_t     ObjectRequired;
    Orig_Order *OrderPtr;
} ShTerminatorScript;

typedef struct ShCloseAnim {
    int32_t  X;
    int32_t  Y;
    uint32_t Flags;
} ShCloseAnim;

typedef struct ShTerminator {
    ShCommon             Cmn;
    uint32_t             LOSMask;
    int32_t              RightWeapon;
    int32_t              LeftWeapon;
    uint32_t             ExtraFlags;
    int32_t              HeldIcon;
    uint8_t              FrameNum;
    uint8_t              GraphicNum;
    uint8_t              Name;
    uint8_t              CAFrameNum;
    int32_t              PreferedDir;
    int32_t              RightAmmo;
    int32_t              LeftAmmo;
    int32_t              JamCount;
    int32_t              SustainFire;
    int32_t              ScriptNum;
    struct ShStealer    *StealerPtr;
    int32_t              Kills;
    const ShCloseAnim  **CloseArrayPtr;
    int32_t              LeftFired;
    int32_t              RightFired;
    int32_t              Attrition;
    int32_t              Combat;
    int32_t              LeftReLoads;
    int32_t              RightReLoads;
    int32_t              Reloading;
    int32_t              ImMovingToX;
    int32_t              ImMovingToY;
    int32_t              ImMovingFromX;
    int32_t              ImMovingFromY;
    uint8_t              ImMovingPriority;
    uint8_t              ImMovingRetries;
    uint8_t              Num;
    uint8_t              StepCount;
    uint8_t              StepsRetry;
    uint8_t              FireWait;
    int32_t              MoveDir;
    ShHulkStd            Target;
    uint32_t             HitTerm;
    int32_t              NamePosX;
    int32_t              NamePosY;
    int32_t              NamePixLen;
    int32_t              Height;
    uint8_t              FiredCount;
    uint8_t              Voice;
    uint8_t              LastMoveHit;
    uint8_t              Spare3;
    /* Runtime standing/player order queue (up to 5 slots per Terminator) */
    Orig_Order           Orders[5];
    int32_t              OrderCount;
    int32_t              OrderIndex;
    int32_t              TurnAnimTicks;
    int32_t              TurnStartAngle;
    int32_t              TurnTargetAngle;
    int32_t              MuzzleFlashTicks;
    int32_t              HitFlashTicks;
    int32_t              CloseCombatTicks;
    int32_t              ParryWindowTicks;
    int32_t              ParrySuccessTicks;
} ShTerminator;

typedef struct ShStealer {
    ShCommon             Cmn;
    struct ShTerminator *AI_Terminator;
    int32_t              FrameNum;
    int32_t              AI_Count;
    int32_t              BlipSize;
    uint32_t             AI_Flags;
    int32_t              GraphicNum;
    uint32_t            *AI_TargPtr;
    int32_t              AI_Energy;
    int32_t              Aggression;
    uint8_t              PathCount;
    uint8_t              LastCommand;
    uint8_t              StepCount;
    uint8_t              StepsRetry;
    ShHulkStd            Target;
    int32_t              Height;
    void                *JumpPtr;
    int32_t              LastMoveHit;
    uint32_t            *WaitHulkPtr;
    uint8_t              WaitCount;
    int8_t               TargetNum;
    uint8_t              WaitReason;
    uint8_t              Spare2;
    /* Runtime attack/animation helpers */
    int32_t              AttackCooldown;
    int32_t              CloseWindupTicks;
    int32_t              HitFlashTicks;
    int32_t              SpawnEntryIdx;
} ShStealer;

typedef struct ShFlame {
    ShCommon Cmn;
    uint32_t Duration;
    uint32_t SpreadTimer;
    uint32_t OwnerIdx;
    uint32_t Frame;
    uint32_t Flags2;
    uint8_t  Intensity;
    uint8_t  Radius;
    uint8_t  FadeCount;
} ShFlame;

typedef struct ShHulkNode {
    uint32_t          *HulkPtr;
    int32_t            Danger;
    int32_t            LocalDanger;
    int32_t            LocalDistOnly;
    uint8_t            NumPaths[4];
    uint8_t            TotalPaths;
    uint8_t            ExtraPaths;
    uint8_t            X;
    uint8_t            Y;
    uint8_t            Flags;
    uint8_t            EntryDir;
    uint32_t           FastPathFlags;
    struct ShHulkNode *From;
    struct ShHulkPath *PathPtr;
    struct ShHulkPath *PathToFollow;
} ShHulkNode;

typedef struct ShHulkPath {
    struct ShHulkNode *NodePtr;
    int32_t            Distance;
    int32_t            DistOnly;
    int32_t            Danger;
    int32_t            EntryDir;
    int32_t            XDist;
    int32_t            YDist;
} ShHulkPath;

/* Runtime 64-bit PC CCB equivalent of Orig_PC_CCB (DrawCel 0x004338E0) */
typedef struct ShPcCcb {
    sh_frac16_t    x0, y0;
    sh_frac16_t    x1, y1;
    sh_frac16_t    x2, y2;
    sh_frac16_t    x3, y3;
    const uint8_t *plut_ptr;
    const uint8_t *pdat_ptr;
    uint32_t       flags;
    int32_t        width;
    int32_t        height;
} ShPcCcb;

#ifdef __cplusplus
}
#endif

#endif /* SH_ORIG_STRUCTS_H */
