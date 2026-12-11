# HULKW95.EXE `.data` Static Tables & `.bss` Globals Atlas

Exhaustive map of static `.data` tables (with exact PE raw file offsets for direct Python extraction) and all **1,018 `.rdata`/`.data`/`.bss` globals** verified across the 1,123-function Ghidra audit.

## 1. Core Static `.data` Tables (Extraction-Ready)

| VA | PE Raw Offset | Table Name | Layout / Size | Verified Purpose |
| :--- | :--- | :--- | :--- | :--- |
| `0x0045A328` | `0x057B28` | `Tact_WaypointNodes[5]` | `5 x 16B (80B)` | Active tactical preview waypoint slots manipulated by 0x00402B20 / 0x00403660. |
| `0x0045A428` | `0x057C28` | `Tact_Widgets[31]` | `31 x 20B (620B)` | Tactical Operations 320x240 UI widget/button table {x, y, icon, flags, param, lclick, rclick}; order slots 1..5 at (260, 22..78). |
| `0x0045AEB0` | `0x0586B0` | `CorpseJitterX[16] / CorpseJitterY[16]` | `2 x 16 x 4B` | Sub-tile X/Y scatter offsets for multi-corpse & blood-pool sprites in Draw_Hulk (0x0042CDE0). |
| `0x0045B430` | `0x058C30` | `ObjectTypeTable[12]` | `12 x 28B (336B)` | Object metadata per type (flags, tick callback ptr 0x00409A30/0x00409A60/0x00409BC0, collision radius, scanner icon). |
| `0x0045BBF0` | `0x0593F0` | `TileFlames[60]` | `60 x 24B (1440B)` | Persistent tile fire pool ticked every 8th frame by 0x0040C0D0. |
| `0x0045C190` | `0x059990` | `Projectiles[30]` | `30 x 52B (1560B)` | Active bolts/flamer bursts/explosions pool ticked by Handle_Flames (0x0040C550). |
| `0x0045C7A8` | `0x059FA8` | `WeaponTable[16]` | `16 x 24B (384B)` | Per-weapon flags, icon index (+0x0D), max ammo (+0x0E), alt-fire weapon index (+0x12), ammo-type flag (+0x13). |
| `0x0045C928` | `0x05A128` | `DamageTable[16][7]` | `16 x 7B (112B)` | Damage matrix indexed by weapon/impact vs [Stealer, Term, DoorTier0, DoorTier1, DoorTier2, DoorTier3, Object]. |
| `0x0045D780` | `0x05AF80` | `ScreenShakeAmplitude[12]` | `12 x 4B (48B)` | Quad-jitter pixel masks [1, 1, 3, 3, 7, 7, 7, 15, 15, 15, 15, 31] used by 0x00415C90. |
| `0x0045FA10` | `0x05D210` | `MissionCatalog[70]` | `70 entries` | Complete retail mission list (Tutorials 1..8, Campaign 1..20, Dark Angels, Deathwing, Space Wolves, Multiplayer). |
| `0x00460358` | `0x05DB58` | `Atan2OctantLUT[256]` | `256 x 1B (256B)` | Fixed-point octant arctangent lookup table (0..32) used by Math_Atan2Fixed (0x00429610). |
| `0x00460500` | `0x05DD00` | `MissionImage (Loaded .MIS)` | `74,796B` | Decompressed active mission buffer: Header, Grid1[7500] (0x00460518), Grid2[7500] (0x00467A48), Doors[41] (0x0046EF78), Objectives[12] (0x0046F6E8), Stealers[20] (0x004717E0), Terminators[10] (0x00472008), Objects[10] (0x00472740). |
| `0x00472D70` | `0x070570` | `WalkStepSpeeds[8]` | `8 x 4B (32B)` | Per-walk-frame 16.16 stride distances [0x1400, 0x1400, 0x400, 0x1400, 0x1400, 0x1400, 0x400, 0x1400] (stomp cadence). |
| `0x00472D90` | `0x070590` | `WalkCamBob[8]` | `8 x 4B (32B)` | Per-walk-frame vertical camera head-bob [0, 768, 1280, 1536, 1792, 1536, 1280, 768] shifted << 8 into DAT_0048F274. |
| `0x00473540` | `0x070D40` | `SpriteCanvasHeights[20]` | `20 x 4B (80B)` | Canvas heights for Stealer octants 0..11 (63, front=115, climb=80/70) at 0x00473540 and Terminator octants 0..7 (83) at 0x00473570. |
| `0x00473590` | `0x070D90` | `SinglePartRecords[480]` | `480 x 24B (11,520B)` | Every articulated sprite part record {ccb_ptr, x, y, w, y_bob_ref, flip_flags} populated by 0x004270D0 and rendered by Construct_Object (0x00428700). 468/468 active slots verified. |
| `0x00476290` | `0x073A90` | `PartLayouts (Term[8], Stealer[12])` | `8x48B + 12x24B` | Per-octant part slot arrays {part_ptr, part_flags} terminating at NULL; Terminator at 0x00476290, Stealer at 0x00476410. |
| `0x00476548` | `0x073D48` | `CCB_PatchTargetTables` | `0x00476548..0x004777C0` | Pointer-target arrays passed to 0x00416D70 by 0x004270D0 (21 sprite/weapon CCBs) and Wall_Init 0x00427800 (16 wallsets: W/D/B CCBs). |
| `0x004790B0` | `0x0768B0` | `TermIdleWalkFrame[8]` | `8 x 1B (8B)` | Idle leg frame index per octant [2, 5, 0, 5, 1, 5, 0, 5] used by 0x0042CDE0 when Terminator is standing still. |
| `0x00479230` | `0x076A30` | `WallAndDoorVertexTables` | `0x00479230..0x00479708` | 3D quad grids for all 16 normal wall styles (0x00479688), 16 alt/damaged walls (0x004796C8), and 2-leaf mirrored doors (LEFT 0x00479670 u=1.0->0.5, RIGHT 0x00479658 u=0.0->0.5). |
| `0x0047A9B0` | `0x0781B0` | `OrderQueues[10][5]` | `10 x 5 x 16B (800B)` | Per-Terminator 5-slot Tactical Command Order queue {opcode, param1_x, param2_y, flags}. |
| `0x0047ACD0` | `0x0784D0` | `TerminatorNames[28] / VoiceBanks[28]` | `28 x 4B + 28 x 1B` | 28 Blood Angels Terminator names ('Akhad'..'Zael') and voice bank indices. |
| `0x0047AE18` | `0x078618` | `OrderOpcodeTables[21]` | `3 x 24B (72B)` | Order metadata: flags (0x0047AE18), icon id (0x0047AE30), map target mode 0..6 (0x0047AE48) for opcodes 0..20. |
| `0x0047B118` | `0x078918` | `IMA_ADPCM_StepLUT[89][16] & IndexAdj[8]` | `2,848B + 32B` | 4-bit IMA ADPCM delta table (0x0047B118) and index-adjust table (0x0047C758) used by asm decoders 0x00438304 / 0x004383B5. |

## 2. Verified Key `.data` Values & Struct Offsets

- **Terminator Walk Stride Speeds (`0x00472D70`, raw `0x70570`):** `[0x1400, 0x1400, 0x400, 0x1400, 0x1400, 0x1400, 0x400, 0x1400]`
- **Terminator Camera Head-Bob (`0x00472D90`, raw `0x70590`):** `[0, 768, 1280, 1536, 1792, 1536, 1280, 768]` (shifted `<< 8` into `DAT_0048F274`)
- **Screen-Shake Masks (`0x0045D780`, raw `0x5AF80`):** `[1, 1, 3, 3, 7, 7, 7, 15, 15, 15, 15, 31]`
- **Door Leaf Quads (`0x00479670` / `0x00479658`):** `LEFT` (`0x00479370`) spans `u = 1.0 -> 0.5`; `RIGHT` (`0x00479330`) spans `u = 0.0 -> 0.5` with H-flip flag `^ 0x40000`.
- **Wall_Init Door Frame Slots (`0x0049CB00[9]`):** `spshipd`/`rockd`/`rockchd`/`chapeld` use `0..4` (`64x128`); `cathd` stores `128x128` wall extras at `0..2` and doors at `3..7` (`64x128`) + sealed destroyed at `8` (`128x128`); `iced`/`scifid` use `0..4` (`64x128`) + sealed at `5..6` (`128x128`); `cargod` uses `0..7` (`64x128`).
- **Frame Pacing (`0x0045D6D0` -> `0x004166B0`):** Waits `DAT_0045D6D0 * 18` ms (`4 * 18 = 72 ms` normal play; ramps up to `8 * 18 = 144 ms` during Close Assault); `MissionClockMs` (`0x0045D6C4`) increments by `0x53` (83 ms) per sim tick.

## 3. Complete Documented Globals & Symbols (1018 entries in VA order)

| VA | Region | PE Offset | Refs | Verified Description(s) | Consumer Functions (sample) |
| :--- | :--- | :--- | ---: | :--- | :--- |
| `0x00459078` | `.rdata` | `0x57678` | 1 | Fixed-to-double scale constant | 0x0041E930 (Math_BoundedDistToEntity) |
| `0x00459080` | `.rdata` | `0x57680` | 1 | Double-to-fixed scale constant | 0x0041E930 (Math_BoundedDistToEntity) |
| `0x00459098` | `.rdata` | `0x57698` | 1 | k_pi_double | 0x00429720 (Math_InitSinCosTables) |
| `0x004590A0` | `.rdata` | `0x576A0` | 1 | k_inv128_double | 0x00429720 (Math_InitSinCosTables) |
| `0x004590A8` | `.rdata` | `0x576A8` | 1 | k_65536_double | 0x00429720 (Math_InitSinCosTables) |
| `0x0045A318` | `.data` | `0x57B18` | 3 | tactical border anim frame 0..4 | 0x004024E0 (Tact_RenderOpenTransition), 0x004025F0 (Tact_RenderCloseTransition), 0x00402E40 (Tact_DrawBorderFrame) |
| `0x0045A31C` | `.data` | `0x57B1C` | 6 | tactical screen state; tactical screen state: 0=closed, 1=open, 2=sub-overlay; TacticalMapOpenFlag | 0x004024E0 (Tact_RenderOpenTransition), 0x004025F0 (Tact_RenderCloseTransition), 0x00402F70 (Tact_Update), 0x00403570 (Tact_ApplyPendingOrder) |
| `0x0045A320` | `.data` | `0x57B20` | 18 | CurrentTerminatorPtr; ActivePlayerTerminatorPtr | 0x0040D260 (Weapon_PlayerFire), 0x00420100 (Handle_Terminators), 0x004202A0 (Update_Single_Terminator), 0x00420A70 (Term_MoveStep) |
| `0x0045A324` | `.data` | `0x57B24` | 7 | CurrentTerminatorIndex | 0x00420100 (Handle_Terminators), 0x004202A0 (Update_Single_Terminator), 0x00421E40 (Orders_ExecuteCurrentOrder), 0x00423170 (Orders_InitAllTerminatorOrders) |
| `0x0045A328` | `.data` | `0x57B28` | 3 | tactical map waypoint markers[5], stride 0x10; tactical map waypoint markers[5]; Waypoints[5] | 0x00402B20 (Tact_RebuildOrderQueueUI), 0x00403660 (Tact_BuildOrderPacket), 0x00436970 (Scanner_DrawWaypoints) |
| `0x0045A378` | `.data` | `0x57B78` | 2 | ScannerOrderWaypoint, active/X/Y; OrderTargetMarker | 0x00425890 (Script_AnnounceOrderAndWaypoint), 0x00436AA0 (Scanner_DrawOrderTargetMarker) |
| `0x0045A408` | `.data` | `0x57C08` | 2 | tactical UI text layout buffer | 0x004026E0 (Tact_DrawHeaderText), 0x00402B20 (Tact_RebuildOrderQueueUI) |
| `0x0045A428` | `.data` | `0x57C28` | 3 | tactical UI 31-widget table | 0x004024E0 (Tact_RenderOpenTransition), 0x00402590 (Tact_RenderFrame), 0x00402F70 (Tact_Update) |
| `0x0045A430` | `.data` | `0x57C30` | 1 | widget table icon_id field base | 0x004038D0 (Tact_IsOrderAvailable) |
| `0x0045A444` | `.data` | `0x57C44` | 1 | right-hand ammo bar widget icon | 0x004028F0 (Tact_UpdateMeters) |
| `0x0045A46C` | `.data` | `0x57C6C` | 1 | left-hand ammo bar widget icon | 0x004028F0 (Tact_UpdateMeters) |
| `0x0045A480` | `.data` | `0x57C80` | 1 | carried object widget icon | 0x004028F0 (Tact_UpdateMeters) |
| `0x0045A4E4` | `.data` | `0x57CE4` | 1 | Terminator stamina bar widget icon | 0x004028F0 (Tact_UpdateMeters) |
| `0x0045A534` | `.data` | `0x57D34` | 1 | Freeze-Time bar widget icon | 0x004028F0 (Tact_UpdateMeters) |
| `0x0045A548` | `.data` | `0x57D48` | 1 | queued order widget slots[5], stride 0x14 | 0x00402B20 (Tact_RebuildOrderQueueUI) |
| `0x0045A6B0` | `.data` | `0x57EB0` | 1 | selected Terminator name string ptr | 0x004026E0 (Tact_DrawHeaderText) |
| `0x0045A6FC` | `.data` | `0x57EFC` | 7 | hi-res 640x480x16 mode flag; g_is_16bit_display_mode; display_16bit_mode | 0x00403EE0 (HalDDraw_InitDisplay), 0x004040B0 (HalDDraw_CreatePrimaryAndBackBuffer), 0x00404610 (HalDDraw_PresentOffscreenToBack), 0x00408E50 (Hal_PresentAndPollInput) |
| `0x0045A8B8` | `.data` | `0x580B8` | 1 | 7x7 RLE cursor sprite data | 0x00404BB0 (HalInput_DrawSoftwareCursor) |
| `0x0045A8D8` | `.data` | `0x580D8` | 1 | cursor color index table | 0x00404BB0 (HalInput_DrawSoftwareCursor) |
| `0x0045A8DC` | `.data` | `0x580DC` | 7 | cursor X 16.16 fixed; CursorClickX_F16 | 0x00402F70 (Tact_Update), 0x00404750 (HalInput_InitPad), 0x00404970 (HalInput_UpdateSoftwareCursor), 0x00404B50 (HalInput_ShowCenterCursor) |
| `0x0045A8E0` | `.data` | `0x580E0` | 7 | cursor Y 16.16 fixed; CursorClickY_F16 | 0x00402F70 (Tact_Update), 0x00404750 (HalInput_InitPad), 0x00404970 (HalInput_UpdateSoftwareCursor), 0x00404B50 (HalInput_ShowCenterCursor) |
| `0x0045A8E8` | `.data` | `0x580E8` | 1 | keyboard cursor acceleration speed | 0x00404970 (HalInput_UpdateSoftwareCursor) |
| `0x0045A910` | `.data` | `0x58110` | 4 | CorpseParts[20] particle pool, stride 0x48; g_explosions_array | 0x00404EB0 (CorpsePart_ClearPool), 0x00404ED0 (CorpsePart_Spawn), 0x00405060 (CorpsePart_TickAll), 0x0042CDE0 (Renderer_EmitTileContents) |
| `0x0045AEB0` | `.data` | `0x586B0` | 1 | corpse landing X offset table[8] | 0x00404ED0 (CorpsePart_Spawn) |
| `0x0045AF30` | `.data` | `0x58730` | 1 | corpse landing Y offset table[8] | 0x00404ED0 (CorpsePart_Spawn) |
| `0x0045B048` | `.data` | `0x58848` | 3 | tactical primary icon sheet descriptor | 0x00403BC0 (Tact_DrawWidgets), 0x00405170 (Tact_InitIconCels), 0x004051E0 (Tact_DrawIcon) |
| `0x0045B080` | `.data` | `0x58880` | 2 | tactical secondary icon sheet descriptor | 0x00403BC0 (Tact_DrawWidgets), 0x00405170 (Tact_InitIconCels) |
| `0x0045B0BC` | `.data` | `0x588BC` | 1 | "Copyright" string literal | 0x00406880 (FastFile_SkipCopyrightHeader) |
| `0x0045B0C8` | `.data` | `0x588C8` | 2 | net_enum_thread_handle | 0x00407510 (NetLobby_StartEnumThread), 0x00407560 (NetLobby_StopEnumThread) |
| `0x0045B0CC` | `.data` | `0x588CC` | 2 | net_enum_thread_active | 0x00407510 (NetLobby_StartEnumThread), 0x00407560 (NetLobby_StopEnumThread) |
| `0x0045B0D0` | `.data` | `0x588D0` | 1 | weapon_icon_offsets | 0x004073E0 (NetLobby_FormatSlotRow) |
| `0x0045B104` | `.data` | `0x58904` | 3 | tgv_stopping_flag; app focus override flag | 0x004018B0 (TGV_WriteAudioPCM), 0x00407650 (TGV_PlayFileBlocking), 0x00407950 (TGV_StopAndCleanup) |
| `0x0045B108` | `.data` | `0x58908` | 4 | tgv_active_flag | 0x00407650 (TGV_PlayFileBlocking), 0x004076D0 (TGV_StartPreload), 0x00407780 (TGV_RunPlaybackLoop), 0x00407950 (TGV_StopAndCleanup) |
| `0x0045B168` | `.data` | `0x58968` | 1 | voice_current_volume | 0x00407BE0 (Voice_StreamThreadProc) |
| `0x0045B170` | `.data` | `0x58970` | 1 | voice_done_flag_ptr | 0x00407BE0 (Voice_StreamThreadProc) |
| `0x0045B174` | `.data` | `0x58974` | 4 | voice_wake_event; hVoiceTriggerEvent | 0x00407B70 (Voice_ShutdownThread), 0x00407BE0 (Voice_StreamThreadProc), 0x0041AAF0 (Voice_IsBusy), 0x0041AB30 (Voice_QueueClips) |
| `0x0045B178` | `.data` | `0x58978` | 2 | voice_fade_event | 0x00407BE0 (Voice_StreamThreadProc), 0x00407FE0 (Voice_FadeOut) |
| `0x0045B17C` | `.data` | `0x5897C` | 2 | voice_stop_event | 0x00407BE0 (Voice_StreamThreadProc), 0x00408000 (Voice_StopImmediate) |
| `0x0045B180` | `.data` | `0x58980` | 2 | voice_exit_event | 0x00407B70 (Voice_ShutdownThread), 0x00407BE0 (Voice_StreamThreadProc) |
| `0x0045B184` | `.data` | `0x58984` | 10 | VoicePlayingFlag; voice_playing_flag; Voice speech active flag | 0x00407B70 (Voice_ShutdownThread), 0x00407BE0 (Voice_StreamThreadProc), 0x00407FE0 (Voice_FadeOut), 0x00408000 (Voice_StopImmediate) |
| `0x0045B1E4` | `.data` | `0x589E4` | 4 | tgv_was_skipped_flag | 0x004079A0 (TGV_CheckSkipInput), 0x00408A60 (TGV_PreloadNamedMovie), 0x00408B50 (TGV_PlayPreloadedMovie), 0x00408B70 (TGV_PlayNamedMovie) |
| `0x0045B1F0` | `.data` | `0x589F0` | 1 | menu_drop_shadow_palette | 0x004087D0 (Frontend_DrawMenuItemShadowed) |
| `0x0045B2F0` | `.data` | `0x58AF0` | 2 | ".tgv" suffix; '.tgv' | 0x00408A60 (TGV_PreloadNamedMovie), 0x00417300 (TGV_LoadFile) |
| `0x0045B2F8` | `.data` | `0x58AF8` | 2 | "HulkData\OrigTgv\" prefix; 'HulkData\\OrigTgv\\' | 0x00408A60 (TGV_PreloadNamedMovie), 0x00417300 (TGV_LoadFile) |
| `0x0045B30C` | `.data` | `0x58B0C` | 2 | "HulkData\Tgv\" prefix; 'HulkData\\Tgv\\' | 0x00408A60 (TGV_PreloadNamedMovie), 0x00417300 (TGV_LoadFile) |
| `0x0045B31C` | `.data` | `0x58B1C` | 3 | music_wake_event | 0x00409000 (Music_ShutdownThread), 0x00409050 (Music_StreamThreadProc), 0x00409360 (Music_PlayTrack) |
| `0x0045B320` | `.data` | `0x58B20` | 3 | music_fade_event | 0x00409050 (Music_StreamThreadProc), 0x00409360 (Music_PlayTrack), 0x004093A0 (Music_FadeOut) |
| `0x0045B324` | `.data` | `0x58B24` | 2 | music_stop_event | 0x00409050 (Music_StreamThreadProc), 0x004093C0 (Music_StopImmediate) |
| `0x0045B328` | `.data` | `0x58B28` | 2 | music_exit_event | 0x00409000 (Music_ShutdownThread), 0x00409050 (Music_StreamThreadProc) |
| `0x0045B32C` | `.data` | `0x58B2C` | 7 | music_playing_flag; VideoStreamingActiveFlag; Background music playing flag | 0x00409050 (Music_StreamThreadProc), 0x00409360 (Music_PlayTrack), 0x004093A0 (Music_FadeOut), 0x004093C0 (Music_StopImmediate) |
| `0x0045B330` | `.data` | `0x58B30` | 1 | music_current_volume | 0x00409050 (Music_StreamThreadProc) |
| `0x0045B334` | `.data` | `0x58B34` | 2 | music_master_volume | 0x00408F60 (Music_InitThread), 0x00409050 (Music_StreamThreadProc) |
| `0x0045B338` | `.data` | `0x58B38` | 2 | music_fastfile_handle | 0x00408F60 (Music_InitThread), 0x00409050 (Music_StreamThreadProc) |
| `0x0045B33C` | `.data` | `0x58B3C` | 1 | "Music.ff" literal | 0x00408F60 (Music_InitThread) |
| `0x0045B348` | `.data` | `0x58B48` | 1 | "HulkData\Sound\Music\" literal | 0x00408F60 (Music_InitThread) |
| `0x0045B390` | `.data` | `0x58B90` | 1 | "Track04" literal | 0x004093E0 (Music_GetDefaultTrackName) |
| `0x0045B398` | `.data` | `0x58B98` | 1 | font_ascii_to_glyph[128] | 0x004094F0 (FontCel_RenderString) |
| `0x0045B418` | `.data` | `0x58C18` | 1 | font_glyph_widths | 0x004094F0 (FontCel_RenderString) |
| `0x0045B428` | `.data` | `0x58C28` | 4 | hazard_gauge_flags; MissionTriggerFlags | 0x004097B0 (Objects_InitMission), 0x0040A1F0 (Objects_UpdateHazardGauge), 0x0040C440 (Flame_AddToTile), 0x0040C5A0 (Proj_StepSingle) |
| `0x0045B42C` | `.data` | `0x58C2C` | 2 | hazard_gauge_level | 0x004097B0 (Objects_InitMission), 0x0040A1F0 (Objects_UpdateHazardGauge) |
| `0x0045B430` | `.data` | `0x58C30` | 6 | ObjectTypeTable, stride 0x1C; Object type descriptor table, stride 0x1C | 0x004097B0 (Objects_InitMission), 0x004099E0 (Handle_Objects), 0x00409C30 (Object_ApplyDamage), 0x0040A080 (Object_OnUnitEnterTile) |
| `0x0045B438` | `.data` | `0x58C38` | 1 | ObjectTypeTable[], stride 0x1C | 0x0040C7F0 (Proj_CheckEntityHits) |
| `0x0045B444` | `.data` | `0x58C44` | 2 | ObjectTypeTable[].height; ObjectHeightTable | 0x0040E610 (Weapon_AIFireAtTarget), 0x00422BA0 (Orders_ComputeWeaponTargetPoint) |
| `0x0045B449` | `.data` | `0x58C49` | 1 | ObjectIconIndexTable | 0x00436390 (Scanner_DrawMissionObjects) |
| `0x0045B44A` | `.data` | `0x58C4A` | 1 | ObjectTypeTable[type].drop_sfx | 0x00409D70 (Object_DropAtUnit) |
| `0x0045B610` | `.data` | `0x58E10` | 4 | DirectSound primary/mixer buffer ptr; dsound_primary_buffer | 0x00401290 (TGV_InitAudioStream), 0x00401F10 (TGV_ShutdownAudioStream), 0x0040A3D0 (SFX_InitSystem), 0x0040A470 (SFX_ShutdownSystem) |
| `0x0045B728` | `.data` | `0x58F28` | 1 | g_sfx_tracker_pitch_override | 0x0042B0D0 (Audio_MotionTrackerTimerProc) |
| `0x0045B8E0` | `.data` | `0x590E0` | 2 | UIDelayDeadline | 0x0040B1E0 (Sfx_PlayUIBeepWithDelay), 0x0040EC50 (Frontend_EnterHall) |
| `0x0045B8E4` | `.data` | `0x590E4` | 1 | TickCounter | 0x0040B1E0 (Sfx_PlayUIBeepWithDelay) |
| `0x0045BAA4` | `.data` | `0x592A4` | 1 | sfx_next_handle_id | 0x0040AA50 (SFX_Play) |
| `0x0045BBB8` | `.data` | `0x593B8` | 2 | ExplosionFlashActiveFlag; Preserve bit 0x20000000 visibility flag | 0x0040C420 (Fx_MarkTileExplosionFlash), 0x0041C580 (UpdateGridOccupancy) |
| `0x0045BBC0` | `.data` | `0x593C0` | 1 | DoorOpenApertureBBox[4] | 0x0040CF40 (Proj_TestDoorBlocks) |
| `0x0045BBE0` | `.data` | `0x593E0` | 1 | DoorDestroyedHoleBBox[4] | 0x0040CF40 (Proj_TestDoorBlocks) |
| `0x0045BBF0` | `.data` | `0x593F0` | 7 | TileFlames[60], stride 0x18; Flame/hazard array[60], stride 0x18; g_fire_tiles[60], stride 0x18 | 0x0040C0D0 (Flame_TickAll), 0x0040C3E0 (Flame_GetTileIntensity), 0x0040C440 (Flame_AddToTile), 0x0040C4F0 (Flame_AllocSlot) |
| `0x0045C190` | `.data` | `0x59990` | 4 | Projectiles[30], stride 0x34; g_projectiles_array | 0x0040C530 (Proj_MarkOccupiedTiles), 0x0040C550 (Handle_Flames), 0x0040DF70 (Proj_AllocSlot), 0x0042CDE0 (Renderer_EmitTileContents) |
| `0x0045C7A8` | `.data` | `0x59FA8` | 8 | WeaponInfoTable, stride 0x18; WeaponTable[], stride 0x18; weapon properties table, stride 0x18 | 0x004038D0 (Tact_IsOrderAvailable), 0x0040D350 (Weapon_Fire), 0x0040DBF0 (Weapon_HybridFire), 0x0040E950 (Weapon_TryReload) |
| `0x0045C7B5` | `.data` | `0x59FB5` | 3 | weapon table icon/stat records, stride 0x18; weapon icon ID table, stride 0x18; WeaponHudIconTable | 0x00402710 (Tact_RefreshUnitPanel), 0x00403A80 (Tact_GetOrderIconId), 0x00437EC0 (Hud_UpdateWeaponAndStatusBar) |
| `0x0045C7B6` | `.data` | `0x59FB6` | 2 | WeaponTable[].clip_size | 0x0040D260 (Weapon_PlayerFire), 0x0040E950 (Weapon_TryReload) |
| `0x0045C7BA` | `.data` | `0x59FBA` | 4 | weapon alt-mode ID table, stride 0x18; WeaponTable[].alt_weapon_id; WeaponAltModeTable | 0x004038D0 (Tact_IsOrderAvailable), 0x00403A80 (Tact_GetOrderIconId), 0x0040D260 (Weapon_PlayerFire), 0x00425890 (Script_AnnounceOrderAndWaypoint) |
| `0x0045C7BD` | `.data` | `0x59FBD` | 1 | WeaponTable[].impact_sfx | 0x0040DF90 (Combat_ResolveImpact) |
| `0x0045C84E` | `.data` | `0x5A04E` | 1 | Difficulty_Level | 0x00433520 (Door_TryBreach) |
| `0x0045C878` | `.data` | `0x5A078` | 1 | FlamerDamageIndex | 0x0040C3B0 (Flame_IgniteTileAndCheckObj) |
| `0x0045C928` | `.data` | `0x5A128` | 2 | DamageTable[], stride 7; MeleeSkillRatingTable, stride 7 | 0x0040E0D0 (Combat_ApplyDirectDamage), 0x00420850 (CloseAssault_ResolveAIMeleeRoll) |
| `0x0045C92A` | `.data` | `0x5A12A` | 2 | weapon_object_damage_table; DamageTable[].door_default | 0x00409D10 (Object_DamageAllOnTile), 0x0040E410 (Combat_PropagateSplashDir) |
| `0x0045C92B` | `.data` | `0x5A12B` | 1 | Difficulty_DoorDamage600 | 0x00433520 (Door_TryBreach) |
| `0x0045C92D` | `.data` | `0x5A12D` | 1 | Difficulty_DoorDamage500 | 0x00433520 (Door_TryBreach) |
| `0x0045C9C4` | `.data` | `0x5A1C4` | 1 | OneShotVoiceFlags | 0x0040C0D0 (Flame_TickAll) |
| `0x0045C9C8` | `.data` | `0x5A1C8` | 3 | HallSelection_0Lib_1Chapel; IsCampaignMission | 0x0040ECE0 (MainGame), 0x0040F660 (Frontend_HallLoop), 0x00417FB0 (Debrief_RunMissionEnd) |
| `0x0045C9CC` | `.data` | `0x5A1CC` | 1 | FrontendPalettePtr | 0x0040EC50 (Frontend_EnterHall) |
| `0x0045C9D0` | `.data` | `0x5A1D0` | 1 | VoiceVolumeMode | 0x0041A420 (Campaign_RunBriefingScreen) |
| `0x0045C9D4` | `.data` | `0x5A1D4` | 7 | UseGraphicFontLabels; UseGraphicLocalizedLabels; localized_sprite_mode | 0x004088A0 (Frontend_ShowPromptAndWait), 0x0040F190 (Game_InitSubsystems), 0x004101E0 (CheatMenu_SetOptionRow), 0x00413B50 (Frontend_SetMenuSlotLabel) |
| `0x0045C9DC` | `.data` | `0x5A1DC` | 14 | tactical selected Terminator ptr; SelectedTerminator; alt_listener_terminator_a | 0x00402490 (Tact_OpenScreen), 0x00402710 (Tact_RefreshUnitPanel), 0x004028F0 (Tact_UpdateMeters), 0x00402B20 (Tact_RebuildOrderQueueUI) |
| `0x0045C9E0` | `.data` | `0x5A1E0` | 6 | PlayerTerminator; tactical initial controlled Terminator ptr; alt_listener_terminator_b | 0x00402490 (Tact_OpenScreen), 0x00402710 (Tact_RefreshUnitPanel), 0x0040AF30 (SFX_CalcSpatialVolume), 0x00434670 (Tact_ExitToFirstPerson) |
| `0x0045C9E8` | `.data` | `0x5A1E8` | 1 | KeyHistoryBuf[15] | 0x004199E0 (Hal_WndProc) |
| `0x0045C9EE` | `.data` | `0x5A1EE` | 1 | CheatKeyBuffer | 0x0040F660 (Frontend_HallLoop) |
| `0x0045CC78` | `.data` | `0x5A478` | 1 | CheatMenuItems[9] | 0x0040FD40 (CheatMenu_Run) |
| `0x0045CD1C` | `.data` | `0x5A51C` | 1 | 'front' palette name | 0x00414620 (Frontend_PlayCreditsSlideshow) |
| `0x0045CFE8` | `.data` | `0x5A7E8` | 1 | Magus/Patriarch voice descriptors table | 0x004125C0 (Stealer_UpdatePsykerBossAI) |
| `0x0045D108` | `.data` | `0x5A908` | 3 | One-shot blocked-path voice trigger flag; LargeObjectDroppedFlag; Door_SealedEventFlag | 0x00411760 (Stealer_UpdatePathfinding), 0x00426940 (Object_DropCarried), 0x00433630 (Door_Close) |
| `0x0045D10C` | `.data` | `0x5A90C` | 2 | Total stealers spawned so far; Total spawned stealer count | 0x00410600 (Handle_EntryPoints_And_Stealers), 0x00410740 (Stealer_SpawnWave) |
| `0x0045D110` | `.data` | `0x5A910` | 2 | Purestrain Genestealer kills | 0x00410BE0 (Stealer_Kill), 0x00415E10 (Mission_RecordDebriefStats) |
| `0x0045D114` | `.data` | `0x5A914` | 2 | Hybrid kills | 0x00410BE0 (Stealer_Kill), 0x00415E10 (Mission_RecordDebriefStats) |
| `0x0045D118` | `.data` | `0x5A918` | 2 | Heavy Hybrid kills | 0x00410BE0 (Stealer_Kill), 0x00415E10 (Mission_RecordDebriefStats) |
| `0x0045D11C` | `.data` | `0x5A91C` | 2 | Magus kills | 0x00410BE0 (Stealer_Kill), 0x00415E10 (Mission_RecordDebriefStats) |
| `0x0045D120` | `.data` | `0x5A920` | 2 | Patriarch kills | 0x00410BE0 (Stealer_Kill), 0x00415E10 (Mission_RecordDebriefStats) |
| `0x0045D128` | `.data` | `0x5A928` | 5 | Assigned stealer count per target[22]; Target assignment count array[22]: 12 objectives + 10 terminators | 0x00410740 (Stealer_SpawnWave), 0x00410B20 (Stealer_SelectBestTargetIndex), 0x00410BE0 (Stealer_Kill), 0x00411FA0 (Stealer_AcquireNewTarget) |
| `0x0045D180` | `.data` | `0x5A980` | 3 | Active psychic power sound handle | 0x00412BA0 (Stealer_StartPsychicLoopSFX), 0x00412BD0 (Stealer_MaintainPsychicLoopSFX), 0x00412C10 (Stealer_StopPsychicLoopSFX) |
| `0x0045D188` | `.data` | `0x5A988` | 2 | RemainingStealerReinforcements; Pending stealers to spawn in current wave | 0x004103E0 (Stealer_InitMissionState), 0x00410600 (Handle_EntryPoints_And_Stealers) |
| `0x0045D18C` | `.data` | `0x5A98C` | 7 | Live stealer count; ActiveStealerCount; Current live stealer count | 0x0040B700 (Obj_OnStealerKilled), 0x004103E0 (Stealer_InitMissionState), 0x00410600 (Handle_EntryPoints_And_Stealers), 0x00410740 (Stealer_SpawnWave) |
| `0x0045D190` | `.data` | `0x5A990` | 1 | Total stealer pool cap for mode 3 | 0x00410600 (Handle_EntryPoints_And_Stealers) |
| `0x0045D194` | `.data` | `0x5A994` | 1 | Default stealer field[10] initial value | 0x00410740 (Stealer_SpawnWave) |
| `0x0045D198` | `.data` | `0x5A998` | 2 | Tile pointer where Patriarch died; Marked/target cell hulk_ptr | 0x00410BE0 (Stealer_Kill), 0x0041C580 (UpdateGridOccupancy) |
| `0x0045D1A0` | `.data` | `0x5A9A0` | 1 | Climb animation table 0 | 0x00411760 (Stealer_UpdatePathfinding) |
| `0x0045D1C0` | `.data` | `0x5A9C0` | 1 | Climb animation table 1 | 0x00411760 (Stealer_UpdatePathfinding) |
| `0x0045D1F0` | `.data` | `0x5A9F0` | 1 | Climb animation table 2 | 0x00411760 (Stealer_UpdatePathfinding) |
| `0x0045D228` | `.data` | `0x5AA28` | 1 | Climb animation table 3 | 0x00411760 (Stealer_UpdatePathfinding) |
| `0x0045D320` | `.data` | `0x5AB20` | 1 | Parent page back-navigation table | 0x00413060 (Frontend_RunMissionSelectMenu) |
| `0x0045D34C` | `.data` | `0x5AB4C` | 1 | Track10 music name | 0x00413060 (Frontend_RunMissionSelectMenu) |
| `0x0045D490` | `.data` | `0x5AC90` | 1 | 'No network games' string | 0x00413A90 (Frontend_PopulateNetSessionList) |
| `0x0045D4A4` | `.data` | `0x5ACA4` | 4 | screen_dirty_flag; FrontendModeFlag; TGV load palette on next keyframe flag | 0x00408B70 (TGV_PlayNamedMovie), 0x0040EC50 (Frontend_EnterHall), 0x00414430 (TGV_DecodeKeyFrame), 0x004173F0 (TGV_InitPlayer) |
| `0x0045D4A8` | `.data` | `0x5ACA8` | 1 | 'Track01' music name | 0x00414620 (Frontend_PlayCreditsSlideshow) |
| `0x0045D4B0` | `.data` | `0x5ACB0` | 1 | 'cred' palette name | 0x00414620 (Frontend_PlayCreditsSlideshow) |
| `0x0045D4B8` | `.data` | `0x5ACB8` | 1 | 'cred0pc' filename template | 0x00414620 (Frontend_PlayCreditsSlideshow) |
| `0x0045D4C0` | `.data` | `0x5ACC0` | 2 | TacticalActiveFlag | 0x004345B0 (Tact_EnterFreezeTimeMode), 0x00434610 (Tact_EnterRealTimeMode) |
| `0x0045D4C4` | `.data` | `0x5ACC4` | 6 | Simulation paused flag; FreezeTimePauseFlag; g_freezetime_active_flag | 0x00414E20 (CoreSimAndRender), 0x00415FA0 (Mission_EnterPauseMenu), 0x00416110 (Mission_EnterNetSyncWait), 0x00430830 (FreezeTime_UpdateAndDraw) |
| `0x0045D4C8` | `.data` | `0x5ACC8` | 4 | SimTimeMode; View mode: 0=3D, 2=tactical, 4=fullscreen map; Overlay/tactical screen state | 0x00414E20 (CoreSimAndRender), 0x00415160 (Mission_PostFrameAndModeCheck), 0x00434510 (Tact_SwitchToRealTimeMode), 0x00434530 (Tact_SwitchToFreezeTimeMode) |
| `0x0045D4CC` | `.data` | `0x5ACCC` | 8 | Mission overlay mode; Mission overlay mode: 2 = death static; Mission overlay mode: 1 = pause menu | 0x00415760 (Mission_StartDeathStaticEffect), 0x004158D0 (Mission_UpdateDeathStaticEffect), 0x00415FA0 (Mission_EnterPauseMenu), 0x00416110 (Mission_EnterNetSyncWait) |
| `0x0045D4D0` | `.data` | `0x5ACD0` | 2 | Pause menu selection: 0=Resume, 1=Abort | 0x00415FA0 (Mission_EnterPauseMenu), 0x00415FE0 (Mission_UpdatePauseMenu) |
| `0x0045D4D4` | `.data` | `0x5ACD4` | 16 | Active mission is-network flag; NetplayActiveFlag; g_netplay_active | 0x004025F0 (Tact_RenderCloseTransition), 0x00402F70 (Tact_Update), 0x00414930 (StartMission), 0x00415370 (Mission_ShutdownAndDebrief) |
| `0x0045D4D8` | `.data` | `0x5ACD8` | 2 | Network dead-player state flag; g_netplay_desync_or_done | 0x00416150 (Mission_UpdateNetSyncWait), 0x0042A830 (MissionFrameLoop) |
| `0x0045D4DC` | `.data` | `0x5ACDC` | 2 | NetplayPlayerIsCommanderFlag | 0x00422FB0 (Orders_BeginOrder), 0x00425650 (Netplay_ReassignSquadCommander) |
| `0x0045D518` | `.data` | `0x5AD18` | 1 | 'DBRF' debrief voice descriptor table, stride 0x20 | 0x00415E90 (Voice_PlayDebriefOutcome) |
| `0x0045D6BC` | `.data` | `0x5AEBC` | 3 | UnlockedCampaignLevel; CheatCampaignJumpIdx | 0x0040FD40 (CheatMenu_Run), 0x00417FB0 (Debrief_RunMissionEnd), 0x0041A1E0 (Campaign_SelectSlotAndBrief) |
| `0x0045D6C4` | `.data` | `0x5AEC4` | 6 | Mission elapsed milliseconds; Freeze-Time current timer; MissionElapsedMs | 0x004028F0 (Tact_UpdateMeters), 0x0040BAF0 (Obj_EvaluateAll), 0x00414E20 (CoreSimAndRender), 0x00415E10 (Mission_RecordDebriefStats) |
| `0x0045D6C8` | `.data` | `0x5AEC8` | 3 | Freeze-Time max capacity; MissionTimeLimitMs; MissionTimerMax | 0x004028F0 (Tact_UpdateMeters), 0x0040BAF0 (Obj_EvaluateAll), 0x00437EC0 (Hud_UpdateWeaponAndStatusBar) |
| `0x0045D6D0` | `.data` | `0x5AED0` | 1 | Adaptive frame-pacing tick count 4..8 | 0x00414E20 (CoreSimAndRender) |
| `0x0045D6D8` | `.data` | `0x5AED8` | 4 | ScreenFlashOrShakeState; PlayerHitFlashTicks; Screen shake remaining frames | 0x0040DF90 (Combat_ResolveImpact), 0x00415C90 (Mission_ApplyScreenShake), 0x004202A0 (Update_Single_Terminator), 0x00424BA0 (CloseAssault_UpdateFSM) |
| `0x0045D6E4` | `.data` | `0x5AEE4` | 9 | MissionEndReason; Mission outcome/debrief code; Mission outcome code | 0x0040B210 (Obj_OnDoorStateChanged), 0x0040B600 (Obj_OnTileBurned), 0x0040B8E0 (Obj_OnTerminatorDeath), 0x0040BAF0 (Obj_EvaluateAll) |
| `0x0045D700` | `.data` | `0x5AF00` | 1 | Self-destruct blast quad coordinates table | 0x00415B60 (Mission_UpdateSelfDestructBlast) |
| `0x0045D780` | `.data` | `0x5AF80` | 1 | Shake amplitude bitmask table[12] | 0x00415C90 (Mission_ApplyScreenShake) |
| `0x0045D824` | `.data` | `0x5B024` | 1 | '.mis' extension | 0x004154C0 (LoadMission) |
| `0x0045D82C` | `.data` | `0x5B02C` | 1 | 'HulkData\Missions\' path prefix | 0x004154C0 (LoadMission) |
| `0x0045D8A0` | `.data` | `0x5B0A0` | 4 | Current briefing objective pointer; Input_DisabledFlag | 0x00416850 (Briefing_TickObjectiveWalkthrough), 0x00416920 (Briefing_AdvanceNextObjective), 0x00416AC0 (Briefing_StopObjectiveWalkthrough), 0x00433CF0 (Tact_UpdateAndDrawBriefingMap) |
| `0x0045D8A4` | `.data` | `0x5B0A4` | 3 | Briefing walkthrough step counter | 0x00416830 (Briefing_StartObjectiveWalkthrough), 0x00416850 (Briefing_TickObjectiveWalkthrough), 0x00416920 (Briefing_AdvanceNextObjective) |
| `0x0045D910` | `.data` | `0x5B110` | 1 | Objective briefing voice descriptor table, stride 0x20 | 0x00416AF0 (Briefing_SpeakObjectiveLine) |
| `0x0045DA30` | `.data` | `0x5B230` | 1 | Briefing intro speech descriptor | 0x00416920 (Briefing_AdvanceNextObjective) |
| `0x0045DD88` | `.data` | `0x5B588` | 1 | '.ccb' extension | 0x00416D70 (FastFile_LoadCCBFile) |
| `0x0045DD90` | `.data` | `0x5B590` | 1 | 'HulkData\ccb\' path prefix | 0x00416D70 (FastFile_LoadCCBFile) |
| `0x0045DDB8` | `.data` | `0x5B5B8` | 1 | ScreenDesc0 | 0x004170C0 (Hal_InitScreenDescriptors) |
| `0x0045DE10` | `.data` | `0x5B610` | 1 | PrimaryScreenDesc | 0x004170C0 (Hal_InitScreenDescriptors) |
| `0x0045DE68` | `.data` | `0x5B668` | 2 | ScreenDesc2; BriefingScannerCel | 0x004170C0 (Hal_InitScreenDescriptors), 0x00434D20 (Scanner_RenderBriefingMap) |
| `0x0045DEC0` | `.data` | `0x5B6C0` | 1 | ScreenDesc3 | 0x004170C0 (Hal_InitScreenDescriptors) |
| `0x0045DF14` | `.data` | `0x5B714` | 1 | ScannerColorTable | 0x00438240 (Scanner_SetPaletteBrightness) |
| `0x0045DF38` | `.data` | `0x5B738` | 1 | GasGaugeColorTable0[8] | 0x00437E00 (Scanner_UpdateGasGaugePalette) |
| `0x0045DF40` | `.data` | `0x5B740` | 1 | GasGaugeColorTable1[8] | 0x00437E00 (Scanner_UpdateGasGaugePalette) |
| `0x0045DF48` | `.data` | `0x5B748` | 1 | GasGaugeColorTable2[8] | 0x00437E00 (Scanner_UpdateGasGaugePalette) |
| `0x0045DF50` | `.data` | `0x5B750` | 6 | PaletteDirtyFlag; 16-bit palette LUT dirty flag; palette_dirty_flag | 0x00404610 (HalDDraw_PresentOffscreenToBack), 0x00408E50 (Hal_PresentAndPollInput), 0x00414430 (TGV_DecodeKeyFrame), 0x004174B0 (Hal_SetPaletteFade) |
| `0x0045DF54` | `.data` | `0x5B754` | 4 | hi-res scanline/blend mode flag; Palette fade/lock flag; g_luc_loaded_flag | 0x00404610 (HalDDraw_PresentOffscreenToBack), 0x00414430 (TGV_DecodeKeyFrame), 0x00429090 (Wall_LoadTilesetPaletteAndTables), 0x00432960 (Lbm_DecodeILBM) |
| `0x0045DF58` | `.data` | `0x5B758` | 1 | Lzh_DCode[256] | 0x00417D60 (Lzh_DecodePosition) |
| `0x0045E058` | `.data` | `0x5B858` | 1 | Lzh_DLen[256] | 0x00417D60 (Lzh_DecodePosition) |
| `0x0045E158` | `.data` | `0x5B958` | 3 | Lzh_BitBuf | 0x00417C40 (Lzh_GetBit), 0x00417CB0 (Lzh_GetByte), 0x00417F20 (Lzh_DecompressMem) |
| `0x0045E15C` | `.data` | `0x5B95C` | 3 | Lzh_BitLen | 0x00417C40 (Lzh_GetBit), 0x00417CB0 (Lzh_GetByte), 0x00417F20 (Lzh_DecompressMem) |
| `0x0045E160` | `.data` | `0x5B960` | 3 | BestRecordsTable[50] | 0x00418280 (Debrief_ShowStandaloneStats), 0x00419410 (Save_LoadBestRecords), 0x00419430 (Save_StoreBestRecords) |
| `0x0045EF78` | `.data` | `0x5C778` | 1 | EnemyKillLabelStrings[5] | 0x00418990 (Debrief_AddEnemyKillRows) |
| `0x0045EFD8` | `.data` | `0x5C7D8` | 1 | EnemyKillScoreWeights[5] | 0x00418990 (Debrief_AddEnemyKillRows) |
| `0x0045EFF0` | `.data` | `0x5C7F0` | 1 | EnemyKillLabelSpriteIDs[5] | 0x00418990 (Debrief_AddEnemyKillRows) |
| `0x0045F008` | `.data` | `0x5C808` | 1 | ObjectScoreWeights[] | 0x00418C00 (Debrief_AddRecoveredObjectsRow) |
| `0x0045F028` | `.data` | `0x5C828` | 1 | DebriefColColors[3] | 0x00418D80 (Debrief_AddStatRow) |
| `0x0045F084` | `.data` | `0x5C884` | 1 | 'Time' | 0x004187C0 (Debrief_AddTimeRow) |
| `0x0045F08C` | `.data` | `0x5C88C` | 1 | '%1i:%s' | 0x00418890 (Debrief_FormatMinutesSeconds) |
| `0x0045F094` | `.data` | `0x5C894` | 1 | 'Mission Rating' | 0x004188F0 (Debrief_AddMissionRatingRow) |
| `0x0045F0C0` | `.data` | `0x5C8C0` | 1 | 'Kills' | 0x00418AA0 (Debrief_AddSingleUnitKillsRow) |
| `0x0045F0C8` | `.data` | `0x5C8C8` | 1 | 'Terminators Killed' | 0x00418B50 (Debrief_AddCasualtiesRow) |
| `0x0045F24C` | `.data` | `0x5CA4C` | 2 | 'SHVBBEST' | 0x00419410 (Save_LoadBestRecords), 0x00419430 (Save_StoreBestRecords) |
| `0x0045F258` | `.data` | `0x5CA58` | 1 | 'You must free some NVRAM' | 0x00419430 (Save_StoreBestRecords) |
| `0x0045F278` | `.data` | `0x5CA78` | 8 | primary IDirectDrawSurface; IDirectDraw_ptr; Primary IDirectDrawSurface pointer | 0x004040B0 (HalDDraw_CreatePrimaryAndBackBuffer), 0x00404540 (HalDDraw_LockSurface), 0x00404700 (HalDDraw_CopyScreenToSurface), 0x00408E50 (Hal_PresentAndPollInput) |
| `0x0045F27C` | `.data` | `0x5CA7C` | 7 | backbuffer IDirectDrawSurface; ddraw_primary_surface; DDraw backbuffer surface ptr | 0x004040B0 (HalDDraw_CreatePrimaryAndBackBuffer), 0x00404300 (HalDDraw_ClearBothBuffers), 0x00404610 (HalDDraw_PresentOffscreenToBack), 0x00408CB0 (Frontend_FadeOutScreen) |
| `0x0045F280` | `.data` | `0x5CA80` | 19 | 8-bit render offscreen surface; Backbuffer surface wrapper; DDrawPrimaryOrWorkSurf | 0x004024E0 (Tact_RenderOpenTransition), 0x00402590 (Tact_RenderFrame), 0x004025F0 (Tact_RenderCloseTransition), 0x00404700 (HalDDraw_CopyScreenToSurface) |
| `0x0045F284` | `.data` | `0x5CA84` | 9 | Pause background snapshot surface wrapper; ScannerSurface; ddraw_work_surface | 0x004088A0 (Frontend_ShowPromptAndWait), 0x00415FA0 (Mission_EnterPauseMenu), 0x00415FE0 (Mission_UpdatePauseMenu), 0x00416110 (Mission_EnterNetSyncWait) |
| `0x0045F288` | `.data` | `0x5CA88` | 12 | DDrawBackSurf; TacticalBackdropSurface; ddraw_bg_surface | 0x004088A0 (Frontend_ShowPromptAndWait), 0x00408CB0 (Frontend_FadeOutScreen), 0x00415760 (Mission_StartDeathStaticEffect), 0x00416280 (Mission_StartFadeOut) |
| `0x0045F28C` | `.data` | `0x5CA8C` | 6 | IDirectDraw instance; DirectDrawPtr; g_pDDraw | 0x00403EE0 (HalDDraw_InitDisplay), 0x004040B0 (HalDDraw_CreatePrimaryAndBackBuffer), 0x00404240 (HalDDraw_CreateOffscreenSurface), 0x0040EA10 (Game_InitStartup) |
| `0x0045F290` | `.data` | `0x5CA90` | 3 | MainPalettePtr; lpDDPalette; g_pDDPalette | 0x0040EA10 (Game_InitStartup), 0x00417550 (Hal_FlushDDrawPalette), 0x00429090 (Wall_LoadTilesetPaletteAndTables) |
| `0x0045F294` | `.data` | `0x5CA94` | 7 | IDirectSound_ptr; g_pDSound; IDirectSound instance | 0x00401290 (TGV_InitAudioStream), 0x0040A660 (SFX_InitPrimaryBuffer), 0x0040A790 (SFX_CreateBufferFromWav), 0x0040AA50 (SFX_Play) |
| `0x0045F298` | `.data` | `0x5CA98` | 6 | game registry HKEY handle; UserConfigRegKeyHandle; hRegSaveKey | 0x004053D0 (HalSys_RegDeleteValue), 0x004053F0 (HalSys_RegCreateZeroValue), 0x00405440 (HalSys_RegReadBinary), 0x00405470 (HalSys_RegWriteBinary) |
| `0x0045F29C` | `.data` | `0x5CA9C` | 14 | MissionEndedFlag; Mission ending flag; g_audio_timers_paused | 0x00408E50 (Hal_PresentAndPollInput), 0x0040B210 (Obj_OnDoorStateChanged), 0x0040B600 (Obj_OnTileBurned), 0x0040B8E0 (Obj_OnTerminatorDeath) |
| `0x0045F2D8` | `.data` | `0x5CAD8` | 1 | 'HulkClass' | 0x00419900 (Hal_CreateMainWindow) |
| `0x0045F2E8` | `.data` | `0x5CAE8` | 1 | Localized string table base | 0x00413520 (Frontend_BuildMenuPage) |
| `0x0045F2F0` | `.data` | `0x5CAF0` | 2 | Mission name string table, stride 0x18 | 0x004139A0 (Frontend_PopulateMissionRange), 0x00413A90 (Frontend_PopulateNetSessionList) |
| `0x0045F788` | `.data` | `0x5CF88` | 1 | CampaignMissionNames[] | 0x0040FD40 (CheatMenu_Run) |
| `0x0045F980` | `.data` | `0x5D180` | 1 | Mission squad-1 preset ID table | 0x00413310 (Frontend_InitMissionSquadRoster) |
| `0x0045F9C8` | `.data` | `0x5D1C8` | 1 | Mission squad-2 preset ID table | 0x00413310 (Frontend_InitMissionSquadRoster) |
| `0x0045FA10` | `.data` | `0x5D210` | 2 | Mission filename table, stride 9; MissionCodeNames[][9] | 0x00414930 (StartMission), 0x0041A9C0 (Mission_FormatLaunchArgs) |
| `0x0045FC88` | `.data` | `0x5D488` | 5 | MissionMetaFlags[]; Mission metadata/flags table, stride 4 | 0x004139A0 (Frontend_PopulateMissionRange), 0x00417FB0 (Debrief_RunMissionEnd), 0x00418280 (Debrief_ShowStandaloneStats), 0x0041A750 (Campaign_AdvanceMissionAndRoster) |
| `0x0045FE00` | `.data` | `0x5D600` | 1 | 'CMP01B' template | 0x0041A420 (Campaign_RunBriefingScreen) |
| `0x0045FE10` | `.data` | `0x5D610` | 1 | EyeAnimPatterns[4][8] | 0x0041A620 (Campaign_DrawTalkingHead) |
| `0x0045FE30` | `.data` | `0x5D630` | 1 | MouthAnimPatterns[4][8] | 0x0041A620 (Campaign_DrawTalkingHead) |
| `0x0045FE50` | `.data` | `0x5D650` | 1 | 'SHVOBA' | 0x00419DE0 (Campaign_ScanAndCreateFreshSlot) |
| `0x0045FE5C` | `.data` | `0x5D65C` | 1 | 'SHVOBA00' | 0x0041A090 (Campaign_FormatSlotName) |
| `0x0045FE68` | `.data` | `0x5D668` | 1 | '-' | 0x0041A9C0 (Mission_FormatLaunchArgs) |
| `0x0045FE7C` | `.data` | `0x5D67C` | 1 | 'Campaign\\' | 0x0041A420 (Campaign_RunBriefingScreen) |
| `0x0045FE88` | `.data` | `0x5D688` | 2 | 'HulkData\\Sound\\English\\'; String 'HulkData\Sound\English\' | 0x0041A420 (Campaign_RunBriefingScreen), 0x0041B5E0 (Voice_InitFastFiles) |
| `0x0045FEA0` | `.data` | `0x5D6A0` | 1 | 'Can\'t save game' | 0x0041A8E0 (Campaign_SaveSlot) |
| `0x0045FED8` | `.data` | `0x5D6D8` | 1 | VoiceDirPath | 0x0041AB30 (Voice_QueueClips) |
| `0x0045FEDC` | `.data` | `0x5D6DC` | 1 | VoiceVolume | 0x0041AB30 (Voice_QueueClips) |
| `0x0045FEE8` | `.data` | `0x5D6E8` | 2 | VoiceRateTable[]; Voice FastFile handles[5] | 0x0041AB30 (Voice_QueueClips), 0x0041B5E0 (Voice_InitFastFiles) |
| `0x0045FEFC` | `.data` | `0x5D6FC` | 1 | Campaign.FF FastFile handle | 0x0041B5E0 (Voice_InitFastFiles) |
| `0x0045FF00` | `.data` | `0x5D700` | 5 | VoiceEnabledFlag; g_voice_enabled_flag | 0x0041AAA0 (Voice_InitSystem), 0x0041AB30 (Voice_QueueClips), 0x0041AC90 (Voice_Disable), 0x0041ACA0 (Voice_EnableAndPrimeCooldown) |
| `0x0045FF58` | `.data` | `0x5D758` | 1 | VoicePhraseTemplates[][8] | 0x0041ADE0 (Voice_BuildAndPlayPhrase) |
| `0x004600A0` | `.data` | `0x5D8A0` | 1 | VoiceJunctionBaseTable[] | 0x0041ADE0 (Voice_BuildAndPlayPhrase) |
| `0x004600B0` | `.data` | `0x5D8B0` | 1 | 'CNST 000' | 0x0041ADE0 (Voice_BuildAndPlayPhrase) |
| `0x004600C0` | `.data` | `0x5D8C0` | 1 | 'NMBR 000' | 0x0041ADE0 (Voice_BuildAndPlayPhrase) |
| `0x004600D0` | `.data` | `0x5D8D0` | 1 | 'NAM? 000' | 0x0041ADE0 (Voice_BuildAndPlayPhrase) |
| `0x004600E0` | `.data` | `0x5D8E0` | 1 | 'JCTS 000' | 0x0041ADE0 (Voice_BuildAndPlayPhrase) |
| `0x004600F0` | `.data` | `0x5D8F0` | 1 | 'SPCH 000' | 0x0041ADE0 (Voice_BuildAndPlayPhrase) |
| `0x004600FC` | `.data` | `0x5D8FC` | 1 | Voice round-robin Terminator cursor | 0x0041B3F0 (Voice_ResolveSpeakerBank) |
| `0x00460100` | `.data` | `0x5D900` | 1 | String 'Campaign\Campaign.FF' | 0x0041B5E0 (Voice_InitFastFiles) |
| `0x00460118` | `.data` | `0x5D918` | 1 | Voice subdir/filename strings | 0x0041B5E0 (Voice_InitFastFiles) |
| `0x00460164` | `.data` | `0x5D964` | 1 | Pathfinder debug trace flag | 0x0041DFA0 (Nav_ExpandNode) |
| `0x00460168` | `.data` | `0x5D968` | 2 | Mission voice trigger flag: clear of bit 0x100000; One-shot mission sight trigger A | 0x0041BEF0 (Grid_BuildMapAndNavGraph), 0x0041CC50 (Scanner_UpdateTerminatorVision) |
| `0x0046016C` | `.data` | `0x5D96C` | 1 | g_first_contact_voice_pending | 0x0042AE10 (Voice_EvaluateThreatLevel) |
| `0x00460170` | `.data` | `0x5D970` | 2 | Mission voice trigger flag: spotted bit 0x100000; One-shot mission sight trigger B | 0x0041BEF0 (Grid_BuildMapAndNavGraph), 0x0041CC50 (Scanner_UpdateTerminatorVision) |
| `0x00460174` | `.data` | `0x5D974` | 2 | Solid-tile exclusion mask: 1 or 0x100001; TileVisibilityMask | 0x0041BEF0 (Grid_BuildMapAndNavGraph), 0x00435280 (Scanner_DrawMapTilesAndOverlays) |
| `0x00460220` | `.data` | `0x5DA20` | 2 | Close Assault anim frame count table[17] | 0x0041E9D0 (CloseAssault_InitAnimations), 0x0041EB80 (CloseAssault_RenderAnimFrame) |
| `0x00460334` | `.data` | `0x5DB34` | 1 | String 'HulkData\ca\closea.ccb' | 0x0041E9D0 (CloseAssault_InitAnimations) |
| `0x0046034C` | `.data` | `0x5DB4C` | 1 | Latched joystick released bitmask | 0x0041EDA0 (Hal_JoyPoll) |
| `0x00460350` | `.data` | `0x5DB50` | 2 | Latched joystick pressed bitmask; g_input_latched_a | 0x0041EDA0 (Hal_JoyPoll), 0x00427010 (Hal_PollInput) |
| `0x00460354` | `.data` | `0x5DB54` | 4 | AuxInputButtons; Current joystick held bitmask; g_input_held_a | 0x00418280 (Debrief_ShowStandaloneStats), 0x0041A1E0 (Campaign_SelectSlotAndBrief), 0x0041EDA0 (Hal_JoyPoll), 0x00427010 (Hal_PollInput) |
| `0x00460358` | `.data` | `0x5DB58` | 2 | 256-byte octant atan LUT; g_atan_octant_lut[256] | 0x0041EFF0 (Math_Atan2FixedUnused), 0x00429610 (Math_Atan2Fixed) |
| `0x00460470` | `.data` | `0x5DC70` | 1 | DefaultFont ASCII glyph index map | 0x0041F390 (Font_InitDefault) |
| `0x004604D0` | `.data` | `0x5DCD0` | 5 | tactical UI fade level 0..7; FontBaseShade | 0x00402490 (Tact_OpenScreen), 0x004024E0 (Tact_RenderOpenTransition), 0x004025F0 (Tact_RenderCloseTransition), 0x00403BC0 (Tact_DrawWidgets) |
| `0x004604D8` | `.data` | `0x5DCD8` | 3 | tactical fade palette state; DefaultFont descriptor; HudFontContext | 0x004026E0 (Tact_DrawHeaderText), 0x0041F390 (Font_InitDefault), 0x00436790 (Scanner_DrawTerminatorLabels) |
| `0x004604F8` | `.data` | `0x5DCF8` | 1 | "%d" format string | 0x0041F440 (Font_DrawFormattedText) |
| `0x00460500` | `.data` | `0x5DD00` | 3 | g_freezetime_unit_scale; Loaded mission data block, 0x1242c bytes | 0x004154C0 (LoadMission), 0x00430810 (FreezeTime_ResetMeter), 0x00430830 (FreezeTime_UpdateAndDraw) |
| `0x00460504` | `.data` | `0x5DD04` | 2 | Mission freeze-time/timer parameter 1; g_freezetime_recharge_rate | 0x00415610 (ScaleMissionDifficulty), 0x00430830 (FreezeTime_UpdateAndDraw) |
| `0x00460508` | `.data` | `0x5DD08` | 2 | Mission freeze-time/timer parameter 2; g_freezetime_drain_rate | 0x00415610 (ScaleMissionDifficulty), 0x00430830 (FreezeTime_UpdateAndDraw) |
| `0x0046050C` | `.data` | `0x5DD0C` | 35 | GridWidth; MapWidth; MapGridWidth | 0x0040B210 (Obj_OnDoorStateChanged), 0x0040B690 (Obj_AnyTileInRectHasFlag), 0x0040BF10 (Obj_IsBurnZoneVisible), 0x0040C220 (Flame_TrySpreadFromTile) |
| `0x00460510` | `.data` | `0x5DD10` | 5 | GridHeight; MapHeight; g_map_height | 0x0041BEF0 (Grid_BuildMapAndNavGraph), 0x0041C640 (Grid_ReadCellSafe), 0x0042B330 (Renderer_RebuildDoubleHeightFlags), 0x00435280 (Scanner_DrawMapTilesAndOverlays) |
| `0x00460518` | `.data` | `0x5DD18` | 23 | MapTileGrid; Main HulkGrid; MapGrid[] | 0x0040B210 (Obj_OnDoorStateChanged), 0x0040B690 (Obj_AnyTileInRectHasFlag), 0x0040CC30 (Proj_RaycastGrid), 0x0040E310 (Combat_ApplySplashDamage) |
| `0x00463FB0` | `.data` | `0x617B0` | 1 | Vent/secondary neighbor grid | 0x0041BEF0 (Grid_BuildMapAndNavGraph) |
| `0x00467A48` | `.data` | `0x65248` | 5 | g_map_tiles_aux; TileVisibilityGrid[]; Aux/visibility grid, offset +0x1D4C dwords | 0x0040BF10 (Obj_IsBurnZoneVisible), 0x0041BEF0 (Grid_BuildMapAndNavGraph), 0x0041C580 (UpdateGridOccupancy), 0x0042B330 (Renderer_RebuildDoubleHeightFlags) |
| `0x0046EF78` | `.data` | `0x6C778` | 13 | Doors[41]; Doors[41], stride 0x24; DoorsArray, stride 0x24 | 0x0041D3D0 (Nav_AddDoorGridCosts), 0x0041E330 (Combat_FindClosestTarget), 0x004267C0 (Object_PickupOrActivate), 0x0042CDE0 (Renderer_EmitTileContents) |
| `0x0046F540` | `.data` | `0x6CD40` | 5 | EntryPoints[15], stride 0x1c; StealerEntryPoints[15], stride 0x1C; Spawn/entry point array, stride 0x1C | 0x004103E0 (Stealer_InitMissionState), 0x00411040 (Stealer_PickWeightedEntryPoint), 0x004124F0 (Stealer_FindNearestEntryPoint), 0x0041BEF0 (Grid_BuildMapAndNavGraph) |
| `0x0046F6E8` | `.data` | `0x6CEE8` | 12 | Mission Objectives[12], stride 0x1c; Objectives[12], stride 0x1C; MissionZones[12] | 0x0040B870 (Obj_FindFirstByType), 0x0040B8A0 (Obj_FindNextByType), 0x0040BAF0 (Obj_EvaluateAll), 0x0040BE80 (Obj_SaveStateToBuffer) |
| `0x0046F838` | `.data` | `0x6D038` | 1 | ScriptOrderBuffers[10], stride 800 | 0x0041F9A0 (Term_InitRosterDefaults) |
| `0x00471778` | `.data` | `0x6EF78` | 17 | ScriptTracks[10]; ScriptTracks[10], stride 8 | 0x0041F7C0 (InitTerminators), 0x0041F9A0 (Term_InitRosterDefaults), 0x0041FB80 (Term_DeserializeCampaignEntry), 0x00421E40 (Orders_ExecuteCurrentOrder) |
| `0x0047177C` | `.data` | `0x6EF7C` | 1 | SquadOrderPtrs | 0x00436AA0 (Scanner_DrawOrderTargetMarker) |
| `0x004717C8` | `.data` | `0x6EFC8` | 1 | Mission stealer spawn mode 1-4 | 0x00410600 (Handle_EntryPoints_And_Stealers) |
| `0x004717CC` | `.data` | `0x6EFCC` | 1 | Spawn wave tick counter | 0x00410600 (Handle_EntryPoints_And_Stealers) |
| `0x004717D0` | `.data` | `0x6EFD0` | 2 | Current spawn wave interval, min 0x0f; Stealer wave interval | 0x00410600 (Handle_EntryPoints_And_Stealers), 0x00415610 (ScaleMissionDifficulty) |
| `0x004717D4` | `.data` | `0x6EFD4` | 2 | Spawn interval decrement per wave; Stealer wave interval decrement | 0x00410600 (Handle_EntryPoints_And_Stealers), 0x00415610 (ScaleMissionDifficulty) |
| `0x004717D8` | `.data` | `0x6EFD8` | 4 | StealerReinforcementBudget; Base wave spawn count | 0x004103E0 (Stealer_InitMissionState), 0x004105C0 (Stealer_ScaleSpawnBudget), 0x00410600 (Handle_EntryPoints_And_Stealers), 0x00415610 (ScaleMissionDifficulty) |
| `0x004717DC` | `.data` | `0x6EFDC` | 2 | Max active stealer cap for mode 2; Max active stealer cap | 0x00410600 (Handle_EntryPoints_And_Stealers), 0x00415610 (ScaleMissionDifficulty) |
| `0x004717E0` | `.data` | `0x6EFE0` | 17 | Stealers[20], stride 0x68; Stealers[20]; Stealers[], stride 0x68 | 0x0040B840 (Obj_AreNoStealersWithFlagAlive), 0x0040C7F0 (Proj_CheckEntityHits), 0x004103E0 (Stealer_InitMissionState), 0x00410E40 (Stealer_ReleaseAllTargetingUnit) |
| `0x00472000` | `.data` | `0x6F800` | 3 | Mission enemy/config bitfield; Mission enemy types bitfield; bits 0x1c00 | 0x00410980 (Stealer_EvaluateTargetPriorities), 0x00412DC0 (Stealer_RollSpawnEnemyType), 0x00414CC0 (Mission_BuildAssetLoadMask) |
| `0x00472008` | `.data` | `0x6F808` | 46 | Terminators[10]; Terminators[10], stride 0xB8; Terminators[10], stride 0xb8 | 0x00402AE0 (Tact_ClearTerminatorHighlights), 0x00403570 (Tact_ApplyPendingOrder), 0x00403B10 (Tact_CycleSelectedUnit), 0x00407340 (NetLobby_BuildSlotList) |
| `0x00472738` | `.data` | `0x6FF38` | 1 | CampaignCarryOffsetX | 0x0041FB80 (Term_DeserializeCampaignEntry) |
| `0x0047273C` | `.data` | `0x6FF3C` | 1 | CampaignCarryOffsetY | 0x0041FB80 (Term_DeserializeCampaignEntry) |
| `0x00472740` | `.data` | `0x6FF40` | 31 | Objects[10], stride 0x28; Objects[10]; Objects[], stride 0x28 | 0x00402B00 (Tact_ClearObjectHighlights), 0x00403530 (Tact_ClearOrderSlot), 0x004097B0 (Objects_InitMission), 0x00409970 (Objects_StampTileFlags) |
| `0x00472761` | `.data` | `0x6FF61` | 2 | mission object type table, stride 0x28; Objects[0].type | 0x00402710 (Tact_RefreshUnitPanel), 0x0040B4E0 (Obj_CountCarriedObjects) |
| `0x004728D8` | `.data` | `0x700D8` | 7 | Mission waypoint X coords[8]; SearchWaypointX[8]; object_random_spawn_x[8] | 0x004097B0 (Objects_InitMission), 0x00411D50 (Stealer_ChooseRetreatOrCoverTile), 0x00412470 (Stealer_FindNearestWaypoint), 0x004125C0 (Stealer_UpdatePsykerBossAI) |
| `0x004728F8` | `.data` | `0x700F8` | 7 | Mission waypoint Y coords[8]; SearchWaypointY[8]; object_random_spawn_y[8] | 0x004097B0 (Objects_InitMission), 0x00411D50 (Stealer_ChooseRetreatOrCoverTile), 0x00412470 (Stealer_FindNearestWaypoint), 0x004125C0 (Stealer_UpdatePsykerBossAI) |
| `0x00472918` | `.data` | `0x70118` | 1 | FlameSpreadAgeThreshold | 0x0040C0D0 (Flame_TickAll) |
| `0x0047291C` | `.data` | `0x7011C` | 1 | Hybrid spawn probability weight | 0x00412DC0 (Stealer_RollSpawnEnemyType) |
| `0x00472920` | `.data` | `0x70120` | 5 | g_mission_tileset_id; Mission ID / type; Game_Mode | 0x0041BEF0 (Grid_BuildMapAndNavGraph), 0x00427800 (Wall_Init), 0x00430330 (Renderer_TickAnimatedTextures), 0x004305B0 (Wall_BindTilesetStyleTable) |
| `0x00472924` | `.data` | `0x70124` | 1 | Base stealer aggression/skill rating | 0x00410740 (Stealer_SpawnWave) |
| `0x00472928` | `.data` | `0x70128` | 40 | MissionFlags; Mission_Flags; mission_flags | 0x00402490 (Tact_OpenScreen), 0x00402710 (Tact_RefreshUnitPanel), 0x004097B0 (Objects_InitMission), 0x00409C30 (Object_ApplyDamage) |
| `0x00472930` | `.data` | `0x70130` | 1 | NetplayCloseAssaultResultBits | 0x00424BA0 (CloseAssault_UpdateFSM) |
| `0x00472934` | `.data` | `0x70134` | 4 | RightHandWeaponAnimPtr | 0x00424460 (CloseAssault_HandlePlayerMeleeInput), 0x00424720 (CloseAssault_TriggerDoorBashSwing), 0x00424790 (Draw_FirstPerson_CloseCombat_Weapons), 0x00426CD0 (Term_SetPlayerControlled) |
| `0x00472938` | `.data` | `0x70138` | 4 | LeftHandWeaponAnimPtr | 0x00424460 (CloseAssault_HandlePlayerMeleeInput), 0x00424720 (CloseAssault_TriggerDoorBashSwing), 0x00424790 (Draw_FirstPerson_CloseCombat_Weapons), 0x00426CD0 (Term_SetPlayerControlled) |
| `0x00472D38` | `.data` | `0x70538` | 3 | CloseAssaultFSMTablePtr | 0x00424BA0 (CloseAssault_UpdateFSM), 0x00424EC0 (CloseAssault_SelectNextFSMState), 0x00424FB0 (CloseAssault_StartEngagement) |
| `0x00472D3C` | `.data` | `0x7053C` | 4 | MissionEventMask | 0x00421E40 (Orders_ExecuteCurrentOrder), 0x00425710 (Script_SetMissionEventFlags), 0x00425750 (Script_FastForwardInactiveTrack), 0x00425C50 (Script_UpdatePlayerGuidedOrders) |
| `0x00472D44` | `.data` | `0x70544` | 17 | AliveTerminatorCount; Living Terminator count; living Terminator count | 0x004025F0 (Tact_RenderCloseTransition), 0x004038D0 (Tact_IsOrderAvailable), 0x0040B8E0 (Obj_OnTerminatorDeath), 0x0040D260 (Weapon_PlayerFire) |
| `0x00472D48` | `.data` | `0x70548` | 6 | DeadTerminatorCount; g_squad_status_metric; Mission casualty count | 0x004158D0 (Mission_UpdateDeathStaticEffect), 0x00415E10 (Mission_RecordDebriefStats), 0x0041F7C0 (InitTerminators), 0x00420100 (Handle_Terminators) |
| `0x00472D4C` | `.data` | `0x7054C` | 3 | StealersKilledCount; Total mission enemy kills; g_enemy_pressure_metric | 0x0040B700 (Obj_OnStealerKilled), 0x00410BE0 (Stealer_Kill), 0x0042AD20 (Voice_CheckStealerPressure) |
| `0x00472D50` | `.data` | `0x70550` | 2 | SearchWaypointVisitCounts[8] | 0x0041F7C0 (InitTerminators), 0x00422DE0 (Orders_SelectNextSearchWaypoint) |
| `0x00472D70` | `.data` | `0x70570` | 1 | WalkCycleStepSpeeds[8] | 0x00420A70 (Term_MoveStep) |
| `0x00472D90` | `.data` | `0x70590` | 1 | WalkCycleBobOffsets[8] | 0x00420A70 (Term_MoveStep) |
| `0x00472DB0` | `.data` | `0x705B0` | 1 | WalkCycleAnimFrames[8] | 0x00420A70 (Term_MoveStep) |
| `0x00472DD8` | `.data` | `0x705D8` | 1 | StormShieldRaiseAnim | 0x00424FB0 (CloseAssault_StartEngagement) |
| `0x00473320` | `.data` | `0x70B20` | 1 | MeleeAttackAnimTable | 0x00424460 (CloseAssault_HandlePlayerMeleeInput) |
| `0x00473370` | `.data` | `0x70B70` | 1 | MeleeCounterAnimTable | 0x00424460 (CloseAssault_HandlePlayerMeleeInput) |
| `0x00473388` | `.data` | `0x70B88` | 1 | DoorBashAnimTablePtr | 0x00424720 (CloseAssault_TriggerDoorBashSwing) |
| `0x004733C0` | `.data` | `0x70BC0` | 1 | MeleeParryAnimTable | 0x00424460 (CloseAssault_HandlePlayerMeleeInput) |
| `0x00473410` | `.data` | `0x70C10` | 1 | MeleeTimedParryAnimTable | 0x00424460 (CloseAssault_HandlePlayerMeleeInput) |
| `0x004734B8` | `.data` | `0x70CB8` | 14 | input_buttons_pressed; Current input button bitmask; digital input edge bitmask | 0x00402F70 (Tact_Update), 0x00404870 (HalInput_PollFrame), 0x004079A0 (TGV_CheckSkipInput), 0x00408020 (Frontend_RunMenu) |
| `0x004734BC` | `.data` | `0x70CBC` | 3 | g_input_buttons_out; held digital input bitmask | 0x00404970 (HalInput_UpdateSoftwareCursor), 0x00427010 (Hal_PollInput), 0x004270A0 (Hal_ResetInputState) |
| `0x004734C0` | `.data` | `0x70CC0` | 2 | input_buttons_copy; g_input_repeat_state | 0x00408E50 (Hal_PresentAndPollInput), 0x004270A0 (Hal_ResetInputState) |
| `0x004734C4` | `.data` | `0x70CC4` | 1 | KeyReleasedMask | 0x004199E0 (Hal_WndProc) |
| `0x004734C8` | `.data` | `0x70CC8` | 3 | g_input_latched_b; KeyPressedMask | 0x004199E0 (Hal_WndProc), 0x00427010 (Hal_PollInput), 0x004270A0 (Hal_ResetInputState) |
| `0x004734CC` | `.data` | `0x70CCC` | 3 | MouseClickBitmask; g_input_latched_c | 0x00419570 (Hal_OnMouseLButtonDown), 0x00419630 (Hal_OnMouseRButtonDown), 0x00427010 (Hal_PollInput) |
| `0x004734D0` | `.data` | `0x70CD0` | 2 | g_input_prev_latched_c; Input_Pad1 | 0x00427010 (Hal_PollInput), 0x00433CF0 (Tact_UpdateAndDrawBriefingMap) |
| `0x004734D4` | `.data` | `0x70CD4` | 1 | g_input_mouse_or_aux | 0x004270A0 (Hal_ResetInputState) |
| `0x004734EC` | `.data` | `0x70CEC` | 1 | g_input_edge_out | 0x00427010 (Hal_PollInput) |
| `0x004734F0` | `.data` | `0x70CF0` | 5 | HeldInputButtons; g_input_held_b | 0x00418280 (Debrief_ShowStandaloneStats), 0x004196E0 (Hal_OnMouseMove), 0x00419BF0 (Hal_TranslateKeyEvent), 0x0041A1E0 (Campaign_SelectSlotAndBrief) |
| `0x00473520` | `.data` | `0x70D20` | 1 | g_draw_part_depth_nesting | 0x00428700 (Construct_Object) |
| `0x00473530` | `.data` | `0x70D30` | 1 | g_loaded_tileset_id | 0x00427800 (Wall_Init) |
| `0x00473534` | `.data` | `0x70D34` | 1 | g_tileset_wall_pack_handle | 0x00427800 (Wall_Init) |
| `0x00473538` | `.data` | `0x70D38` | 1 | g_tileset_door_pack_handle | 0x00427800 (Wall_Init) |
| `0x0047353C` | `.data` | `0x70D3C` | 1 | g_tileset_bg_pack_handle | 0x00427800 (Wall_Init) |
| `0x004735F0` | `.data` | `0x70DF0` | 1 | g_sprite_part_tables | 0x004270D0 (Sprites_LoadPartCCBs) |
| `0x00477BD8` | `.data` | `0x753D8` | 1 | g_rng_callsite_counts[64] | 0x00429BD0 (Math_RandTracked) |
| `0x00477CD4` | `.data` | `0x754D4` | 3 | g_is_ice_tileset_flag | 0x00427800 (Wall_Init), 0x00429090 (Wall_LoadTilesetPaletteAndTables), 0x00430260 (Renderer_ApplyDistanceLight) |
| `0x00477CD8` | `.data` | `0x754D8` | 2 | g_rng_local_state | 0x00429BD0 (Math_RandTracked), 0x00429C10 (Math_RandFast) |
| `0x00477D00` | `.data` | `0x75500` | 1 | g_mem_pool_c_bytes | 0x004299E0 (Hal_MemAllocTracked) |
| `0x00477D04` | `.data` | `0x75504` | 1 | g_mem_pool_8_bytes | 0x004299E0 (Hal_MemAllocTracked) |
| `0x00477D08` | `.data` | `0x75508` | 1 | g_mem_pool_4_bytes | 0x004299E0 (Hal_MemAllocTracked) |
| `0x00477D10` | `.data` | `0x75510` | 1 | fourcc 'CMAP' tag | 0x004043C0 (HalDDraw_LoadPaletteCMAP) |
| `0x00477EC8` | `.data` | `0x756C8` | 1 | g_map_editor_action_bits | 0x0042B430 (Draw_Hulk) |
| `0x00477ED8` | `.data` | `0x756D8` | 2 | g_voice_threat_level | 0x0042AA60 (Audio_InitAmbientAndTimers), 0x0042AE10 (Voice_EvaluateThreatLevel) |
| `0x00477EDC` | `.data` | `0x756DC` | 1 | g_voice_peak_threat_level | 0x0042AE10 (Voice_EvaluateThreatLevel) |
| `0x00477EE0` | `.data` | `0x756E0` | 2 | g_voice_best_clip_id | 0x0042AAD0 (Audio_UpdateAmbientAndVoiceMonitor), 0x0042AF90 (Voice_SubmitCandidate) |
| `0x00477EE4` | `.data` | `0x756E4` | 3 | g_voice_best_priority | 0x0042AAD0 (Audio_UpdateAmbientAndVoiceMonitor), 0x0042AF90 (Voice_SubmitCandidate), 0x0042B000 (Voice_OnKillEvent) |
| `0x00477EE8` | `.data` | `0x756E8` | 3 | g_voice_last_clip_id | 0x0042AA60 (Audio_InitAmbientAndTimers), 0x0042AAD0 (Audio_UpdateAmbientAndVoiceMonitor), 0x0042AF90 (Voice_SubmitCandidate) |
| `0x00477EEC` | `.data` | `0x756EC` | 1 | g_voice_max_priority_seen | 0x0042AF90 (Voice_SubmitCandidate) |
| `0x00477EF0` | `.data` | `0x756F0` | 2 | Special debrief parameter for outcome code 4; g_voice_pending_casualty_ptr | 0x00415E90 (Voice_PlayDebriefOutcome), 0x0042AA60 (Audio_InitAmbientAndTimers) |
| `0x00477EF4` | `.data` | `0x756F4` | 2 | g_voice_avenge_casualty_ptr | 0x0042AA60 (Audio_InitAmbientAndTimers), 0x0042B000 (Voice_OnKillEvent) |
| `0x00477EF8` | `.data` | `0x756F8` | 3 | MissionCommanderObjectivePtr; g_voice_pending_event_ptr | 0x004252F0 (Script_ReassignOnTerminatorDeath), 0x00425650 (Netplay_ReassignSquadCommander), 0x0042AA60 (Audio_InitAmbientAndTimers) |
| `0x00478128` | `.data` | `0x75928` | 4 | Voice cue descriptor array, stride 0x20; SpeechEventTable, stride 0x20; g_voice_clip_table | 0x00412C80 (Stealer_UpdateScannerAndProximityVoice), 0x00425890 (Script_AnnounceOrderAndWaypoint), 0x0042AAD0 (Audio_UpdateAmbientAndVoiceMonitor), 0x0042B090 (Voice_OnMarineDown) |
| `0x004782E8` | `.data` | `0x75AE8` | 1 | g_voice_player_down_desc | 0x0042B090 (Voice_OnMarineDown) |
| `0x004784A8` | `.data` | `0x75CA8` | 1 | g_voice_kill_std_desc | 0x0042B000 (Voice_OnKillEvent) |
| `0x004784C8` | `.data` | `0x75CC8` | 1 | g_voice_kill_special_desc | 0x0042B000 (Voice_OnKillEvent) |
| `0x00478508` | `.data` | `0x75D08` | 5 | VoiceCue_ObjComplete | 0x0040B210 (Obj_OnDoorStateChanged), 0x0040B350 (Obj_OnObjectMovedOrDropped), 0x0040B560 (Obj_OnSwitchToggled), 0x0040B600 (Obj_OnTileBurned) |
| `0x00478588` | `.data` | `0x75D88` | 1 | SpeechEvent_YieldWay | 0x00423DE0 (Orders_RequestFriendlyYield) |
| `0x004785A8` | `.data` | `0x75DA8` | 1 | SpeechEvent_OrderAck | 0x00422FB0 (Orders_BeginOrder) |
| `0x00478748` | `.data` | `0x75F48` | 1 | VoiceCue_WastingAmmo | 0x0040D260 (Weapon_PlayerFire) |
| `0x00478A48` | `.data` | `0x76248` | 1 | SpeechEvent_CloseAssaultEngaged | 0x004209B0 (CloseAssault_EngageStealer) |
| `0x00478A68` | `.data` | `0x76268` | 1 | SpeechEvent_SquadCloseAssault | 0x00424FB0 (CloseAssault_StartEngagement) |
| `0x00478A88` | `.data` | `0x76288` | 1 | SpeechEvent_AlreadyEngaged | 0x00424FB0 (CloseAssault_StartEngagement) |
| `0x00478AE8` | `.data` | `0x762E8` | 1 | Stealer blocked/flamer voice descriptor | 0x00412070 (Stealer_EnterWaitOrActionState) |
| `0x00478B68` | `.data` | `0x76368` | 1 | VoiceCue_Reloading | 0x0040E950 (Weapon_TryReload) |
| `0x00478B88` | `.data` | `0x76388` | 1 | voice_event_hazard_clearing | 0x0040A1F0 (Objects_UpdateHazardGauge) |
| `0x00478BA8` | `.data` | `0x763A8` | 1 | voice_event_hazard_warning | 0x0040A1F0 (Objects_UpdateHazardGauge) |
| `0x00478C08` | `.data` | `0x76408` | 1 | Voice_DoorLocked700 | 0x00433380 (Door_CanUnitPass) |
| `0x00478C28` | `.data` | `0x76428` | 1 | Voice_DoorSealed | 0x00433380 (Door_CanUnitPass) |
| `0x00478C68` | `.data` | `0x76468` | 2 | voice_event_object_pickup; SpeechEvent_ObjectPickedUp | 0x0040A080 (Object_OnUnitEnterTile), 0x00426BF0 (Object_RemoveFromMapOnPickup) |
| `0x00478C88` | `.data` | `0x76488` | 1 | voice_event_object_found | 0x0040A080 (Object_OnUnitEnterTile) |
| `0x00478CC8` | `.data` | `0x764C8` | 1 | SpeechEvent_ObjectSpotted | 0x004242E0 (Orders_ScanAndOverwatchFire) |
| `0x00478CE8` | `.data` | `0x764E8` | 1 | SpeechEvent_ZoneEntered | 0x00423AA0 (Move_OnEnterTile) |
| `0x00478D28` | `.data` | `0x76528` | 1 | Hybrid sighted voice descriptor | 0x00411F10 (Stealer_HybridTryRangedAttack) |
| `0x00478D68` | `.data` | `0x76568` | 1 | Voice_DoorClosed200 | 0x00433630 (Door_Close) |
| `0x00478D88` | `.data` | `0x76588` | 1 | Voice_DoorClosed300 | 0x00433630 (Door_Close) |
| `0x00478DA8` | `.data` | `0x765A8` | 1 | Voice_StealerBreach | 0x00433380 (Door_CanUnitPass) |
| `0x00478E48` | `.data` | `0x76648` | 1 | g_voice_avenge_kill_desc | 0x0042B000 (Voice_OnKillEvent) |
| `0x00478E68` | `.data` | `0x76668` | 3 | VoiceCue_ObjIncomplete | 0x0040B210 (Obj_OnDoorStateChanged), 0x0040B350 (Obj_OnObjectMovedOrDropped), 0x0040B560 (Obj_OnSwitchToggled) |
| `0x00478E88` | `.data` | `0x76688` | 1 | Mission speech event descriptor A | 0x0041CC50 (Scanner_UpdateTerminatorVision) |
| `0x00478F48` | `.data` | `0x76748` | 1 | Mission speech event descriptor B | 0x0041CC50 (Scanner_UpdateTerminatorVision) |
| `0x00478F88` | `.data` | `0x76788` | 1 | g_ambient_drone_voice_handle | 0x0042AAD0 (Audio_UpdateAmbientAndVoiceMonitor) |
| `0x00478FA0` | `.data` | `0x767A0` | 1 | g_progress_voice_ids | 0x0042AD90 (Voice_CheckMissionProgress) |
| `0x00478FA8` | `.data` | `0x767A8` | 1 | g_threat_voice_ids | 0x0042AE10 (Voice_EvaluateThreatLevel) |
| `0x00479214` | `.data` | `0x76A14` | 1 | g_map_row_stride_neg | 0x0042B8D0 (Renderer_InitSceneBuffers) |
| `0x0047921C` | `.data` | `0x76A1C` | 1 | g_map_row_stride_pos | 0x0042B8D0 (Renderer_InitSceneBuffers) |
| `0x00479230` | `.data` | `0x76A30` | 1 | g_wall_geom_flat | 0x0042B850 (Renderer_InitWallTemplates) |
| `0x00479270` | `.data` | `0x76A70` | 1 | g_wall_geom_alt | 0x0042B850 (Renderer_InitWallTemplates) |
| `0x00479688` | `.data` | `0x76E88` | 4 | g_wall_template_ptrs[17] | 0x0042B850 (Renderer_InitWallTemplates), 0x0042C510 (Renderer_EmitWallOrDoor), 0x004303A0 (Renderer_SliceCurvedWallCels), 0x004305B0 (Wall_BindTilesetStyleTable) |
| `0x00479708` | `.data` | `0x76F08` | 1 | g_ray_target_table | 0x0042B9F0 (Renderer_CastVisibilityRays) |
| `0x0047A070` | `.data` | `0x77870` | 3 | DPlay_AppGuid | 0x004311E0 (DPlay_HostSession), 0x004312F0 (DPlay_EnumSessions), 0x00431960 (DPlay_JoinSession) |
| `0x0047A080` | `.data` | `0x77880` | 18 | lpDirectPlay; g_pDirectPlay | 0x00430980 (Net_PollAndExchangeTick), 0x00430D40 (Net_RequestMissingTicks), 0x00430DC0 (Net_SendReceiveAllBarrier), 0x00431170 (DPlay_CreateProvider) |
| `0x0047A084` | `.data` | `0x77884` | 13 | DPlay_LocalPlayerId; g_local_dpid | 0x00430980 (Net_PollAndExchangeTick), 0x00430D40 (Net_RequestMissingTicks), 0x00430DC0 (Net_SendReceiveAllBarrier), 0x00431510 (DPlay_SargeLobbyPoll) |
| `0x0047A088` | `.data` | `0x77888` | 7 | DPlay_HostPlayerId | 0x00431420 (DPlay_EnumPlayers), 0x00431760 (DPlay_TermLobbyPoll), 0x00431A30 (DPlay_PollLobby), 0x00431B30 (DPlay_CalibrateNetworkLatency) |
| `0x0047A960` | `.data` | `0x78160` | 1 | str_dot_lbm | 0x004328B0 (Lbm_LoadArtFile) |
| `0x0047A968` | `.data` | `0x78168` | 1 | str_HulkData_Art | 0x004328B0 (Lbm_LoadArtFile) |
| `0x0047A98C` | `.data` | `0x7818C` | 6 | PlayerTerminatorIndex; controlled Terminator index; Controlled Terminator slot index | 0x00402490 (Tact_OpenScreen), 0x00416390 (Mission_PollAndSyncInput), 0x0041F9A0 (Term_InitRosterDefaults), 0x004202A0 (Update_Single_Terminator) |
| `0x0047A994` | `.data` | `0x78194` | 21 | Global game tick counter; GameTickCounter; global_frame_counter | 0x00403BC0 (Tact_DrawWidgets), 0x00408020 (Frontend_RunMenu), 0x00409BC0 (Object_TickForceField), 0x0040A1F0 (Objects_UpdateHazardGauge) |
| `0x0047A998` | `.data` | `0x78198` | 2 | TacticalOpenFlag | 0x004345B0 (Tact_EnterFreezeTimeMode), 0x00434610 (Tact_EnterRealTimeMode) |
| `0x0047A99C` | `.data` | `0x7819C` | 3 | CloseAssaultOverlayActiveFlag; Close assault active flag | 0x00415370 (Mission_ShutdownAndDebrief), 0x00424F70 (CloseAssault_EndPlayerEngagement), 0x00424FB0 (CloseAssault_StartEngagement) |
| `0x0047A9A0` | `.data` | `0x781A0` | 1 | CloseAssaultOverlayCountdown | 0x00424FB0 (CloseAssault_StartEngagement) |
| `0x0047A9A4` | `.data` | `0x781A4` | 37 | PlayerTerminatorPtr; Player-controlled Terminator pointer; ViewedTerminatorPtr | 0x00402490 (Tact_OpenScreen), 0x0040A080 (Object_OnUnitEnterTile), 0x0040AF30 (SFX_CalcSpatialVolume), 0x0040D350 (Weapon_Fire) |
| `0x0047A9A8` | `.data` | `0x781A8` | 4 | SquadCommanderPtr; Selected/controlled Terminator ptr | 0x0041B3F0 (Voice_ResolveSpeakerBank), 0x004252F0 (Script_ReassignOnTerminatorDeath), 0x00425650 (Netplay_ReassignSquadCommander), 0x00426CD0 (Term_SetPlayerControlled) |
| `0x0047A9B0` | `.data` | `0x781B0` | 15 | OrderQueues[10][5]; Terminator order queues[10], stride 0x50; OrderQueues[10][5], 0x50 bytes/unit | 0x00402710 (Tact_RefreshUnitPanel), 0x00403570 (Tact_ApplyPendingOrder), 0x00403A30 (Tact_WillUnitHoldObject), 0x0041F7C0 (InitTerminators) |
| `0x0047ACD0` | `.data` | `0x784D0` | 4 | TerminatorNames[10][10]; Terminator name table, stride 10 | 0x00402710 (Tact_RefreshUnitPanel), 0x0041F7C0 (InitTerminators), 0x00436790 (Scanner_DrawTerminatorLabels), 0x00437EC0 (Hud_UpdateWeaponAndStatusBar) |
| `0x0047ADE8` | `.data` | `0x785E8` | 1 | TerminatorPortraitIDs | 0x0041F7C0 (InitTerminators) |
| `0x0047AE18` | `.data` | `0x78618` | 6 | OrderOpcodeFlags[21]; order flags table: bit 0=moves tile, bit 1=terminal | 0x00402B20 (Tact_RebuildOrderQueueUI), 0x00421E40 (Orders_ExecuteCurrentOrder), 0x00423D00 (Orders_CheckFriendlyBlock), 0x00423DE0 (Orders_RequestFriendlyYield) |
| `0x0047AE30` | `.data` | `0x78630` | 2 | order icon ID table | 0x00402B20 (Tact_RebuildOrderQueueUI), 0x00403A80 (Tact_GetOrderIconId) |
| `0x0047AE48` | `.data` | `0x78648` | 3 | order target-mode table 0..6; OrderTargetKindTable | 0x00402B20 (Tact_RebuildOrderQueueUI), 0x00403660 (Tact_BuildOrderPacket), 0x00436AA0 (Scanner_DrawOrderTargetMarker) |
| `0x0047AE60` | `.data` | `0x78660` | 1 | HudWidgetDescriptors[7] | 0x00437EC0 (Hud_UpdateWeaponAndStatusBar) |
| `0x0047AEF0` | `.data` | `0x786F0` | 1 | MiniSweepDeltaTable[32] | 0x00434F50 (Scanner_StepMiniSweepQuad) |
| `0x0047AF70` | `.data` | `0x78770` | 1 | menu_single_item_mode | 0x00408020 (Frontend_RunMenu) |
| `0x0047AF74` | `.data` | `0x78774` | 1 | ShowTermNamesFlag | 0x00436650 (Scanner_DrawTerminators) |
| `0x0047AF7C` | `.data` | `0x7877C` | 3 | ScannerTilePixelSize | 0x00434790 (Scanner_InitAssets), 0x00437A50 (Scanner_RebuildTileCacheForZoom), 0x004380A0 (Scanner_BuildTileBitmapPointers) |
| `0x0047AF80` | `.data` | `0x78780` | 1 | ScannerSweepPhase | 0x00434F50 (Scanner_StepMiniSweepQuad) |
| `0x0047AF84` | `.data` | `0x78784` | 4 | ScannerAngle; Tact_RotationAngle | 0x00433F70 (Tact_UpdateStateAndDrawScanner), 0x00434950 (Scanner_RenderSurface), 0x00437030 (Scanner_UpdateCamera), 0x00437370 (Scanner_PanByScreenDelta) |
| `0x0047AF88` | `.data` | `0x78788` | 2 | TargetScannerAngle | 0x00434670 (Tact_ExitToFirstPerson), 0x00437AF0 (Scanner_UnlockFollow) |
| `0x0047AF90` | `.data` | `0x78790` | 3 | Tactical map default zoom; Tact_MinZoomScale; ScannerMinScale | 0x0041BEF0 (Grid_BuildMapAndNavGraph), 0x00433CF0 (Tact_UpdateAndDrawBriefingMap), 0x004382B0 (Scanner_ResetBriefingView) |
| `0x0047AF94` | `.data` | `0x78794` | 4 | ScannerCamX | 0x00434950 (Scanner_RenderSurface), 0x00434D20 (Scanner_RenderBriefingMap), 0x00437370 (Scanner_PanByScreenDelta), 0x004374A0 (Scanner_IsPanComplete) |
| `0x0047AF98` | `.data` | `0x78798` | 4 | ScannerCamY | 0x00434950 (Scanner_RenderSurface), 0x00434D20 (Scanner_RenderBriefingMap), 0x00437370 (Scanner_PanByScreenDelta), 0x004374A0 (Scanner_IsPanComplete) |
| `0x0047AF9C` | `.data` | `0x7879C` | 11 | ScannerTileScale; Tact_ZoomScale | 0x00433CF0 (Tact_UpdateAndDrawBriefingMap), 0x00433E00 (Tact_InitBriefingMapState), 0x00433E80 (Scanner_InitMissionState), 0x00433F70 (Tact_UpdateStateAndDrawScanner) |
| `0x0047AFA4` | `.data` | `0x787A4` | 10 | ScannerHalfSize; Tact_ViewSize; scanner radius 16.16 fixed | 0x00404DE0 (HalInput_HitTestScannerRegion), 0x00433E00 (Tact_InitBriefingMapState), 0x00433E80 (Scanner_InitMissionState), 0x00433F70 (Tact_UpdateStateAndDrawScanner) |
| `0x0047AFA8` | `.data` | `0x787A8` | 1 | ScannerExpandStep | 0x004377C0 (Scanner_StepViewportExpand) |
| `0x0047AFAC` | `.data` | `0x787AC` | 1 | ScannerShrinkStep | 0x004377E0 (Scanner_StepViewportShrink) |
| `0x0047AFB0` | `.data` | `0x787B0` | 3 | ScannerViewSpan | 0x00435E10 (Scanner_WorldToScreenQuad), 0x00437800 (Scanner_UpdateViewportQuads), 0x00437A50 (Scanner_RebuildTileCacheForZoom) |
| `0x0047AFC0` | `.data` | `0x787C0` | 1 | ScannerDestQuad[8] | 0x00437800 (Scanner_UpdateViewportQuads) |
| `0x0047AFE0` | `.data` | `0x787E0` | 1 | ScannerClearQuad[8] | 0x00437800 (Scanner_UpdateViewportQuads) |
| `0x0047B000` | `.data` | `0x78800` | 1 | Scanner_QuadBounds | 0x00433E80 (Scanner_InitMissionState) |
| `0x0047B020` | `.data` | `0x78820` | 17 | TacticalModeState; Tact_State; FreezeTimeActiveFlag | 0x00415C90 (Mission_ApplyScreenShake), 0x00416390 (Mission_PollAndSyncInput), 0x00419570 (Hal_OnMouseLButtonDown), 0x00424A00 (CloseAssault_StepStealerOverlay) |
| `0x0047B024` | `.data` | `0x78824` | 2 | Synced network tactical/map view state; CurrentViewMode | 0x00416390 (Mission_PollAndSyncInput), 0x004242E0 (Orders_ScanAndOverwatchFire) |
| `0x0047B028` | `.data` | `0x78828` | 7 | ScannerFollowMode; Tact_ViewMode | 0x00433E00 (Tact_InitBriefingMapState), 0x00436D70 (Scanner_DrawDirectionArrow), 0x00437030 (Scanner_UpdateCamera), 0x00437440 (Scanner_RecenterOnViewedUnit) |
| `0x0047B02C` | `.data` | `0x7882C` | 4 | ScannerFollowEntity | 0x00436D70 (Scanner_DrawDirectionArrow), 0x00437030 (Scanner_UpdateCamera), 0x00437AD0 (Scanner_LockFollowEntity), 0x00437AF0 (Scanner_UnlockFollow) |
| `0x0047B030` | `.data` | `0x78830` | 2 | PanStepX | 0x00437030 (Scanner_UpdateCamera), 0x00437E60 (Scanner_StartTimedPan) |
| `0x0047B034` | `.data` | `0x78834` | 2 | PanStepY | 0x00437030 (Scanner_UpdateCamera), 0x00437E60 (Scanner_StartTimedPan) |
| `0x0047B038` | `.data` | `0x78838` | 1 | ScannerAssetTable | 0x00434790 (Scanner_InitAssets) |
| `0x0047B0F0` | `.data` | `0x788F0` | 1 | "Scanner" asset name | 0x00434790 (Scanner_InitAssets) |
| `0x0047B118` | `.data` | `0x78918` | 2 | ImaAdpcmDeltaTable[89*16] | 0x00438304 (Audio_DecodeImaAdpcmMono), 0x004383B5 (Audio_DecodeImaAdpcmStereo) |
| `0x0047C758` | `.data` | `0x79F58` | 2 | ImaAdpcmIndexAdjTable[8] | 0x00438304 (Audio_DecodeImaAdpcmMono), 0x004383B5 (Audio_DecodeImaAdpcmStereo) |
| `0x0047C778` | `.data` | `0x79F78` | 1 | StereoAdpcmScratch[4] | 0x004383B5 (Audio_DecodeImaAdpcmStereo) |
| `0x0047C788` | `.data` | `0x79F88` | 1 | QuadCelBodyPtr | 0x00438592 (Raster_DrawAffineQuadCel) |
| `0x0047C790` | `.data` | `0x79F90` | 2 | QuadMinY | 0x00438592 (Raster_DrawAffineQuadCel), 0x004386FF (Raster_ScanConvertQuadEdge) |
| `0x0047C794` | `.data` | `0x79F94` | 2 | QuadMaxY | 0x00438592 (Raster_DrawAffineQuadCel), 0x004386FF (Raster_ScanConvertQuadEdge) |
| `0x0047C79C` | `.data` | `0x79F9C` | 1 | EdgeSideOffset | 0x004386FF (Raster_ScanConvertQuadEdge) |
| `0x0047C7E4` | `.data` | `0x79FE4` | 2 | QuadFlags | 0x00438592 (Raster_DrawAffineQuadCel), 0x0043899D (Raster_DrawAffineSpan) |
| `0x0047C7E8` | `.data` | `0x79FE8` | 1 | LucThreshold | 0x0043899D (Raster_DrawAffineSpan) |
| `0x0047C7EC` | `.data` | `0x79FEC` | 1 | LucTablePtr | 0x0043899D (Raster_DrawAffineSpan) |
| `0x0047C7F0` | `.data` | `0x79FF0` | 2 | QuadPlutPtr | 0x00438592 (Raster_DrawAffineQuadCel), 0x0043899D (Raster_DrawAffineSpan) |
| `0x0047C814` | `.data` | `0x7A014` | 1 | TexStepCarryTable[4] | 0x0043899D (Raster_DrawAffineSpan) |
| `0x0047C824` | `.data` | `0x7A024` | 1 | ActiveScreenDesc | 0x00438540 (Raster_SetScreenDesc) |
| `0x0047C834` | `.data` | `0x7A034` | 2 | ScreenHeightFx | 0x004386FF (Raster_ScanConvertQuadEdge), 0x0043971B (Raster_DrawWallAndFloorQuadCel) |
| `0x0047C838` | `.data` | `0x7A038` | 3 | ScreenWidthFx | 0x0043899D (Raster_DrawAffineSpan), 0x0043971B (Raster_DrawWallAndFloorQuadCel), 0x00445E6E (Raster_AdvanceWallQuadEdge) |
| `0x0047C844` | `.data` | `0x7A044` | 1 | Cel_ViewportYOffset | 0x004338E0 (DrawCel) |
| `0x0047C848` | `.data` | `0x7A048` | 6 | ScanlineDescPtrs[] | 0x00438540 (Raster_SetScreenDesc), 0x00438592 (Raster_DrawAffineQuadCel), 0x004386FF (Raster_ScanConvertQuadEdge), 0x0043971B (Raster_DrawWallAndFloorQuadCel) |
| `0x0047CC08` | `.data` | `0x7A408` | 1 | ScanlineDescPool[] | 0x00438540 (Raster_SetScreenDesc) |
| `0x0047EE84` | `.data` | `0x7C684` | 1 | IlbmScanlineBuf[320] | 0x004395EC (Sprites_DecodeIlbmPlanar320x240) |
| `0x0047F008` | `.data` | `0x7C808` | 1 | EdgeTexPtrStep | 0x00445D23 (Raster_InitWallQuadEdge) |
| `0x0047F00C` | `.data` | `0x7C80C` | 1 | EdgeTexStartPtr | 0x00445D23 (Raster_InitWallQuadEdge) |
| `0x0047F010` | `.data` | `0x7C810` | 1 | EdgeTexEndPtr | 0x00445D23 (Raster_InitWallQuadEdge) |
| `0x0047F02C` | `.data` | `0x7C82C` | 1 | ClampedEdgeY | 0x00445E6E (Raster_AdvanceWallQuadEdge) |
| `0x0047F030` | `.data` | `0x7C830` | 1 | TexGridLineDy | 0x00445F70 (Raster_EnqueueTexGridLine) |
| `0x0047F034` | `.data` | `0x7C834` | 2 | QuadEdge0; QuadEdges[4] | 0x004396D8 (Raster_InitWallQuadEdgeLinks), 0x0043971B (Raster_DrawWallAndFloorQuadCel) |
| `0x0047F078` | `.data` | `0x7C878` | 1 | Raster_ClipEdgeTable | 0x004338D0 (Raster_InitClipTableThunk) |
| `0x0047F080` | `.data` | `0x7C880` | 1 | QuadEdge1 | 0x004396D8 (Raster_InitWallQuadEdgeLinks) |
| `0x0047F0CC` | `.data` | `0x7C8CC` | 1 | QuadEdge2 | 0x004396D8 (Raster_InitWallQuadEdgeLinks) |
| `0x0047F118` | `.data` | `0x7C918` | 1 | QuadEdge3 | 0x004396D8 (Raster_InitWallQuadEdgeLinks) |
| `0x0047F164` | `.data` | `0x7C964` | 2 | QuadAxisListU | 0x004396D8 (Raster_InitWallQuadEdgeLinks), 0x0043971B (Raster_DrawWallAndFloorQuadCel) |
| `0x0047F188` | `.data` | `0x7C988` | 2 | QuadAxisListV | 0x004396D8 (Raster_InitWallQuadEdgeLinks), 0x0043971B (Raster_DrawWallAndFloorQuadCel) |
| `0x004811CC` | `.data` | `0x7E9CC` | 2 | BppBitMaskTable[8] | 0x004460AC (Raster_BlitCelUnscaled), 0x0044672F (Raster_BlitCelScaled) |
| `0x004811D4` | `.data` | `0x7E9D4` | 1 | ScaledRowOffsetTable | 0x0044672F (Raster_BlitCelScaled) |
| `0x004816D4` | `.data` | `0x7EED4` | 1 | BlitDstX | 0x004460AC (Raster_BlitCelUnscaled) |
| `0x004816D8` | `.data` | `0x7EED8` | 1 | BlitDstY | 0x004460AC (Raster_BlitCelUnscaled) |
| `0x004816F8` | `.data` | `0x7EEF8` | 1 | BlitLucThreshold | 0x0044672F (Raster_BlitCelScaled) |
| `0x004816FC` | `.data` | `0x7EEFC` | 2 | BlitLucPtr | 0x004460AC (Raster_BlitCelUnscaled), 0x0044672F (Raster_BlitCelScaled) |
| `0x00481700` | `.data` | `0x7EF00` | 3 | BlitPlutPtr; ActivePlutPtr | 0x0043971B (Raster_DrawWallAndFloorQuadCel), 0x004460AC (Raster_BlitCelUnscaled), 0x0044672F (Raster_BlitCelScaled) |
| `0x004836B0` | `.data` | `0x80EB0` | 2 | btree_node_flags_ptr | 0x00406330 (FastFile_DecompressBTree), 0x004064F0 (FastFile_BTreeEmitByte) |
| `0x004836B4` | `.data` | `0x80EB4` | 2 | btree_right_table_ptr | 0x00406330 (FastFile_DecompressBTree), 0x004064F0 (FastFile_BTreeEmitByte) |
| `0x004836B8` | `.data` | `0x80EB8` | 2 | btree_left_table_ptr | 0x00406330 (FastFile_DecompressBTree), 0x004064F0 (FastFile_BTreeEmitByte) |
| `0x004836BC` | `.data` | `0x80EBC` | 2 | btree_dst_ptr | 0x00406330 (FastFile_DecompressBTree), 0x004064F0 (FastFile_BTreeEmitByte) |
| `0x004836C0` | `.data` | `0x80EC0` | 1 | btree_src_ptr | 0x00406330 (FastFile_DecompressBTree) |
| `0x004838A8` | `.bss` | `–` | 1 | tgv_keyframe_seen_flag | 0x00407A80 (TGV_DecodeNextFrame) |
| `0x00483BB0` | `.bss` | `–` | 1 | tgv_work_buffer | 0x00407950 (TGV_StopAndCleanup) |
| `0x00483BB4` | `.bss` | `–` | 1 | tgv_frame_index | 0x00407780 (TGV_RunPlaybackLoop) |
| `0x00483BB8` | `.bss` | `–` | 1 | tgv_last_decode_result | 0x00407A80 (TGV_DecodeNextFrame) |
| `0x00483BC8` | `.bss` | `–` | 1 | tgv_preload_path_buf | 0x00408A60 (TGV_PreloadNamedMovie) |
| `0x00483C18` | `.bss` | `–` | 1 | tgv_play_path_buf | 0x00408B70 (TGV_PlayNamedMovie) |
| `0x00483C68` | `.bss` | `–` | 1 | NextTimerWarningMs | 0x0040BAF0 (Obj_EvaluateAll) |
| `0x00483C6C` | `.bss` | `–` | 1 | Monotonic frame counter | 0x004166B0 (Hal_WaitFramePacing) |
| `0x00483C70` | `.bss` | `–` | 1 | CachedPaletteFade | 0x004174B0 (Hal_SetPaletteFade) |
| `0x00483C74` | `.bss` | `–` | 1 | SecDigitsScratch | 0x00418890 (Debrief_FormatMinutesSeconds) |
| `0x00483C78` | `.bss` | `–` | 1 | FormattedSlotNameBuf | 0x0041A090 (Campaign_FormatSlotName) |
| `0x00483C8C` | `.bss` | `–` | 1 | g_ambient_pitch_dir | 0x0042AAD0 (Audio_UpdateAmbientAndVoiceMonitor) |
| `0x00483C90` | `.bss` | `–` | 1 | g_tracker_interval | 0x0042B0D0 (Audio_MotionTrackerTimerProc) |
| `0x00483C94` | `.bss` | `–` | 1 | g_ambient_pitch_val | 0x0042AAD0 (Audio_UpdateAmbientAndVoiceMonitor) |
| `0x00483C98` | `.bss` | `–` | 1 | g_tracker_pitch | 0x0042B0D0 (Audio_MotionTrackerTimerProc) |
| `0x00483C9C` | `.bss` | `–` | 1 | DPlay_LastBroadcastClock | 0x00431510 (DPlay_SargeLobbyPoll) |
| `0x00483CA8` | `.bss` | `–` | 1 | ScratchScreenQuad[8] | 0x00435E10 (Scanner_WorldToScreenQuad) |
| `0x00483E4C` | `.bss` | `–` | 1 | DirectionArrowCel | 0x00436D70 (Scanner_DrawDirectionArrow) |
| `0x00483E54` | `.bss` | `–` | 3 | PanTargetX | 0x00437030 (Scanner_UpdateCamera), 0x004374A0 (Scanner_IsPanComplete), 0x00437E60 (Scanner_StartTimedPan) |
| `0x00483E58` | `.bss` | `–` | 3 | PanTargetY | 0x00437030 (Scanner_UpdateCamera), 0x004374A0 (Scanner_IsPanComplete), 0x00437E60 (Scanner_StartTimedPan) |
| `0x00483E5C` | `.bss` | `–` | 1 | MiniStealerCel | 0x00436E80 (Scanner_DrawGenestealers) |
| `0x00483E60` | `.bss` | `–` | 3 | ScannerViewMinX | 0x00435280 (Scanner_DrawMapTilesAndOverlays), 0x00435E10 (Scanner_WorldToScreenQuad), 0x00437D20 (Tact_ScreenCursorToWorldPos) |
| `0x00483E64` | `.bss` | `–` | 3 | ScannerViewMinY | 0x00435280 (Scanner_DrawMapTilesAndOverlays), 0x00435E10 (Scanner_WorldToScreenQuad), 0x00437D20 (Tact_ScreenCursorToWorldPos) |
| `0x00483E68` | `.bss` | `–` | 3 | ScannerTileBitmapBuf | 0x00434790 (Scanner_InitAssets), 0x00437A50 (Scanner_RebuildTileCacheForZoom), 0x004380A0 (Scanner_BuildTileBitmapPointers) |
| `0x00483E80` | `.bss` | `–` | 1 | tactical border frame cel ptr | 0x00402E40 (Tact_DrawBorderFrame) |
| `0x00483E88` | `.bss` | `–` | 1 | LastProjScreenX | 0x00435E10 (Scanner_WorldToScreenQuad) |
| `0x00483E8C` | `.bss` | `–` | 1 | LastProjScreenY | 0x00435E10 (Scanner_WorldToScreenQuad) |
| `0x00483E90` | `.bss` | `–` | 1 | weapon_icon_cel_template | 0x00406C20 (NetLobby_InitUI) |
| `0x00483E94` | `.bss` | `–` | 1 | MiniStealerFramesBase | 0x00436E80 (Scanner_DrawGenestealers) |
| `0x00483E98` | `.bss` | `–` | 1 | ObjectIconCel | 0x00436390 (Scanner_DrawMissionObjects) |
| `0x00483E9C` | `.bss` | `–` | 1 | ScannerFrameBrightness | 0x004380D0 (Scanner_DrawBriefingFrame) |
| `0x00483EA0` | `.bss` | `–` | 2 | tactical meter background cel ptr | 0x00405170 (Tact_InitIconCels), 0x00405270 (Tact_DrawMeterBar) |
| `0x00483EA4` | `.bss` | `–` | 1 | TactStealerFramesBase | 0x00436E80 (Scanner_DrawGenestealers) |
| `0x00483EA8` | `.bss` | `–` | 4 | TacticalFadeLevel; Background dim/blend level 0..7; Tact_FreezeFadeCounter | 0x00415160 (Mission_PostFrameAndModeCheck), 0x00433F70 (Tact_UpdateStateAndDrawScanner), 0x004345B0 (Tact_EnterFreezeTimeMode), 0x00434610 (Tact_EnterRealTimeMode) |
| `0x00483EAC` | `.bss` | `–` | 1 | Tact_RestrictedModeFlag | 0x00433E80 (Scanner_InitMissionState) |
| `0x00483EB0` | `.bss` | `–` | 3 | PanHoldTimer | 0x00437030 (Scanner_UpdateCamera), 0x004374A0 (Scanner_IsPanComplete), 0x00437E60 (Scanner_StartTimedPan) |
| `0x00483EB4` | `.bss` | `–` | 3 | hud_hazard_gauge_cel; ScannerGasGaugeCel | 0x004097B0 (Objects_InitMission), 0x0040A1F0 (Objects_UpdateHazardGauge), 0x004360E0 (Scanner_DrawGasGaugeOverlay) |
| `0x00483EB8` | `.bss` | `–` | 1 | Pause menu dialog CCB | 0x00415FE0 (Mission_UpdatePauseMenu) |
| `0x00483EBC` | `.bss` | `–` | 1 | g_scanner_state_ptr | 0x00429090 (Wall_LoadTilesetPaletteAndTables) |
| `0x00483ECC` | `.bss` | `–` | 2 | tactical meter fill-bar cel ptr | 0x00405170 (Tact_InitIconCels), 0x00405270 (Tact_DrawMeterBar) |
| `0x00483ED0` | `.bss` | `–` | 1 | MiniTerminatorCel | 0x00436650 (Scanner_DrawTerminators) |
| `0x00483ED4` | `.bss` | `–` | 1 | MouthCel | 0x0041A620 (Campaign_DrawTalkingHead) |
| `0x00483ED8` | `.bss` | `–` | 1 | EyeCel | 0x0041A620 (Campaign_DrawTalkingHead) |
| `0x00483EDC` | `.bss` | `–` | 1 | TactStealerCel | 0x00436E80 (Scanner_DrawGenestealers) |
| `0x00483EE0` | `.bss` | `–` | 1 | ObjectBlipCel | 0x00436390 (Scanner_DrawMissionObjects) |
| `0x00483EE4` | `.bss` | `–` | 3 | g_freezetime_fill_ccb | 0x004307C0 (FreezeTime_InitBar), 0x00430830 (FreezeTime_UpdateAndDraw), 0x00430940 (FreezeTime_SetBarWidth) |
| `0x00483EE8` | `.bss` | `–` | 1 | TactTerminatorCel | 0x00436650 (Scanner_DrawTerminators) |
| `0x00483EEC` | `.bss` | `–` | 8 | ScannerTileCel; pScreenDesc3 | 0x004170C0 (Hal_InitScreenDescriptors), 0x00434790 (Scanner_InitAssets), 0x00435280 (Scanner_DrawMapTilesAndOverlays), 0x00435930 (Scanner_DrawBriefingTilesAndOverlays) |
| `0x00483EF0` | `.bss` | `–` | 2 | BriefingMapBrightness | 0x00434D20 (Scanner_RenderBriefingMap), 0x00435930 (Scanner_DrawBriefingTilesAndOverlays) |
| `0x00483EF4` | `.bss` | `–` | 2 | ScannerOriginScreenX | 0x00435280 (Scanner_DrawMapTilesAndOverlays), 0x00437D20 (Tact_ScreenCursorToWorldPos) |
| `0x00483EF8` | `.bss` | `–` | 2 | ScannerOriginScreenY | 0x00435280 (Scanner_DrawMapTilesAndOverlays), 0x00437D20 (Tact_ScreenCursorToWorldPos) |
| `0x00483EFC` | `.bss` | `–` | 2 | g_freezetime_frame_ccb | 0x004307C0 (FreezeTime_InitBar), 0x00430830 (FreezeTime_UpdateAndDraw) |
| `0x00483F00` | `.bss` | `–` | 4 | ScannerCursorWorldX | 0x00437B30 (Tact_PlaceMarkerAtCursor), 0x00437BA0 (Tact_HitTestTerminatorAtCursor), 0x00437C60 (Tact_HitTestObjectAtCursor), 0x00437D20 (Tact_ScreenCursorToWorldPos) |
| `0x00483F04` | `.bss` | `–` | 4 | ScannerCursorWorldY | 0x00437B30 (Tact_PlaceMarkerAtCursor), 0x00437BA0 (Tact_HitTestTerminatorAtCursor), 0x00437C60 (Tact_HitTestObjectAtCursor), 0x00437D20 (Tact_ScreenCursorToWorldPos) |
| `0x00483F08` | `.bss` | `–` | 1 | ScannerFrameCornerCel | 0x004380D0 (Scanner_DrawBriefingFrame) |
| `0x00483F10` | `.bss` | `–` | 1 | ScannerTileBitmapPtrs[28] | 0x004380A0 (Scanner_BuildTileBitmapPointers) |
| `0x00483F50` | `.bss` | `–` | 1 | ClosedDoorTilePtrs[4] | 0x00436190 (Scanner_DrawDoors) |
| `0x00483F60` | `.bss` | `–` | 1 | OpenDoorTilePtrs[4] | 0x00436190 (Scanner_DrawDoors) |
| `0x00483F70` | `.bss` | `–` | 1 | ObstacleTileBitmap | 0x004362D0 (Scanner_DrawObstacles) |
| `0x00483F74` | `.bss` | `–` | 1 | SolidTileBitmap | 0x00436970 (Scanner_DrawWaypoints) |
| `0x00483F78` | `.bss` | `–` | 1 | ZoneTileBitmap | 0x004364E0 (Scanner_DrawZones) |
| `0x00483F84` | `.bss` | `–` | 1 | ScannerStaticCel | 0x00436100 (Scanner_DrawStaticInterference) |
| `0x00483F88` | `.bss` | `–` | 2 | Tact_MapThemePtr | 0x00433E00 (Tact_InitBriefingMapState), 0x00433E80 (Scanner_InitMissionState) |
| `0x00483F8C` | `.bss` | `–` | 1 | Network waiting banner CCB | 0x00416150 (Mission_UpdateNetSyncWait) |
| `0x00483F90` | `.bss` | `–` | 2 | Map center X/Y and width/height; MapCenterWorldX | 0x0041BEF0 (Grid_BuildMapAndNavGraph), 0x004382B0 (Scanner_ResetBriefingView) |
| `0x00483F94` | `.bss` | `–` | 1 | MapCenterWorldY | 0x004382B0 (Scanner_ResetBriefingView) |
| `0x00484030` | `.bss` | `–` | 1 | Cel_CurrentPtr | 0x004338E0 (DrawCel) |
| `0x00484040` | `.bss` | `–` | 1 | DPlay_MaxPlayers | 0x004311E0 (DPlay_HostSession) |
| `0x00484050` | `.bss` | `–` | 6 | Enumerated DirectPlay network sessions array, stride 0x30; DPlay_SessionList; dplay_sessions[10], stride 0x30 | 0x00406DD0 (NetLobby_RunSession), 0x00407510 (NetLobby_StartEnumThread), 0x00413A30 (Frontend_MatchNetSessionList), 0x00413A90 (Frontend_PopulateNetSessionList) |
| `0x00484230` | `.bss` | `–` | 2 | g_net_cur_tx_packet; DPlay_LocalPacketBuf | 0x00430980 (Net_PollAndExchangeTick), 0x004310C0 (DPlay_BeginTickSync) |
| `0x00484238` | `.bss` | `–` | 1 | Outgoing network input packet | 0x00416390 (Mission_PollAndSyncInput) |
| `0x00484260` | `.bss` | `–` | 1 | DPlay_Caps | 0x00431170 (DPlay_CreateProvider) |
| `0x0048427C` | `.bss` | `–` | 7 | DPlay_LocalSlotIdx; g_local_player_slot | 0x00430D40 (Net_RequestMissingTicks), 0x00430DC0 (Net_SendReceiveAllBarrier), 0x00431020 (DPlay_MandatoryComsWait), 0x00431760 (DPlay_TermLobbyPoll) |
| `0x00484280` | `.bss` | `–` | 2 | DPlay_LobbyMissionByte | 0x00431510 (DPlay_SargeLobbyPoll), 0x00432350 (DPlay_InitStateAndBenchClock) |
| `0x00484284` | `.bss` | `–` | 2 | DPlay_EnumCount | 0x004312F0 (DPlay_EnumSessions), 0x00431420 (DPlay_EnumPlayers) |
| `0x00484290` | `.bss` | `–` | 1 | DPlay_EnumSessionDesc | 0x004312F0 (DPlay_EnumSessions) |
| `0x00484310` | `.bss` | `–` | 3 | DPlay_LocalPlayerEntry | 0x00431F30 (DPlay_ClaimTerminatorSlot), 0x00432020 (DPlay_CreateLocalPlayer), 0x00432350 (DPlay_InitStateAndBenchClock) |
| `0x00484324` | `.bss` | `–` | 2 | DPlay_LocalPlayerEntry.dpid | 0x00432020 (DPlay_CreateLocalPlayer), 0x00432590 (DPlay_GetLocalSlotIndex) |
| `0x00484328` | `.bss` | `–` | 1 | DPlay_LocalCpuBench | 0x00432350 (DPlay_InitStateAndBenchClock) |
| `0x00484340` | `.bss` | `–` | 1 | DPlay_EnumPlayersBuf | 0x00431420 (DPlay_EnumPlayers) |
| `0x00484344` | `.bss` | `–` | 1 | DPlay_EnumPlayersBuf[0].dpid | 0x00431A50 (DPlay_HostLaunchMission) |
| `0x00484660` | `.bss` | `–` | 1 | g_net_peer_input_payloads | 0x00430CA0 (Net_StorePeerTickAndCheckReady) |
| `0x00484668` | `.bss` | `–` | 1 | Incoming peer input table | 0x00416390 (Mission_PollAndSyncInput) |
| `0x004847A0` | `.bss` | `–` | 10 | DPlay_LastHR; g_last_dp_hr | 0x00430980 (Net_PollAndExchangeTick), 0x00431170 (DPlay_CreateProvider), 0x004311E0 (DPlay_HostSession), 0x004312F0 (DPlay_EnumSessions) |
| `0x00484800` | `.bss` | `–` | 4 | g_net_tick_seq; DPlay_CurrentTickId | 0x00430980 (Net_PollAndExchangeTick), 0x00430CA0 (Net_StorePeerTickAndCheckReady), 0x00430D40 (Net_RequestMissingTicks), 0x004310C0 (DPlay_BeginTickSync) |
| `0x00484804` | `.bss` | `–` | 8 | DPlay_NumPlayers; g_net_player_count | 0x00430980 (Net_PollAndExchangeTick), 0x00430DC0 (Net_SendReceiveAllBarrier), 0x00431420 (DPlay_EnumPlayers), 0x00431510 (DPlay_SargeLobbyPoll) |
| `0x00484808` | `.bss` | `–` | 1 | DPlay_SyncRateMetric | 0x00431B30 (DPlay_CalibrateNetworkLatency) |
| `0x00484810` | `.bss` | `–` | 2 | g_net_prev_tx_packet; DPlay_ActivePacketBuf | 0x00430980 (Net_PollAndExchangeTick), 0x004310C0 (DPlay_BeginTickSync) |
| `0x0048483C` | `.bss` | `–` | 3 | DPlay_ReceivedMask; g_net_tick_state_bits | 0x00430980 (Net_PollAndExchangeTick), 0x00431020 (DPlay_MandatoryComsWait), 0x004310C0 (DPlay_BeginTickSync) |
| `0x00484840` | `.bss` | `–` | 6 | DPlay_PlayerTable[10]; net_player_slots[10], stride 0x24 | 0x00407340 (NetLobby_BuildSlotList), 0x00431510 (DPlay_SargeLobbyPoll), 0x00431760 (DPlay_TermLobbyPoll), 0x00431A50 (DPlay_HostLaunchMission) |
| `0x00484854` | `.bss` | `–` | 3 | DPlay_PlayerTable[0].dpid | 0x00432590 (DPlay_GetLocalSlotIndex), 0x004325C0 (DPlay_GetHostSlotIndex), 0x004325F0 (DPlay_CountOccupiedSlots) |
| `0x0048485C` | `.bss` | `–` | 8 | g_net_peer_table_flags; DPlay_PlayerTable[0].flags; net_player_slots[i].flags at 0x00484840 + i*0x24 + 0x1C | 0x00407320 (NetLobby_IsSlotFree), 0x0041FE40 (Term_Kill), 0x00430980 (Net_PollAndExchangeTick), 0x00430CA0 (Net_StorePeerTickAndCheckReady) |
| `0x004849A8` | `.bss` | `–` | 3 | g_freezetime_bar_pixels | 0x004307C0 (FreezeTime_InitBar), 0x00430810 (FreezeTime_ResetMeter), 0x00430830 (FreezeTime_UpdateAndDraw) |
| `0x004849AC` | `.bss` | `–` | 2 | g_freezetime_sub_accum | 0x00430810 (FreezeTime_ResetMeter), 0x00430830 (FreezeTime_UpdateAndDraw) |
| `0x004849B0` | `.bss` | `–` | 2 | g_bucket_vertex_ptrs | 0x0042C510 (Renderer_EmitWallOrDoor), 0x0042E1B0 (Renderer_RasterizeBuckets) |
| `0x00486850` | `.bss` | `–` | 3 | g_surface_write_ptr | 0x0042B9F0 (Renderer_CastVisibilityRays), 0x0042C510 (Renderer_EmitWallOrDoor), 0x0042CDE0 (Renderer_EmitTileContents) |
| `0x00486860` | `.bss` | `–` | 1 | g_saved_lower_quad_coords[8] | 0x0042F2C0 (Renderer_ClipAndDrawQuad) |
| `0x00486880` | `.bss` | `–` | 3 | g_tile_vertex_cache_289 | 0x0042B8D0 (Renderer_InitSceneBuffers), 0x0042C510 (Renderer_EmitWallOrDoor), 0x0042CDE0 (Renderer_EmitTileContents) |
| `0x00486C28` | `.bss` | `–` | 1 | g_tile_vertex_cache_interior | 0x0042B960 (Renderer_ResetLocalVisGrid) |
| `0x0048A340` | `.bss` | `–` | 1 | g_curved_cel_ptrs[48] | 0x004303A0 (Renderer_SliceCurvedWallCels) |
| `0x0048F004` | `.bss` | `–` | 2 | g_vertex_index_write_ptr | 0x0042B9F0 (Renderer_CastVisibilityRays), 0x0042C510 (Renderer_EmitWallOrDoor) |
| `0x0048F008` | `.bss` | `–` | 1 | g_quad_fully_clipped_flag | 0x0042F2C0 (Renderer_ClipAndDrawQuad) |
| `0x0048F010` | `.bss` | `–` | 1 | g_local_vis_grid_17x17 | 0x0042B8D0 (Renderer_InitSceneBuffers) |
| `0x0048F022` | `.bss` | `–` | 1 | g_local_vis_grid_interior | 0x0042B960 (Renderer_ResetLocalVisGrid) |
| `0x0048F134` | `.bss` | `–` | 1 | g_vertex_table_delta | 0x0042B8D0 (Renderer_InitSceneBuffers) |
| `0x0048F138` | `.bss` | `–` | 1 | g_cur_surface_fullbright_flag | 0x00430260 (Renderer_ApplyDistanceLight) |
| `0x0048F140` | `.bss` | `–` | 3 | g_depth_bucket_counts[28] | 0x0042B960 (Renderer_ResetLocalVisGrid), 0x0042C510 (Renderer_EmitWallOrDoor), 0x0042E1B0 (Renderer_RasterizeBuckets) |
| `0x0048F1B0` | `.bss` | `–` | 1 | g_wall_style_ccb_triples[16] | 0x004305B0 (Wall_BindTilesetStyleTable) |
| `0x0048F274` | `.bss` | `–` | 1 | g_render_camera_bob_y | 0x0042B430 (Draw_Hulk) |
| `0x0048F278` | `.bss` | `–` | 2 | g_cam_local_x_16_16 | 0x0042B9F0 (Renderer_CastVisibilityRays), 0x0042BD50 (Renderer_WalkRayTiles) |
| `0x0048F27C` | `.bss` | `–` | 2 | g_cam_local_y_16_16 | 0x0042B9F0 (Renderer_CastVisibilityRays), 0x0042BD50 (Renderer_WalkRayTiles) |
| `0x0048F290` | `.bss` | `–` | 2 | g_bucket_surface_ptrs | 0x0042C510 (Renderer_EmitWallOrDoor), 0x0042E1B0 (Renderer_RasterizeBuckets) |
| `0x00491130` | `.bss` | `–` | 1 | g_cur_tile_light_level | 0x00430070 (Flames_LookupTileLightLevel) |
| `0x00491134` | `.bss` | `–` | 1 | g_cam_vis_grid_ptr | 0x0042BD50 (Renderer_WalkRayTiles) |
| `0x0049113C` | `.bss` | `–` | 2 | g_cur_overlay_ccb | 0x0042E1B0 (Renderer_RasterizeBuckets), 0x0042F2C0 (Renderer_ClipAndDrawQuad) |
| `0x00491780` | `.bss` | `–` | 1 | g_curved_cel_storage[48], stride 0x54 | 0x004303A0 (Renderer_SliceCurvedWallCels) |
| `0x00492794` | `.bss` | `–` | 2 | g_cur_surface_fire_flag | 0x0042E1B0 (Renderer_RasterizeBuckets), 0x00430260 (Renderer_ApplyDistanceLight) |
| `0x0049279C` | `.bss` | `–` | 1 | g_cur_door_tex_idx | 0x0042C510 (Renderer_EmitWallOrDoor) |
| `0x004927A0` | `.bss` | `–` | 2 | g_cur_fire_glow_ccb | 0x0042E1B0 (Renderer_RasterizeBuckets), 0x0042F2C0 (Renderer_ClipAndDrawQuad) |
| `0x004927A4` | `.bss` | `–` | 3 | g_render_vertex_count | 0x0042B430 (Draw_Hulk), 0x0042B9F0 (Renderer_CastVisibilityRays), 0x0042E120 (Renderer_TransformVertices) |
| `0x004927A8` | `.bss` | `–` | 3 | g_vertex_write_ptr | 0x0042B9F0 (Renderer_CastVisibilityRays), 0x0042C510 (Renderer_EmitWallOrDoor), 0x0042CDE0 (Renderer_EmitTileContents) |
| `0x004927C4` | `.bss` | `–` | 1 | g_cam_map_tile_ptr | 0x0042BD50 (Renderer_WalkRayTiles) |
| `0x004927D0` | `.bss` | `–` | 2 | FirstPersonPitchVel[10] | 0x0041F9A0 (Term_InitRosterDefaults), 0x004236B0 (Term_UpdateFirstPersonPitch) |
| `0x00492800` | `.bss` | `–` | 1 | g_quad_screen_coords[8] | 0x0042E1B0 (Renderer_RasterizeBuckets) |
| `0x00492850` | `.bss` | `–` | 3 | FirstPersonPitch[10]; TerminatorLookPitch[] | 0x0040D1C0 (Weapon_ComputeAimTarget), 0x0041F9A0 (Term_InitRosterDefaults), 0x004236B0 (Term_UpdateFirstPersonPitch) |
| `0x00492894` | `.bss` | `–` | 1 | g_tile_sprite_list_start | 0x0042CCE0 (Renderer_InsertSortedSprite) |
| `0x00492898` | `.bss` | `–` | 2 | g_has_double_height_in_view | 0x0042CDE0 (Renderer_EmitTileContents), 0x0042E1B0 (Renderer_RasterizeBuckets) |
| `0x004928A8` | `.bss` | `–` | 2 | g_render_pitch_horizon | 0x0042B430 (Draw_Hulk), 0x0042E120 (Renderer_TransformVertices) |
| `0x004928AC` | `.bss` | `–` | 2 | g_anim_floor_frame | 0x0042B8D0 (Renderer_InitSceneBuffers), 0x00430330 (Renderer_TickAnimatedTextures) |
| `0x004928B0` | `.bss` | `–` | 1 | g_projected_vertices_buf | 0x0042E120 (Renderer_TransformVertices) |
| `0x004965A0` | `.bss` | `–` | 1 | g_cur_surface_light_level | 0x00430260 (Renderer_ApplyDistanceLight) |
| `0x00497D20` | `.bss` | `–` | 2 | g_double_height_pass_idx | 0x0042E1B0 (Renderer_RasterizeBuckets), 0x0042F2C0 (Renderer_ClipAndDrawQuad) |
| `0x00497D30` | `.bss` | `–` | 1 | g_world_vertices_buf | 0x0042E120 (Renderer_TransformVertices) |
| `0x0049BA24` | `.bss` | `–` | 2 | g_sprite_write_ptr | 0x0042B9F0 (Renderer_CastVisibilityRays), 0x0042CCE0 (Renderer_InsertSortedSprite) |
| `0x0049BA2C` | `.bss` | `–` | 1 | g_render_yaw_16_16 | 0x0042E120 (Renderer_TransformVertices) |
| `0x0049BA30` | `.bss` | `–` | 2 | g_wall_anim_desc_ptr | 0x00430330 (Renderer_TickAnimatedTextures), 0x004305B0 (Wall_BindTilesetStyleTable) |
| `0x0049BA38` | `.bss` | `–` | 1 | g_tile_sprite_count | 0x0042CCE0 (Renderer_InsertSortedSprite) |
| `0x0049BA40` | `.bss` | `–` | 3 | g_motion_tracker_dist; Motion tracker closest contact distance | 0x00412C80 (Stealer_UpdateScannerAndProximityVoice), 0x0042AA60 (Audio_InitAmbientAndTimers), 0x0042B0D0 (Audio_MotionTrackerTimerProc) |
| `0x0049BA48` | `.bss` | `–` | 1 | g_voice_best_extra_arg | 0x0042AF90 (Voice_SubmitCandidate) |
| `0x0049BA4C` | `.bss` | `–` | 2 | MainLoopTickBudget; g_heartbeat_active_flag | 0x00420100 (Handle_Terminators), 0x0042B1D0 (Audio_HeartbeatTimerProc) |
| `0x0049BA50` | `.bss` | `–` | 2 | g_motion_tracker_timer_id | 0x0042AAB0 (Audio_KillAmbientTimers), 0x0042B0D0 (Audio_MotionTrackerTimerProc) |
| `0x0049BA54` | `.bss` | `–` | 1 | g_voice_best_channel_mode | 0x0042AF90 (Voice_SubmitCandidate) |
| `0x0049BA58` | `.bss` | `–` | 3 | g_heartbeat_interval; ViewSwitchCooldown | 0x00426CD0 (Term_SetPlayerControlled), 0x0042AA60 (Audio_InitAmbientAndTimers), 0x0042B1D0 (Audio_HeartbeatTimerProc) |
| `0x0049BA5C` | `.bss` | `–` | 1 | g_voice_best_speaker_arg | 0x0042AF90 (Voice_SubmitCandidate) |
| `0x0049BA60` | `.bss` | `–` | 2 | g_heartbeat_timer_id | 0x0042AAB0 (Audio_KillAmbientTimers), 0x0042B1D0 (Audio_HeartbeatTimerProc) |
| `0x0049BA80` | `.bss` | `–` | 1 | voice_stream_ctx | 0x00407BE0 (Voice_StreamThreadProc) |
| `0x0049BC40` | `.bss` | `–` | 2 | voice_dsound_buffer | 0x00407B70 (Voice_ShutdownThread), 0x00407BE0 (Voice_StreamThreadProc) |
| `0x0049BC80` | `.bss` | `–` | 2 | g_viewport_desc_1; ScannerScreenDesc | 0x00428ED0 (Hal_InitViewportDescriptors), 0x00434950 (Scanner_RenderSurface) |
| `0x0049BCA4` | `.bss` | `–` | 2 | g_active_shade_table_8k | 0x00429090 (Wall_LoadTilesetPaletteAndTables), 0x00430260 (Renderer_ApplyDistanceLight) |
| `0x0049BCB0` | `.bss` | `–` | 5 | 256-entry PALETTEENTRY buffer; Active RGBA palette table[256]; MasterPalette256 | 0x004043C0 (HalDDraw_LoadPaletteCMAP), 0x00414430 (TGV_DecodeKeyFrame), 0x004174B0 (Hal_SetPaletteFade), 0x00429090 (Wall_LoadTilesetPaletteAndTables) |
| `0x0049C0B0` | `.bss` | `–` | 3 | g_mem_track_base | 0x00429980 (Hal_MemTrackerInit), 0x004299E0 (Hal_MemAllocTracked), 0x00429B00 (Hal_MemFreeTracked) |
| `0x0049C0C0` | `.bss` | `–` | 2 | g_cos_table_256 | 0x00429720 (Math_InitSinCosTables), 0x0042E120 (Renderer_TransformVertices) |
| `0x0049C4C0` | `.bss` | `–` | 2 | g_viewport_desc_2; BackdropScreenDesc | 0x00428ED0 (Hal_InitViewportDescriptors), 0x00434530 (Tact_SwitchToFreezeTimeMode) |
| `0x0049C4E8` | `.bss` | `–` | 1 | g_rng_total_calls | 0x00429BD0 (Math_RandTracked) |
| `0x0049C4EC` | `.bss` | `–` | 3 | g_mem_track_cur | 0x00429980 (Hal_MemTrackerInit), 0x004299E0 (Hal_MemAllocTracked), 0x00429B00 (Hal_MemFreeTracked) |
| `0x0049C4F4` | `.bss` | `–` | 1 | g_wht_table_8k | 0x00428FB0 (Renderer_AllocLookupTables) |
| `0x0049C500` | `.bss` | `–` | 2 | Close Assault palette/CLUT buffer; g_identity_lut_256 | 0x0041E9D0 (CloseAssault_InitAnimations), 0x00428ED0 (Hal_InitViewportDescriptors) |
| `0x0049C600` | `.bss` | `–` | 4 | BlendLUT_Alternate; hi-res extra blit parameter; g_luc_table_64k | 0x00404610 (HalDDraw_PresentOffscreenToBack), 0x00428FB0 (Renderer_AllocLookupTables), 0x00433C90 (Cel_SetBlendSpecial18), 0x00433CC0 (Cel_SetBlendSpecial20) |
| `0x0049C60C` | `.bss` | `–` | 3 | g_mem_track_holes | 0x00429980 (Hal_MemTrackerInit), 0x004299E0 (Hal_MemAllocTracked), 0x00429B00 (Hal_MemFreeTracked) |
| `0x0049C610` | `.bss` | `–` | 3 | g_sin_table_256; Source 256-entry fixed-point Sin LUT | 0x0041EFA0 (Math_InitSinTable), 0x00429720 (Math_InitSinCosTables), 0x0042E120 (Renderer_TransformVertices) |
| `0x0049CA18` | `.bss` | `–` | 3 | 256-entry 16-bit RGB palette LUT ptr; Blend16BitLUT; g_pal16_lut_128k | 0x00404610 (HalDDraw_PresentOffscreenToBack), 0x004174B0 (Hal_SetPaletteFade), 0x00428FB0 (Renderer_AllocLookupTables) |
| `0x0049CA1C` | `.bss` | `–` | 2 | g_mem_track_end | 0x00429980 (Hal_MemTrackerInit), 0x004299E0 (Hal_MemAllocTracked) |
| `0x0049CA20` | `.bss` | `–` | 7 | rasterizer framebuffer ptr; Active software render target pointer; LockedSurfPtr | 0x004024E0 (Tact_RenderOpenTransition), 0x00402590 (Tact_RenderFrame), 0x00414810 (Frontend_ShowCreditsSlide), 0x00414E20 (CoreSimAndRender) |
| `0x0049CA44` | `.bss` | `–` | 1 | g_scn_table_3584 | 0x00428FB0 (Renderer_AllocLookupTables) |
| `0x0049CA4C` | `.bss` | `–` | 7 | LightTable_Base; BrightnessLutBase; g_brt_table_8k | 0x00428FB0 (Renderer_AllocLookupTables), 0x004339C0 (Cel_SetShadeLevel8), 0x004339F0 (Cel_SetShadeLevel32), 0x00433A20 (Cel_CopyShadeTable8) |
| `0x0049CA50` | `.bss` | `–` | 3 | BlendLUT_Translucent; g_blc_table_64k | 0x00428FB0 (Renderer_AllocLookupTables), 0x00433C60 (Cel_SetBlendTranslucent), 0x00433E00 (Tact_InitBriefingMapState) |
| `0x0049CAD8` | `.bss` | `–` | 1 | g_bullet_cel | 0x004270D0 (Sprites_LoadPartCCBs) |
| `0x0049CB00` | `.bss` | `–` | 1 | g_door_ccb_array[10] | 0x00427800 (Wall_Init) |
| `0x0049CB40` | `.bss` | `–` | 2 | Explosion/flame CCB array; g_floor_flame_cels | 0x00415B60 (Mission_UpdateSelfDestructBlast), 0x004270D0 (Sprites_LoadPartCCBs) |
| `0x0049CB70` | `.bss` | `–` | 1 | g_floor_ccb_array[8] | 0x00427800 (Wall_Init) |
| `0x0049CBA8` | `.bss` | `–` | 1 | g_cur_tile_fire_intensity | 0x00428960 (Flames_SetTileFireScale) |
| `0x0049CD24` | `.bss` | `–` | 1 | g_pfg1_cel | 0x004270D0 (Sprites_LoadPartCCBs) |
| `0x0049CD28` | `.bss` | `–` | 1 | g_pfg2_cel | 0x004270D0 (Sprites_LoadPartCCBs) |
| `0x0049CD2C` | `.bss` | `–` | 1 | g_pfg3_cel | 0x004270D0 (Sprites_LoadPartCCBs) |
| `0x0049CE00` | `.bss` | `–` | 1 | g_render_camera_angle | 0x0042B430 (Draw_Hulk) |
| `0x0049CE30` | `.bss` | `–` | 5 | AimTargetX | 0x0040D1C0 (Weapon_ComputeAimTarget), 0x0040DBF0 (Weapon_HybridFire), 0x0040DD90 (Proj_Spawn), 0x0040E610 (Weapon_AIFireAtTarget) |
| `0x0049CE34` | `.bss` | `–` | 5 | AimTargetY | 0x0040D1C0 (Weapon_ComputeAimTarget), 0x0040DBF0 (Weapon_HybridFire), 0x0040DD90 (Proj_Spawn), 0x0040E610 (Weapon_AIFireAtTarget) |
| `0x0049CE38` | `.bss` | `–` | 6 | AimTargetZ | 0x0040D1C0 (Weapon_ComputeAimTarget), 0x0040D350 (Weapon_Fire), 0x0040DBF0 (Weapon_HybridFire), 0x0040DD90 (Proj_Spawn) |
| `0x0049CE40` | `.bss` | `–` | 3 | g_wall_ccb_array[24] | 0x00427800 (Wall_Init), 0x0042B850 (Renderer_InitWallTemplates), 0x004305B0 (Wall_BindTilesetStyleTable) |
| `0x0049CEA0` | `.bss` | `–` | 1 | g_sprite_scale_16_16 | 0x00428700 (Construct_Object) |
| `0x0049CEE4` | `.bss` | `–` | 2 | g_render_camera_term | 0x0042B430 (Draw_Hulk), 0x0042CCE0 (Renderer_InsertSortedSprite) |
| `0x0049D220` | `.bss` | `–` | 2 | WeaponFirstPersonCelTable; g_hud_weapon_cels[10] | 0x00424AD0 (CloseAssault_LoadPlayerWeaponTimings), 0x004270D0 (Sprites_LoadPartCCBs) |
| `0x0049D360` | `.bss` | `–` | 1 | g_ceiling_ccb_array[8] | 0x00427800 (Wall_Init) |
| `0x0049D390` | `.bss` | `–` | 1 | g_wall_flame_cels[4] | 0x004270D0 (Sprites_LoadPartCCBs) |
| `0x0049D3A0` | `.bss` | `–` | 1 | g_cur_tile_fire_height_16_16 | 0x00428960 (Flames_SetTileFireScale) |
| `0x0049D3A8` | `.bss` | `–` | 2 | ActiveInputMask; g_input_edge_mask | 0x00426FE0 (Hal_InputInitJoyAndMask), 0x00427010 (Hal_PollInput) |
| `0x0049D3AC` | `.bss` | `–` | 1 | LeftAttackWindowFrames | 0x00424AD0 (CloseAssault_LoadPlayerWeaponTimings) |
| `0x0049D3BC` | `.bss` | `–` | 3 | CloseAssaultMirrorSide | 0x00424460 (CloseAssault_HandlePlayerMeleeInput), 0x00424A00 (CloseAssault_StepStealerOverlay), 0x00424BA0 (CloseAssault_UpdateFSM) |
| `0x0049D3C0` | `.bss` | `–` | 3 | FirstPersonWeaponCelPtrs[2] | 0x00424790 (Draw_FirstPerson_CloseCombat_Weapons), 0x00424AA0 (CloseAssault_ResetMissionState), 0x00424AD0 (CloseAssault_LoadPlayerWeaponTimings) |
| `0x0049D3C8` | `.bss` | `–` | 1 | OrigMoveDeltaY | 0x00420FE0 (Move_ClampDeltaYToTileMargin) |
| `0x0049D3D4` | `.bss` | `–` | 5 | MoveDeltaY | 0x00420A70 (Term_MoveStep), 0x00420EE0 (Move_ProjectForwardStep), 0x00420F50 (Move_ApplyDeltaAndUpdateTile), 0x00420FE0 (Move_ClampDeltaYToTileMargin) |
| `0x0049D3E0` | `.bss` | `–` | 1 | TrialMoveEntityScratch, 7 dwords | 0x00421020 (Move_StepWithCollision) |
| `0x0049D3EC` | `.bss` | `–` | 1 | TrialMoveTilePtr | 0x00423230 (Orders_StepPathfindMove) |
| `0x0049D3FC` | `.bss` | `–` | 1 | RightAttackWindowFrames | 0x00424AD0 (CloseAssault_LoadPlayerWeaponTimings) |
| `0x0049D400` | `.bss` | `–` | 2 | CurrentPlayerInputBits | 0x00420100 (Handle_Terminators), 0x004202A0 (Update_Single_Terminator) |
| `0x0049D410` | `.bss` | `–` | 2 | Per-Terminator input button mask array[10]; PerUnitInputBits[10] | 0x00416390 (Mission_PollAndSyncInput), 0x00420100 (Handle_Terminators) |
| `0x0049D438` | `.bss` | `–` | 1 | LeftWeaponCelSlot | 0x00424790 (Draw_FirstPerson_CloseCombat_Weapons) |
| `0x0049D440` | `.bss` | `–` | 4 | CloseAssaultStateFrame; Debug counter 2 | 0x004153E0 (Debug_DrawPerfAndCheatHUD), 0x00424460 (CloseAssault_HandlePlayerMeleeInput), 0x00424A00 (CloseAssault_StepStealerOverlay), 0x00424BA0 (CloseAssault_UpdateFSM) |
| `0x0049D450` | `.bss` | `–` | 1 | NetplayCloseAssaultFlags[10] | 0x004202A0 (Update_Single_Terminator) |
| `0x0049D478` | `.bss` | `–` | 2 | CloseAssaultStateDuration | 0x00424460 (CloseAssault_HandlePlayerMeleeInput), 0x00424BA0 (CloseAssault_UpdateFSM) |
| `0x0049D47C` | `.bss` | `–` | 2 | LeftHandSwingSfxHandle | 0x00424790 (Draw_FirstPerson_CloseCombat_Weapons), 0x00424F70 (CloseAssault_EndPlayerEngagement) |
| `0x0049D480` | `.bss` | `–` | 3 | CurrentOrderArg0 | 0x00421E40 (Orders_ExecuteCurrentOrder), 0x00422FB0 (Orders_BeginOrder), 0x00423230 (Orders_StepPathfindMove) |
| `0x0049D484` | `.bss` | `–` | 3 | CurrentOrderArg1 | 0x00421E40 (Orders_ExecuteCurrentOrder), 0x00422FB0 (Orders_BeginOrder), 0x00423230 (Orders_StepPathfindMove) |
| `0x0049D488` | `.bss` | `–` | 2 | CurrentOrderArg2 | 0x00421E40 (Orders_ExecuteCurrentOrder), 0x00422FB0 (Orders_BeginOrder) |
| `0x0049D48C` | `.bss` | `–` | 1 | RightWeaponCelSlot | 0x00424790 (Draw_FirstPerson_CloseCombat_Weapons) |
| `0x0049D490` | `.bss` | `–` | 1 | CloseAssaultPausedFlag | 0x00424A00 (CloseAssault_StepStealerOverlay) |
| `0x0049D494` | `.bss` | `–` | 1 | LeftParryWindowFrames | 0x00424AD0 (CloseAssault_LoadPlayerWeaponTimings) |
| `0x0049D4A8` | `.bss` | `–` | 2 | CloseAssaultNextState | 0x00424BA0 (CloseAssault_UpdateFSM), 0x00424EC0 (CloseAssault_SelectNextFSMState) |
| `0x0049D4B0` | `.bss` | `–` | 1 | CachedLeftWeaponID | 0x00424AA0 (CloseAssault_ResetMissionState) |
| `0x0049D4B4` | `.bss` | `–` | 1 | CachedRightWeaponID | 0x00424AA0 (CloseAssault_ResetMissionState) |
| `0x0049D4B8` | `.bss` | `–` | 2 | PlayerTimedAttackHitFlag | 0x00424460 (CloseAssault_HandlePlayerMeleeInput), 0x00424EC0 (CloseAssault_SelectNextFSMState) |
| `0x0049D4B9` | `.bss` | `–` | 2 | PlayerMissedParryFlag | 0x00424460 (CloseAssault_HandlePlayerMeleeInput), 0x00424EC0 (CloseAssault_SelectNextFSMState) |
| `0x0049D4BC` | `.bss` | `–` | 3 | LastCollisionResult; Last movement collision result code | 0x00411B60 (Stealer_AdvanceMovement), 0x00420A70 (Term_MoveStep), 0x00421020 (Move_StepWithCollision) |
| `0x0049D4C4` | `.bss` | `–` | 3 | CloseAssaultStateFlags | 0x00424460 (CloseAssault_HandlePlayerMeleeInput), 0x00424BA0 (CloseAssault_UpdateFSM), 0x00424EC0 (CloseAssault_SelectNextFSMState) |
| `0x0049D4C8` | `.bss` | `–` | 1 | OrigMoveDeltaX | 0x00420FA0 (Move_ClampDeltaXToTileMargin) |
| `0x0049D4CC` | `.bss` | `–` | 3 | CurrentOrderOpcode | 0x00421E40 (Orders_ExecuteCurrentOrder), 0x00422FB0 (Orders_BeginOrder), 0x00424120 (Orders_FinishSidestepPhase) |
| `0x0049D4D0` | `.bss` | `–` | 3 | RightHandSwingSfxHandle | 0x00424720 (CloseAssault_TriggerDoorBashSwing), 0x00424790 (Draw_FirstPerson_CloseCombat_Weapons), 0x00424F70 (CloseAssault_EndPlayerEngagement) |
| `0x0049D4D4` | `.bss` | `–` | 3 | FoundSearchObjectPtr | 0x00421E40 (Orders_ExecuteCurrentOrder), 0x00422FB0 (Orders_BeginOrder), 0x00425C50 (Script_UpdatePlayerGuidedOrders) |
| `0x0049D4D8` | `.bss` | `–` | 2 | PlayerCloseAssaultEnemyHeading | 0x004202A0 (Update_Single_Terminator), 0x00424A00 (CloseAssault_StepStealerOverlay) |
| `0x0049D4DC` | `.bss` | `–` | 2 | CloseAssaultStrikeFrame | 0x00424A00 (CloseAssault_StepStealerOverlay), 0x00424BA0 (CloseAssault_UpdateFSM) |
| `0x0049D4E4` | `.bss` | `–` | 5 | MoveDeltaX | 0x00420A70 (Term_MoveStep), 0x00420EE0 (Move_ProjectForwardStep), 0x00420F50 (Move_ApplyDeltaAndUpdateTile), 0x00420FA0 (Move_ClampDeltaXToTileMargin) |
| `0x0049D4EC` | `.bss` | `–` | 3 | CloseAssaultCurrentState | 0x00424BA0 (CloseAssault_UpdateFSM), 0x00424EC0 (CloseAssault_SelectNextFSMState), 0x00424FB0 (CloseAssault_StartEngagement) |
| `0x0049D4F0` | `.bss` | `–` | 5 | CloseAssaultActiveTick | 0x00424790 (Draw_FirstPerson_CloseCombat_Weapons), 0x004249A0 (CloseAssault_AdvanceWeaponAnim), 0x00424A00 (CloseAssault_StepStealerOverlay), 0x00424F70 (CloseAssault_EndPlayerEngagement) |
| `0x0049D4F4` | `.bss` | `–` | 1 | RightParryWindowFrames | 0x00424AD0 (CloseAssault_LoadPlayerWeaponTimings) |
| `0x0049D508` | `.bss` | `–` | 1 | NetplayHalfRateCloseAssaultFlag | 0x00424A00 (CloseAssault_StepStealerOverlay) |
| `0x0049D588` | `.bss` | `–` | 1 | FontAttrFlag | 0x0041F440 (Font_DrawFormattedText) |
| `0x0049D58C` | `.bss` | `–` | 2 | font string substitution table ptr; FontSubstringTablePtr | 0x004026E0 (Tact_DrawHeaderText), 0x0041F440 (Font_DrawFormattedText) |
| `0x0049D590` | `.bss` | `–` | 1 | FontLeftMarginX | 0x0041F440 (Font_DrawFormattedText) |
| `0x0049D594` | `.bss` | `–` | 2 | Current debug printf/number pointer; FontIntArgTablePtr | 0x004153E0 (Debug_DrawPerfAndCheatHUD), 0x0041F440 (Font_DrawFormattedText) |
| `0x0049D598` | `.bss` | `–` | 1 | FontCursorX | 0x0041F440 (Font_DrawFormattedText) |
| `0x0049D59C` | `.bss` | `–` | 1 | FontCursorY | 0x0041F440 (Font_DrawFormattedText) |
| `0x0049D5A0` | `.bss` | `–` | 11 | SinTablePtr; SinCosTablePtr; Allocated 256-entry fixed-point Sin LUT ptr | 0x0040CB00 (Proj_TestCylinderHit), 0x0040D1C0 (Weapon_ComputeAimTarget), 0x0040D350 (Weapon_Fire), 0x0040DBF0 (Weapon_HybridFire) |
| `0x0049D5A4` | `.bss` | `–` | 3 | Active WinMM joystick ID; Active WinMM joystick ID or -1 | 0x0041ED20 (Hal_JoyInit), 0x0041EDA0 (Hal_JoyPoll), 0x0041EE00 (Hal_JoyReadState) |
| `0x0049D5A8` | `.bss` | `–` | 2 | Joystick button-mapping config ptr | 0x0041ED20 (Hal_JoyInit), 0x0041EDA0 (Hal_JoyPoll) |
| `0x0049D5B0` | `.bss` | `–` | 1 | JOYCAPSA capabilities struct | 0x0041ED20 (Hal_JoyInit) |
| `0x0049D5D4` | `.bss` | `–` | 1 | JOYCAPSA.wXmin | 0x0041EE00 (Hal_JoyReadState) |
| `0x0049D5D8` | `.bss` | `–` | 1 | JOYCAPSA.wXmax | 0x0041EE00 (Hal_JoyReadState) |
| `0x0049D5DC` | `.bss` | `–` | 1 | JOYCAPSA.wYmin | 0x0041EE00 (Hal_JoyReadState) |
| `0x0049D5E0` | `.bss` | `–` | 1 | JOYCAPSA.wYmax | 0x0041EE00 (Hal_JoyReadState) |
| `0x0049D744` | `.bss` | `–` | 2 | Active Close Assault anim ID | 0x0041EB50 (CloseAssault_SetAnim), 0x0041EB80 (CloseAssault_RenderAnimFrame) |
| `0x0049D748` | `.bss` | `–` | 2 | Queued Close Assault anim ID | 0x0041EB50 (CloseAssault_SetAnim), 0x0041EB80 (CloseAssault_RenderAnimFrame) |
| `0x0049D74C` | `.bss` | `–` | 2 | Current Close Assault frame index | 0x0041EB50 (CloseAssault_SetAnim), 0x0041EB80 (CloseAssault_RenderAnimFrame) |
| `0x0049D750` | `.bss` | `–` | 1 | Close Assault DrawCel quad struct | 0x0041E9D0 (CloseAssault_InitAnimations) |
| `0x0049D7A4` | `.bss` | `–` | 2 | Ptr to Close Assault DrawCel struct | 0x0041E9D0 (CloseAssault_InitAnimations), 0x0041EB80 (CloseAssault_RenderAnimFrame) |
| `0x0049D7A8` | `.bss` | `–` | 2 | Ptr to Close Assault cel decoder struct | 0x0041E9D0 (CloseAssault_InitAnimations), 0x0041EB80 (CloseAssault_RenderAnimFrame) |
| `0x0049D7B0` | `.bss` | `–` | 1 | Close Assault cel decoder struct, 0x344 bytes | 0x0041E9D0 (CloseAssault_InitAnimations) |
| `0x0049DAF4` | `.bss` | `–` | 1 | Current compressed frame cursor | 0x0041EB80 (CloseAssault_RenderAnimFrame) |
| `0x0049DAF8` | `.bss` | `–` | 2 | Active Close Assault anim flags | 0x0041EB50 (CloseAssault_SetAnim), 0x0041EB80 (CloseAssault_RenderAnimFrame) |
| `0x0049DAFC` | `.bss` | `–` | 2 | Queued Close Assault anim flags | 0x0041EB50 (CloseAssault_SetAnim), 0x0041EB80 (CloseAssault_RenderAnimFrame) |
| `0x0049DB00` | `.bss` | `–` | 2 | Close Assault animation sequence ptrs[17] | 0x0041E9D0 (CloseAssault_InitAnimations), 0x0041EB80 (CloseAssault_RenderAnimFrame) |
| `0x0049DB48` | `.bss` | `–` | 2 | BFS frontier queue 0 ptr; BFS frontier queue 0/1 array | 0x0041BE90 (Nav_AllocBuffers), 0x0041DC00 (Nav_FindPath) |
| `0x0049DB4C` | `.bss` | `–` | 1 | BFS frontier queue 1 ptr | 0x0041BE90 (Nav_AllocBuffers) |
| `0x0049DB54` | `.bss` | `–` | 2 | Acquired target entity ptr; ScannedTargetEntityPtr | 0x0041E330 (Combat_FindClosestTarget), 0x004242E0 (Orders_ScanAndOverwatchFire) |
| `0x0049DB58` | `.bss` | `–` | 2 | Turn penalty weight: 0 or 1; Turn penalty weight | 0x0041DC00 (Nav_FindPath), 0x0041DFA0 (Nav_ExpandNode) |
| `0x0049DB5C` | `.bss` | `–` | 2 | Best total path cost | 0x0041DC00 (Nav_FindPath), 0x0041DFA0 (Nav_ExpandNode) |
| `0x0049DB60` | `.bss` | `–` | 2 | Best first-step edge ptr | 0x0041DC00 (Nav_FindPath), 0x0041DFA0 (Nav_ExpandNode) |
| `0x0049DB6C` | `.bss` | `–` | 2 | First free temp waypoint node slot; Temporary start/goal node slot | 0x0041BEF0 (Grid_BuildMapAndNavGraph), 0x0041DC00 (Nav_FindPath) |
| `0x0049DB70` | `.bss` | `–` | 1 | Final returned path cost | 0x0041DC00 (Nav_FindPath) |
| `0x0049DB74` | `.bss` | `–` | 1 | Current frontier queue end limit | 0x0041DFA0 (Nav_ExpandNode) |
| `0x0049DB78` | `.bss` | `–` | 2 | Ignore-danger flag; Ignore-danger mode flag | 0x0041DC00 (Nav_FindPath), 0x0041DFA0 (Nav_ExpandNode) |
| `0x0049DB7C` | `.bss` | `–` | 3 | Per-frame edge expansion counter; Per-frame debug counter 3 | 0x004153E0 (Debug_DrawPerfAndCheatHUD), 0x0041DC00 (Nav_FindPath), 0x0041DFA0 (Nav_ExpandNode) |
| `0x0049DB84` | `.bss` | `–` | 2 | OR-accumulated seen tile bits | 0x0041CC50 (Scanner_UpdateTerminatorVision), 0x0041CEB0 (Scanner_CastVisionRay) |
| `0x0049DB8C` | `.bss` | `–` | 2 | Post-meet wave countdown | 0x0041DC00 (Nav_FindPath), 0x0041DFA0 (Nav_ExpandNode) |
| `0x0049DB98` | `.bss` | `–` | 2 | Bearing to acquired target; OverwatchTargetHeading | 0x0041E330 (Combat_FindClosestTarget), 0x00423BF0 (Orders_IdleGuardAndFace) |
| `0x0049DBA0` | `.bss` | `–` | 7 | Waypoint node pool base; Waypoint node and edge pool ptr | 0x0041BE90 (Nav_AllocBuffers), 0x0041BEF0 (Grid_BuildMapAndNavGraph), 0x0041C800 (Nav_BuildWaypointEdges), 0x0041CB50 (Nav_FindNodeByHulkPtr) |
| `0x0049DBA4` | `.bss` | `–` | 1 | Last LOS-tested hulk_ptr | 0x0041D980 (Grid_CheckLineOfSight) |
| `0x0049DBB4` | `.bss` | `–` | 20 | Map overlay layer dword stride; MapTileLayerOffset; Aux grid dword stride = 0x1D4C | 0x00404ED0 (CorpsePart_Spawn), 0x00405060 (CorpsePart_TickAll), 0x00409E50 (Object_FindVisibleToUnit), 0x0040C420 (Fx_MarkTileExplosionFlash) |
| `0x0049DBC0` | `.bss` | `–` | 3 | Active-tile RLE span table | 0x0041BEF0 (Grid_BuildMapAndNavGraph), 0x0041C770 (Grid_ClearBitsActiveTiles), 0x0041C7C0 (Grid_SetBitsActiveTiles) |
| `0x0049E390` | `.bss` | `–` | 2 | Pathfinder requested layer flag; Chosen first edge is vent flag | 0x00411760 (Stealer_UpdatePathfinding), 0x0041DF70 (Nav_CheckFirstEdgeIsVent) |
| `0x0049E398` | `.bss` | `–` | 2 | Search terminated flag | 0x0041DC00 (Nav_FindPath), 0x0041DFA0 (Nav_ExpandNode) |
| `0x0049E3A0` | `.bss` | `–` | 2 | AND-accumulated seen tile bits | 0x0041CC50 (Scanner_UpdateTerminatorVision), 0x0041CEB0 (Scanner_CastVisionRay) |
| `0x0049E3A8` | `.bss` | `–` | 2 | Angle delta to acquired target; ActiveProjectileCount | 0x0041E330 (Combat_FindClosestTarget), 0x004242E0 (Orders_ScanAndOverwatchFire) |
| `0x0049E3AC` | `.bss` | `–` | 2 | Active frontier queue write ptr | 0x0041DC00 (Nav_FindPath), 0x0041DFA0 (Nav_ExpandNode) |
| `0x0049E3B0` | `.bss` | `–` | 2 | Temp waypoint edge write cursor; Temp edge pool start ptr | 0x0041BEF0 (Grid_BuildMapAndNavGraph), 0x0041DC00 (Nav_FindPath) |
| `0x0049E420` | `.bss` | `–` | 2 | VoiceVolumeShift; Radio/other-squad voice flag | 0x0041ADE0 (Voice_BuildAndPlayPhrase), 0x0041B3F0 (Voice_ResolveSpeakerBank) |
| `0x0049E428` | `.bss` | `–` | 2 | Voice letter table 'A'..'E'; Voice letter array[5] | 0x0041B3F0 (Voice_ResolveSpeakerBank), 0x0041B5E0 (Voice_InitFastFiles) |
| `0x0049E430` | `.bss` | `–` | 1 | voice_phrase_wav_list | 0x00407BE0 (Voice_StreamThreadProc) |
| `0x0049E448` | `.bss` | `–` | 2 | VoiceRateIndex; Current voice slot index | 0x0041ADE0 (Voice_BuildAndPlayPhrase), 0x0041B3F0 (Voice_ResolveSpeakerBank) |
| `0x0049E4B8` | `.bss` | `–` | 3 | VoiceActivePriority | 0x0041AB30 (Voice_QueueClips), 0x0041ACA0 (Voice_EnableAndPrimeCooldown), 0x0041ADE0 (Voice_BuildAndPlayPhrase) |
| `0x0049E4E8` | `.bss` | `–` | 1 | sfx_init_counter | 0x0040A3D0 (SFX_InitSystem) |
| `0x0049E508` | `.bss` | `–` | 6 | VoiceCooldownTicks | 0x0041AAA0 (Voice_InitSystem), 0x0041AB20 (Voice_Stop), 0x0041AB30 (Voice_QueueClips), 0x0041ACA0 (Voice_EnableAndPrimeCooldown) |
| `0x0049E510` | `.bss` | `–` | 2 | Terminator voice path slots, stride 0x50; Voice bank path strings, stride 0x50 | 0x0041B3F0 (Voice_ResolveSpeakerBank), 0x0041B5E0 (Voice_InitFastFiles) |
| `0x0049E710` | `.bss` | `–` | 1 | Narrator/briefing voice path | 0x0041B5E0 (Voice_InitFastFiles) |
| `0x0049E764` | `.bss` | `–` | 2 | VoiceSpeakerChar; Current voice letter | 0x0041ADE0 (Voice_BuildAndPlayPhrase), 0x0041B3F0 (Voice_ResolveSpeakerBank) |
| `0x0049E770` | `.bss` | `–` | 1 | VoiceClipStringBuf[5][15] | 0x0041AB30 (Voice_QueueClips) |
| `0x0049E7C0` | `.bss` | `–` | 1 | VoiceClipPtrList[5] | 0x0041AB30 (Voice_QueueClips) |
| `0x0049E7D4` | `.bss` | `–` | 2 | VoiceGrammarLanguageIdx; Current voice bank mode | 0x0041ADE0 (Voice_BuildAndPlayPhrase), 0x0041B3F0 (Voice_ResolveSpeakerBank) |
| `0x0049E7D8` | `.bss` | `–` | 2 | menu_selected_index; Currently highlighted menu item index | 0x00408020 (Frontend_RunMenu), 0x004134C0 (Frontend_DrawMenuItemCels) |
| `0x0049E7E4` | `.bss` | `–` | 1 | MissionsHufTable | 0x0040F640 (Mission_LoadHufArchive) |
| `0x0049E8F8` | `.bss` | `–` | 2 | CampaignSlotMissions[8] | 0x00419DE0 (Campaign_ScanAndCreateFreshSlot), 0x0041A0F0 (Campaign_BuildSlotLabels) |
| `0x0049E900` | `.bss` | `–` | 1 | menu_prev_selected_index | 0x00408020 (Frontend_RunMenu) |
| `0x0049E910` | `.bss` | `–` | 2 | CampaignSaveScratch_128B | 0x00419DE0 (Campaign_ScanAndCreateFreshSlot), 0x0041A1E0 (Campaign_SelectSlotAndBrief) |
| `0x0049EA38` | `.bss` | `–` | 3 | TalkingHeadEyePattern | 0x0041A420 (Campaign_RunBriefingScreen), 0x0041A620 (Campaign_DrawTalkingHead), 0x0041A6F0 (Campaign_StepTalkingHeadAnim) |
| `0x0049EA40` | `.bss` | `–` | 3 | CampaignSlotLeaderIDs[8] | 0x00419DE0 (Campaign_ScanAndCreateFreshSlot), 0x0041A0F0 (Campaign_BuildSlotLabels), 0x0041A1E0 (Campaign_SelectSlotAndBrief) |
| `0x0049EA50` | `.bss` | `–` | 5 | CampaignSlotBoxes[10]; Menu item cel slot pointer array | 0x004134C0 (Frontend_DrawMenuItemCels), 0x00413520 (Frontend_BuildMenuPage), 0x00419D90 (Campaign_AllocSlotBoxes), 0x0041A0F0 (Campaign_BuildSlotLabels) |
| `0x0049EA78` | `.bss` | `–` | 3 | TalkingHeadMouthPattern | 0x0041A420 (Campaign_RunBriefingScreen), 0x0041A620 (Campaign_DrawTalkingHead), 0x0041A6F0 (Campaign_StepTalkingHeadAnim) |
| `0x0049EA7C` | `.bss` | `–` | 3 | TalkingHeadTick | 0x0041A420 (Campaign_RunBriefingScreen), 0x0041A620 (Campaign_DrawTalkingHead), 0x0041A6F0 (Campaign_StepTalkingHeadAnim) |
| `0x0049EAD0` | `.bss` | `–` | 3 | CampaignSlotCount | 0x00419DE0 (Campaign_ScanAndCreateFreshSlot), 0x0041A0F0 (Campaign_BuildSlotLabels), 0x0041A1E0 (Campaign_SelectSlotAndBrief) |
| `0x0049EAD4` | `.bss` | `–` | 1 | surface pixel color bitmask | 0x004040B0 (HalDDraw_CreatePrimaryAndBackBuffer) |
| `0x0049EAD8` | `.bss` | `–` | 3 | software cursor target framebuffer ptr; primary_surface_pitch; g_backbuffer_ptr_cache | 0x00404970 (HalInput_UpdateSoftwareCursor), 0x00408E50 (Hal_PresentAndPollInput), 0x0042A830 (MissionFrameLoop) |
| `0x0049EAE0` | `.bss` | `–` | 2 | DirectDraw lock DDSURFACEDESC | 0x004024E0 (Tact_RenderOpenTransition), 0x00402590 (Tact_RenderFrame) |
| `0x0049EB4C` | `.bss` | `–` | 1 | hCurrentProcess | 0x004197E0 (Hal_WinMain) |
| `0x0049EB84` | `.bss` | `–` | 1 | hDefaultCursor | 0x00419900 (Hal_CreateMainWindow) |
| `0x0049EB88` | `.bss` | `–` | 6 | application window active flag; AppActiveFlag; WindowActiveFlag | 0x004018B0 (TGV_WriteAudioPCM), 0x00401CD0 (TGV_GetNextAudioChunk), 0x0040ECE0 (MainGame), 0x00419880 (Hal_PumpMessages) |
| `0x0049EB90` | `.bss` | `–` | 3 | hMainWnd; main HWND | 0x00403EE0 (HalDDraw_InitDisplay), 0x00419900 (Hal_CreateMainWindow), 0x00419D10 (Hal_InitApp) |
| `0x0049EC0C` | `.bss` | `–` | 2 | MouseLastX | 0x004196E0 (Hal_OnMouseMove), 0x00419BF0 (Hal_TranslateKeyEvent) |
| `0x0049EC10` | `.bss` | `–` | 2 | MouseLastY | 0x004196E0 (Hal_OnMouseMove), 0x00419BF0 (Hal_TranslateKeyEvent) |
| `0x0049EC14` | `.bss` | `–` | 2 | screen center X in display pixels; ScreenCenterX | 0x00404B50 (HalInput_ShowCenterCursor), 0x00419510 (Hal_InitMouseMetrics) |
| `0x0049EC18` | `.bss` | `–` | 2 | display X scale factor; MouseScaleX_F16 | 0x00404970 (HalInput_UpdateSoftwareCursor), 0x00419510 (Hal_InitMouseMetrics) |
| `0x0049EC1C` | `.bss` | `–` | 2 | screen center Y in display pixels; ScreenCenterY | 0x00404B50 (HalInput_ShowCenterCursor), 0x00419510 (Hal_InitMouseMetrics) |
| `0x0049EC20` | `.bss` | `–` | 2 | display Y scale factor; MouseScaleY_F16 | 0x00404970 (HalInput_UpdateSoftwareCursor), 0x00419510 (Hal_InitMouseMetrics) |
| `0x0049EC24` | `.bss` | `–` | 1 | ScreenWidth | 0x00419510 (Hal_InitMouseMetrics) |
| `0x0049EC28` | `.bss` | `–` | 1 | LastKeyCursorX_F16 | 0x00419BF0 (Hal_TranslateKeyEvent) |
| `0x0049EC2C` | `.bss` | `–` | 1 | LastKeyCursorY_F16 | 0x00419BF0 (Hal_TranslateKeyEvent) |
| `0x0049EC30` | `.bss` | `–` | 1 | ScreenHeight | 0x00419510 (Hal_InitMouseMetrics) |
| `0x0049EC34` | `.bss` | `–` | 1 | RecoveredObjectCount | 0x00418C00 (Debrief_AddRecoveredObjectsRow) |
| `0x0049EC38` | `.bss` | `–` | 1 | prompt_text_obj | 0x004088A0 (Frontend_ShowPromptAndWait) |
| `0x0049EC3C` | `.bss` | `–` | 1 | BtnCel_Bit4 | 0x00419290 (Debrief_RunActionMenu) |
| `0x0049EC40` | `.bss` | `–` | 4 | DebriefRowBoxes[12] | 0x00417F70 (Debrief_AllocStatRowBoxes), 0x00418280 (Debrief_ShowStandaloneStats), 0x004186E0 (Debrief_AppendAwardIconRow), 0x00418D80 (Debrief_AddStatRow) |
| `0x0049EC70` | `.bss` | `–` | 1 | TempAwardCelCopy | 0x004186E0 (Debrief_AppendAwardIconRow) |
| `0x0049ECC8` | `.bss` | `–` | 1 | BtnCel_Bit2 | 0x00419290 (Debrief_RunActionMenu) |
| `0x0049ECCC` | `.bss` | `–` | 4 | MissionRatingScore | 0x00418280 (Debrief_ShowStandaloneStats), 0x00418990 (Debrief_AddEnemyKillRows), 0x00418AA0 (Debrief_AddSingleUnitKillsRow), 0x00418C00 (Debrief_AddRecoveredObjectsRow) |
| `0x0049ECD0` | `.bss` | `–` | 3 | DebriefRowCount | 0x00418280 (Debrief_ShowStandaloneStats), 0x004186E0 (Debrief_AppendAwardIconRow), 0x00418D80 (Debrief_AddStatRow) |
| `0x0049ECD4` | `.bss` | `–` | 3 | LastActorTerminatorIdx; SelectedHeroIndex | 0x0040B350 (Obj_OnObjectMovedOrDropped), 0x0040B4E0 (Obj_CountCarriedObjects), 0x00418280 (Debrief_ShowStandaloneStats) |
| `0x0049ECD8` | `.bss` | `–` | 1 | BtnCel_Bit1 | 0x00419290 (Debrief_RunActionMenu) |
| `0x0049ECDC` | `.bss` | `–` | 1 | BtnCel_Bit8 | 0x00419290 (Debrief_RunActionMenu) |
| `0x0049ECE0` | `.bss` | `–` | 1 | prompt_sprite_obj | 0x004088A0 (Frontend_ShowPromptAndWait) |
| `0x0049ECE4` | `.bss` | `–` | 1 | Lzh_OutCount | 0x00417DB0 (Lzh_Decode) |
| `0x0049ECF0` | `.bss` | `–` | 4 | Lzh_Son[627] | 0x004179B0 (Lzh_StartHuff), 0x00417A40 (Lzh_Reconst), 0x00417B70 (Lzh_UpdateTree), 0x00417D20 (Lzh_DecodeChar) |
| `0x0049F6B8` | `.bss` | `–` | 1 | Lzh_RootSon | 0x00417D20 (Lzh_DecodeChar) |
| `0x0049F6C0` | `.bss` | `–` | 3 | Lzh_Prnt[941] | 0x004179B0 (Lzh_StartHuff), 0x00417A40 (Lzh_Reconst), 0x00417B70 (Lzh_UpdateTree) |
| `0x004A008C` | `.bss` | `–` | 2 | Lzh_LeafPrnt[314] | 0x004179B0 (Lzh_StartHuff), 0x00417B70 (Lzh_UpdateTree) |
| `0x004A0580` | `.bss` | `–` | 1 | Lzh_RingBuf[4096] | 0x00417DB0 (Lzh_Decode) |
| `0x004A15C0` | `.bss` | `–` | 2 | Lzh_InBuf | 0x00417EE0 (Lzh_ReadInByte), 0x00417F20 (Lzh_DecompressMem) |
| `0x004A15C4` | `.bss` | `–` | 2 | Lzh_InPos | 0x00417EE0 (Lzh_ReadInByte), 0x00417F20 (Lzh_DecompressMem) |
| `0x004A15D0` | `.bss` | `–` | 3 | Lzh_Freq[628] | 0x004179B0 (Lzh_StartHuff), 0x00417A40 (Lzh_Reconst), 0x00417B70 (Lzh_UpdateTree) |
| `0x004A1F98` | `.bss` | `–` | 1 | Lzh_RootFreq | 0x00417B70 (Lzh_UpdateTree) |
| `0x004A1F9C` | `.bss` | `–` | 1 | Lzh_FreqSentinel | 0x004179B0 (Lzh_StartHuff) |
| `0x004A1FA4` | `.bss` | `–` | 2 | Lzh_OutBuf | 0x00417F00 (Lzh_WriteOutByte), 0x00417F20 (Lzh_DecompressMem) |
| `0x004A1FA8` | `.bss` | `–` | 1 | Lzh_TextSize | 0x00417DB0 (Lzh_Decode) |
| `0x004A1FAC` | `.bss` | `–` | 2 | Lzh_OutPos | 0x00417F00 (Lzh_WriteOutByte), 0x00417F20 (Lzh_DecompressMem) |
| `0x004A1FB4` | `.bss` | `–` | 2 | BlueShift | 0x00417610 (Hal_InitPixelFormatMasks), 0x00417690 (Hal_Build16BitBlendLUT) |
| `0x004A1FB8` | `.bss` | `–` | 2 | RedShift | 0x00417610 (Hal_InitPixelFormatMasks), 0x00417690 (Hal_Build16BitBlendLUT) |
| `0x004A1FBC` | `.bss` | `–` | 2 | GreenShift | 0x00417610 (Hal_InitPixelFormatMasks), 0x00417690 (Hal_Build16BitBlendLUT) |
| `0x004A1FC0` | `.bss` | `–` | 2 | BlueMask | 0x00417610 (Hal_InitPixelFormatMasks), 0x00417690 (Hal_Build16BitBlendLUT) |
| `0x004A1FC4` | `.bss` | `–` | 2 | RedMask | 0x00417610 (Hal_InitPixelFormatMasks), 0x00417690 (Hal_Build16BitBlendLUT) |
| `0x004A1FC8` | `.bss` | `–` | 2 | GreenMask | 0x00417610 (Hal_InitPixelFormatMasks), 0x00417690 (Hal_Build16BitBlendLUT) |
| `0x004A1FD0` | `.bss` | `–` | 4 | active 8-bit RGB palette table; Target/backup RGBA palette table[256]; ActivePalette256 | 0x00404610 (HalDDraw_PresentOffscreenToBack), 0x00414430 (TGV_DecodeKeyFrame), 0x004174B0 (Hal_SetPaletteFade), 0x00432960 (Lbm_DecodeILBM) |
| `0x004A23F8` | `.bss` | `–` | 3 | TGV_FrameBuf0; tgv_buf0 | 0x004079F0 (TGV_InitDecoderContext), 0x00417220 (TGV_InitBuffers), 0x004173F0 (TGV_InitPlayer) |
| `0x004A23FC` | `.bss` | `–` | 3 | TGV_FrameBuf1; tgv_buf1 | 0x004079F0 (TGV_InitDecoderContext), 0x00417220 (TGV_InitBuffers), 0x004173F0 (TGV_InitPlayer) |
| `0x004A2400` | `.bss` | `–` | 3 | TGV_WorkBuf_4B00; tgv_buf2 | 0x004079F0 (TGV_InitDecoderContext), 0x00417220 (TGV_InitBuffers), 0x004173F0 (TGV_InitPlayer) |
| `0x004A2404` | `.bss` | `–` | 3 | TGV_WorkBuf_780; tgv_buf3 | 0x004079F0 (TGV_InitDecoderContext), 0x00417220 (TGV_InitBuffers), 0x004173F0 (TGV_InitPlayer) |
| `0x004A2714` | `.bss` | `–` | 1 | TGV_SurfPtr0 | 0x00417220 (TGV_InitBuffers) |
| `0x004A2718` | `.bss` | `–` | 1 | TGV_SurfPtr1 | 0x00417220 (TGV_InitBuffers) |
| `0x004A271C` | `.bss` | `–` | 2 | Fullscreen blend/fade CCB; pPrimaryScreenDesc | 0x004162B0 (Mission_UpdateFadeOut), 0x004170C0 (Hal_InitScreenDescriptors) |
| `0x004A2724` | `.bss` | `–` | 2 | Fullscreen blit CCB struct; pScreenDesc0 | 0x00415C90 (Mission_ApplyScreenShake), 0x004170C0 (Hal_InitScreenDescriptors) |
| `0x004A2728` | `.bss` | `–` | 7 | ScannerOutputCel; Tact_MapCel; scanner top-left origin ptr | 0x00404DE0 (HalInput_HitTestScannerRegion), 0x004170C0 (Hal_InitScreenDescriptors), 0x00433CF0 (Tact_UpdateAndDrawBriefingMap), 0x00433F70 (Tact_UpdateStateAndDrawScanner) |
| `0x004A272C` | `.bss` | `–` | 3 | Last loaded file buffer pointer | 0x00416D70 (FastFile_LoadCCBFile), 0x00416F30 (FastFile_LoadChunkedFileBE), 0x00416FB0 (FastFile_LoadChunkedFileLE) |
| `0x004A2730` | `.bss` | `–` | 3 | Last loaded file byte length | 0x00416D70 (FastFile_LoadCCBFile), 0x00416F30 (FastFile_LoadChunkedFileBE), 0x00416FB0 (FastFile_LoadChunkedFileLE) |
| `0x004A2734` | `.bss` | `–` | 2 | Briefing voice line currently playing flag; Briefing voice line playing flag | 0x00416850 (Briefing_TickObjectiveWalkthrough), 0x00416AC0 (Briefing_StopObjectiveWalkthrough) |
| `0x004A2738` | `.bss` | `–` | 3 | Current objective encoded speech ID | 0x00416850 (Briefing_TickObjectiveWalkthrough), 0x00416920 (Briefing_AdvanceNextObjective), 0x00416A30 (Briefing_FocusMapOnObjective) |
| `0x004A273C` | `.bss` | `–` | 2 | Objective speech numeric arg 1 | 0x00416AF0 (Briefing_SpeakObjectiveLine), 0x00416B70 (Briefing_EncodeObjectiveSpeechId) |
| `0x004A2740` | `.bss` | `–` | 2 | Objective speech object/item arg 2 | 0x00416AF0 (Briefing_SpeakObjectiveLine), 0x00416B70 (Briefing_EncodeObjectiveSpeechId) |
| `0x004A2744` | `.bss` | `–` | 2 | Objective speech count arg 3 | 0x00416AF0 (Briefing_SpeakObjectiveLine), 0x00416B70 (Briefing_EncodeObjectiveSpeechId) |
| `0x004A2748` | `.bss` | `–` | 2 | Briefing voice speaker ID | 0x00416830 (Briefing_StartObjectiveWalkthrough), 0x00416AF0 (Briefing_SpeakObjectiveLine) |
| `0x004A274C` | `.bss` | `–` | 2 | Briefing map pan/highlight active flag; Briefing map pan active flag | 0x00416850 (Briefing_TickObjectiveWalkthrough), 0x00416AC0 (Briefing_StopObjectiveWalkthrough) |
| `0x004A2760` | `.bss` | `–` | 2 | Static strip descriptor array, stride 20 bytes; Static strip descriptor array | 0x00415760 (Mission_StartDeathStaticEffect), 0x004158D0 (Mission_UpdateDeathStaticEffect) |
| `0x004A27DC` | `.bss` | `–` | 2 | Terminator pathfinding enabled flag; FreezeTimeOrAIActiveFlag | 0x0041DC00 (Nav_FindPath), 0x00421E40 (Orders_ExecuteCurrentOrder) |
| `0x004A27E0` | `.bss` | `–` | 1 | input device handle | 0x00404750 (HalInput_InitPad) |
| `0x004A27E4` | `.bss` | `–` | 1 | Measured 4-frame elapsed ms delta | 0x004166B0 (Hal_WaitFramePacing) |
| `0x004A27E8` | `.bss` | `–` | 3 | Active mission difficulty level; DifficultyModifier | 0x00414930 (StartMission), 0x004154C0 (LoadMission), 0x00424FB0 (CloseAssault_StartEngagement) |
| `0x004A27EC` | `.bss` | `–` | 2 | Saved pre-pause simulation state | 0x00415FA0 (Mission_EnterPauseMenu), 0x00416110 (Mission_EnterNetSyncWait) |
| `0x004A27F0` | `.bss` | `–` | 2 | QPC ticks-per-ms << 8 divisor | 0x00416760 (Hal_GetTimeMs), 0x004167C0 (Hal_InitTimer) |
| `0x004A27F4` | `.bss` | `–` | 1 | First frame of mission flag | 0x00415160 (Mission_PostFrameAndModeCheck) |
| `0x004A2800` | `.bss` | `–` | 1 | InitialSquadScaleDenom | 0x004105C0 (Stealer_ScaleSpawnBudget) |
| `0x004A2804` | `.bss` | `–` | 2 | Fade-out brightness step 0x1f..0 | 0x00416280 (Mission_StartFadeOut), 0x004162B0 (Mission_UpdateFadeOut) |
| `0x004A280C` | `.bss` | `–` | 1 | Strip height in scanlines | 0x00415760 (Mission_StartDeathStaticEffect) |
| `0x004A2814` | `.bss` | `–` | 2 | Stealer pathfinding enabled flag; AI_FlowFieldFlag2 | 0x0041DC00 (Nav_FindPath), 0x004327E0 (Stealer_UpdateFlowFieldIfEnabled) |
| `0x004A2818` | `.bss` | `–` | 2 | Active static strip count 3..6; Remaining active static strips | 0x00415760 (Mission_StartDeathStaticEffect), 0x004158D0 (Mission_UpdateDeathStaticEffect) |
| `0x004A281D` | `.bss` | `–` | 2 | QueryPerformanceCounter available flag | 0x00416760 (Hal_GetTimeMs), 0x004167C0 (Hal_InitTimer) |
| `0x004A2820` | `.bss` | `–` | 2 | 4-slot rolling frame timestamp ring buffer | 0x00414930 (StartMission), 0x004166B0 (Hal_WaitFramePacing) |
| `0x004A2840` | `.bss` | `–` | 2 | 64-bit QPC initial timestamp | 0x00416760 (Hal_GetTimeMs), 0x004167C0 (Hal_InitTimer) |
| `0x004A2848` | `.bss` | `–` | 21 | CheatAndModeFlags; GameAndCheatFlags; game_state_flags | 0x0040A1F0 (Objects_UpdateHazardGauge), 0x0040AA50 (SFX_Play), 0x0040B350 (Obj_OnObjectMovedOrDropped), 0x0040D350 (Weapon_Fire) |
| `0x004A284C` | `.bss` | `–` | 3 | Freeze-time / tactical pause flag; Freeze-time flag; AI_FlowFieldFlag1 | 0x0041C580 (UpdateGridOccupancy), 0x0041DC00 (Nav_FindPath), 0x004327E0 (Stealer_UpdateFlowFieldIfEnabled) |
| `0x004A2850` | `.bss` | `–` | 1 | Mission asset load bitmask | 0x00414930 (StartMission) |
| `0x004A2860` | `.bss` | `–` | 1 | Credits CCB pointers[10] | 0x00414620 (Frontend_PlayCreditsSlideshow) |
| `0x004A2890` | `.bss` | `–` | 1 | Credits CCB structs[9] | 0x00414620 (Frontend_PlayCreditsSlideshow) |
| `0x004A2C2C` | `.bss` | `–` | 2 | Credits user-skip flag | 0x00414620 (Frontend_PlayCreditsSlideshow), 0x004148C0 (Frontend_CreditsWaitTicks) |
| `0x004A2C30` | `.bss` | `–` | 1 | Credits pixel buffer pointers[9] | 0x00414620 (Frontend_PlayCreditsSlideshow) |
| `0x004A2C5C` | `.bss` | `–` | 1 | Last decompressed keyframe byte size | 0x00414430 (TGV_DecodeKeyFrame) |
| `0x004A2C60` | `.bss` | `–` | 4 | Menu item -> mission ID table | 0x00413060 (Frontend_RunMissionSelectMenu), 0x004139A0 (Frontend_PopulateMissionRange), 0x00413A30 (Frontend_MatchNetSessionList), 0x00413A90 (Frontend_PopulateNetSessionList) |
| `0x004A2CF1` | `.bss` | `–` | 1 | Page is Story Database flag | 0x00413520 (Frontend_BuildMenuPage) |
| `0x004A2CF4` | `.bss` | `–` | 5 | Current menu item count; Current menu page item count | 0x00413060 (Frontend_RunMissionSelectMenu), 0x004134C0 (Frontend_DrawMenuItemCels), 0x00413520 (Frontend_BuildMenuPage), 0x004139A0 (Frontend_PopulateMissionRange) |
| `0x004A2CF8` | `.bss` | `–` | 1 | Network host flag | 0x00413060 (Frontend_RunMissionSelectMenu) |
| `0x004A2CF9` | `.bss` | `–` | 1 | Page is Solo/Host/Join selector flag | 0x00413520 (Frontend_BuildMenuPage) |
| `0x004A2D00` | `.bss` | `–` | 2 | Menu item -> next page ID table | 0x00413060 (Frontend_RunMissionSelectMenu), 0x00413520 (Frontend_BuildMenuPage) |
| `0x004A2D14` | `.bss` | `–` | 1 | Selected mission ID | 0x00413060 (Frontend_RunMissionSelectMenu) |
| `0x004A2D18` | `.bss` | `–` | 1 | Briefing screen sub-state flag | 0x00413BB0 (Frontend_RunBriefingScreen) |
| `0x004A2D1C` | `.bss` | `–` | 3 | Network mission mode flag | 0x00413060 (Frontend_RunMissionSelectMenu), 0x00413520 (Frontend_BuildMenuPage), 0x004139A0 (Frontend_PopulateMissionRange) |
| `0x004A2D20` | `.bss` | `–` | 1 | Current frontend menu page ID | 0x00413060 (Frontend_RunMissionSelectMenu) |
| `0x004A2D40` | `.bss` | `–` | 3 | Page lists launchable missions flag | 0x00413520 (Frontend_BuildMenuPage), 0x004139A0 (Frontend_PopulateMissionRange), 0x00413A90 (Frontend_PopulateNetSessionList) |
| `0x004A2D4C` | `.bss` | `–` | 2 | Active stealers within 8 tiles of Terminators; g_near_enemy_count_a | 0x00412EA0 (Stealer_AccumulateThreatCounters), 0x0042AE10 (Voice_EvaluateThreatLevel) |
| `0x004A2D50` | `.bss` | `–` | 2 | Active stealers in Terminator fire line/LOS; g_near_enemy_count_b | 0x00412EA0 (Stealer_AccumulateThreatCounters), 0x0042AE10 (Voice_EvaluateThreatLevel) |
| `0x004A2D54` | `.bss` | `–` | 2 | Active psychic power SFX ID | 0x00412BA0 (Stealer_StartPsychicLoopSFX), 0x00412BD0 (Stealer_MaintainPsychicLoopSFX) |
| `0x004A2D58` | `.bss` | `–` | 2 | BaseStealerReinforcementBudget | 0x004103E0 (Stealer_InitMissionState), 0x004105C0 (Stealer_ScaleSpawnBudget) |
| `0x004A2D5C` | `.bss` | `–` | 2 | Closest floor stealer to player; Closest stealer pointer | 0x00412C20 (Stealer_TrackClosestToPlayer), 0x00412C80 (Stealer_UpdateScannerAndProximityVoice) |
| `0x004A2D60` | `.bss` | `–` | 2 | ActiveEntryPointCount; Active entry point count | 0x004103E0 (Stealer_InitMissionState), 0x00411040 (Stealer_PickWeightedEntryPoint) |
| `0x004A2D64` | `.bss` | `–` | 8 | Nearest living Terminator pointer | 0x00411200 (Handle_Single_Stealer), 0x00411AC0 (Stealer_TryEngageCloseAssault), 0x00411D50 (Stealer_ChooseRetreatOrCoverTile), 0x00411F10 (Stealer_HybridTryRangedAttack) |
| `0x004A2D68` | `.bss` | `–` | 7 | Distance to nearest living Terminator | 0x00411200 (Handle_Single_Stealer), 0x00411B60 (Stealer_AdvanceMovement), 0x00411F10 (Stealer_HybridTryRangedAttack), 0x004122D0 (Stealer_RefreshTargetIfNeeded) |
| `0x004A2D6C` | `.bss` | `–` | 4 | CurrentStealerPtr; Currently updating stealer pointer | 0x00411180 (Handle_All_Stealers), 0x00421020 (Move_StepWithCollision), 0x004237A0 (Move_CheckTilePassable), 0x00423AA0 (Move_OnEnterTile) |
| `0x004A2D74` | `.bss` | `–` | 3 | Closest stealer distance to player, reset to 0xa0000; Distance to closest floor stealer; Closest stealer distance to player | 0x00411180 (Handle_All_Stealers), 0x00412C20 (Stealer_TrackClosestToPlayer), 0x00412C80 (Stealer_UpdateScannerAndProximityVoice) |
| `0x004A2D78` | `.bss` | `–` | 2 | Preferred isolated/priority Terminator pointer; Isolated priority Terminator pointer | 0x00410980 (Stealer_EvaluateTargetPriorities), 0x00410B20 (Stealer_SelectBestTargetIndex) |
| `0x004A2D80` | `.bss` | `–` | 2 | Target priority weights array[22]; Target priority weights[22] | 0x00410980 (Stealer_EvaluateTargetPriorities), 0x00410B20 (Stealer_SelectBestTargetIndex) |
| `0x004A2DD8` | `.bss` | `–` | 2 | Active moving stealers count; g_blip_detected_count | 0x00412EA0 (Stealer_AccumulateThreatCounters), 0x0042AE10 (Voice_EvaluateThreatLevel) |
| `0x004A2DDC` | `.bss` | `–` | 1 | Image_Moody | 0x0040F190 (Game_InitSubsystems) |
| `0x004A2DE4` | `.bss` | `–` | 2 | current text color/font slot index; ActivePaletteBank | 0x004026E0 (Tact_DrawHeaderText), 0x0040FC90 (Frontend_DispatchHallSelection) |
| `0x004A2E38` | `.bss` | `–` | 1 | MappedFileViewPtr | 0x0040F140 (Game_Shutdown) |
| `0x004A2E3C` | `.bss` | `–` | 1 | HudNameBarSurface | 0x00437EC0 (Hud_UpdateWeaponAndStatusBar) |
| `0x004A2E40` | `.bss` | `–` | 1 | Image_ChpEndFrame | 0x0040F190 (Game_InitSubsystems) |
| `0x004A2E50` | `.bss` | `–` | 4 | CampaignProfileState; Mission debriefing stats struct; CampaignStateBuffer | 0x0040EA10 (Game_InitStartup), 0x0040FC90 (Frontend_DispatchHallSelection), 0x00415E10 (Mission_RecordDebriefStats), 0x0041F7C0 (InitTerminators) |
| `0x004A2F6C` | `.bss` | `–` | 3 | SelectedMissionId; Mission index to load | 0x0040ECE0 (MainGame), 0x0040FC90 (Frontend_DispatchHallSelection), 0x00414930 (StartMission) |
| `0x004A2F70` | `.bss` | `–` | 2 | IsMultiplayerMission; Mission launch is-network flag | 0x0040ECE0 (MainGame), 0x00414930 (StartMission) |
| `0x004A2F74` | `.bss` | `–` | 2 | ActiveCheatBitmask | 0x0040ECE0 (MainGame), 0x0040F660 (Frontend_HallLoop) |
| `0x004A3020` | `.bss` | `–` | 2 | SavedCheatBitmask | 0x0040F660 (Frontend_HallLoop), 0x0040FC90 (Frontend_DispatchHallSelection) |
| `0x004A3024` | `.bss` | `–` | 1 | MachineSetupConfig[0x68] | 0x004102E0 (Config_LoadFromRegistry) |
| `0x004A3088` | `.bss` | `–` | 2 | NetplayEnabledFlag | 0x0040EC50 (Frontend_EnterHall), 0x0040F190 (Game_InitSubsystems) |
| `0x004A308C` | `.bss` | `–` | 2 | UserSetupConfig[0x30]; UserConfigStruct | 0x004102E0 (Config_LoadFromRegistry), 0x004199E0 (Hal_WndProc) |
| `0x004A3094` | `.bss` | `–` | 1 | global audio volume setting | 0x00401670 (TGV_StartAudioPlay) |
| `0x004A309C` | `.bss` | `–` | 1 | ConfigVideoOption | 0x0040EA10 (Game_InitStartup) |
| `0x004A309E` | `.bss` | `–` | 3 | use_alt_tgv_dir_flag; UseAltTgvDirFlag | 0x00408A60 (TGV_PreloadNamedMovie), 0x00408B70 (TGV_PlayNamedMovie), 0x00417300 (TGV_LoadFile) |
| `0x004A30BC` | `.bss` | `–` | 2 | Image_LibEndFrame | 0x0040F190 (Game_InitSubsystems), 0x0040FD40 (CheatMenu_Run) |
| `0x004A30C0` | `.bss` | `–` | 1 | ScannerLabelSurface | 0x00436790 (Scanner_DrawTerminatorLabels) |
| `0x004A30E0` | `.bss` | `–` | 4 | DebriefTGVCtx; AnimLoop_Chaploop | 0x0040F190 (Game_InitSubsystems), 0x00417FB0 (Debrief_RunMissionEnd), 0x0041A1E0 (Campaign_SelectSlotAndBrief), 0x0041A570 (Campaign_BriefingFrameTick) |
| `0x004A3434` | `.bss` | `–` | 3 | FrontendFont; FrontendFontPtr | 0x004101E0 (CheatMenu_SetOptionRow), 0x00417F70 (Debrief_AllocStatRowBoxes), 0x00419D90 (Campaign_AllocSlotBoxes) |
| `0x004A3440` | `.bss` | `–` | 6 | LabelSpriteTable[]; name_cels_table; LocalizedLabelSprites[] | 0x004073E0 (NetLobby_FormatSlotRow), 0x004101E0 (CheatMenu_SetOptionRow), 0x00413B50 (Frontend_SetMenuSlotLabel), 0x004186E0 (Debrief_AppendAwardIconRow) |
| `0x004A3494` | `.bss` | `–` | 1 | MissionLabelSpriteTable[] | 0x0041A0F0 (Campaign_BuildSlotLabels) |
| `0x004A3660` | `.bss` | `–` | 1 | lobby_cel_selected | 0x00406C20 (NetLobby_InitUI) |
| `0x004A3670` | `.bss` | `–` | 1 | lobby_cel_open | 0x00406C20 (NetLobby_InitUI) |
| `0x004A3678` | `.bss` | `–` | 1 | lobby_cel_taken | 0x00406C20 (NetLobby_InitUI) |
| `0x004A367C` | `.bss` | `–` | 1 | lobby_cel_waiting | 0x00406C20 (NetLobby_InitUI) |
| `0x004A3680` | `.bss` | `–` | 1 | lobby_cel_host | 0x00406C20 (NetLobby_InitUI) |
| `0x004A36AC` | `.bss` | `–` | 1 | AwardBadgeCel | 0x004186E0 (Debrief_AppendAwardIconRow) |
| `0x004A36C0` | `.bss` | `–` | 1 | Display flip/palette context | 0x00414810 (Frontend_ShowCreditsSlide) |
| `0x004A36D0` | `.bss` | `–` | 2 | AnimLoop_Library | 0x0040F190 (Game_InitSubsystems), 0x0040F660 (Frontend_HallLoop) |
| `0x004A3A24` | `.bss` | `–` | 2 | AnimLoop_Chapel | 0x0040F190 (Game_InitSubsystems), 0x0040F660 (Frontend_HallLoop) |
| `0x004A3D78` | `.bss` | `–` | 1 | FileMappingActiveFlag | 0x0040F140 (Game_Shutdown) |
| `0x004A3D88` | `.bss` | `–` | 3 | ProjHitEntityPtr | 0x0040C5A0 (Proj_StepSingle), 0x0040CB00 (Proj_TestCylinderHit), 0x0040CC30 (Proj_RaycastGrid) |
| `0x004A3D90` | `.bss` | `–` | 1 | ProjEndX | 0x0040CC30 (Proj_RaycastGrid) |
| `0x004A3D94` | `.bss` | `–` | 1 | ProjEndY | 0x0040CC30 (Proj_RaycastGrid) |
| `0x004A3D98` | `.bss` | `–` | 2 | ProjEndZ | 0x0040D0E0 (Proj_ClipZBounds), 0x0040D130 (Proj_ScaleStepToDeltaZ) |
| `0x004A3DAC` | `.bss` | `–` | 2 | PlayerJamThreshold; Scaled freeze-time parameter 2 | 0x0040D350 (Weapon_Fire), 0x00415610 (ScaleMissionDifficulty) |
| `0x004A3DB0` | `.bss` | `–` | 1 | ProjDeltaX | 0x0040D130 (Proj_ScaleStepToDeltaZ) |
| `0x004A3DB4` | `.bss` | `–` | 1 | ProjDeltaY | 0x0040D130 (Proj_ScaleStepToDeltaZ) |
| `0x004A3DB8` | `.bss` | `–` | 2 | ProjDeltaZ | 0x0040D0E0 (Proj_ClipZBounds), 0x0040D130 (Proj_ScaleStepToDeltaZ) |
| `0x004A3DC0` | `.bss` | `–` | 2 | SplashVisitedCorners[4]; SplashVisitedCorners[6] | 0x0040E310 (Combat_ApplySplashDamage), 0x0040E410 (Combat_PropagateSplashDir) |
| `0x004A3DC8` | `.bss` | `–` | 2 | ProjBestHitDist | 0x0040C7F0 (Proj_CheckEntityHits), 0x0040CB00 (Proj_TestCylinderHit) |
| `0x004A3DD8` | `.bss` | `–` | 2 | ProjCurX | 0x0040C5A0 (Proj_StepSingle), 0x0040DD90 (Proj_Spawn) |
| `0x004A3DDC` | `.bss` | `–` | 2 | ProjCurY | 0x0040C5A0 (Proj_StepSingle), 0x0040DD90 (Proj_Spawn) |
| `0x004A3DE0` | `.bss` | `–` | 4 | ProjCurZ | 0x0040C5A0 (Proj_StepSingle), 0x0040D0E0 (Proj_ClipZBounds), 0x0040D130 (Proj_ScaleStepToDeltaZ), 0x0040DD90 (Proj_Spawn) |
| `0x004A3DEC` | `.bss` | `–` | 2 | PlayerCoolThreshold; Scaled freeze-time parameter 3 | 0x0040D350 (Weapon_Fire), 0x00415610 (ScaleMissionDifficulty) |
| `0x004A3DF0` | `.bss` | `–` | 2 | ProjBestHitType | 0x0040C7F0 (Proj_CheckEntityHits), 0x0040CB00 (Proj_TestCylinderHit) |
| `0x004A3DF4` | `.bss` | `–` | 3 | ProjVisitedTileFlags | 0x0040C5A0 (Proj_StepSingle), 0x0040C7F0 (Proj_CheckEntityHits), 0x0040CC30 (Proj_RaycastGrid) |
| `0x004A3DFC` | `.bss` | `–` | 2 | PlayerHeatMax; Scaled freeze-time max/regen parameter 1 | 0x0040D350 (Weapon_Fire), 0x00415610 (ScaleMissionDifficulty) |
| `0x004A3E00` | `.bss` | `–` | 2 | loaded_mission_id; PreloadedMissionId | 0x00406DD0 (NetLobby_RunSession), 0x0040BF90 (Mission_StartPreloadThread) |
| `0x004A3E04` | `.bss` | `–` | 2 | PreloadThreadHandle | 0x0040BF90 (Mission_StartPreloadThread), 0x0040BFD0 (Mission_StopPreloadThread) |
| `0x004A3E08` | `.bss` | `–` | 1 | requested_mission_id | 0x00406DD0 (NetLobby_RunSession) |
| `0x004A3E0C` | `.bss` | `–` | 2 | mission_load_event; PreloadStartEvent | 0x00406DD0 (NetLobby_RunSession), 0x0040ECE0 (MainGame) |
| `0x004A3E10` | `.bss` | `–` | 1 | PreloadThreadId | 0x0040BF90 (Mission_StartPreloadThread) |
| `0x004A3E14` | `.bss` | `–` | 1 | PreloadBusyFlag | 0x0040ECE0 (MainGame) |
| `0x004A3E18` | `.bss` | `–` | 2 | ObjectiveWinDelayTicks | 0x0040B700 (Obj_OnStealerKilled), 0x0040BAF0 (Obj_EvaluateAll) |
| `0x004A3E20` | `.bss` | `–` | 1 | loaded_riff_chunk_ptrs | 0x0040A590 (SFX_LoadBank) |
| `0x004A3ED4` | `.bss` | `–` | 3 | sfx_bank_count | 0x0040A3D0 (SFX_InitSystem), 0x0040A470 (SFX_ShutdownSystem), 0x0040AA50 (SFX_Play) |
| `0x004A3EE4` | `.bss` | `–` | 3 | sfx_master_volume | 0x0040A3D0 (SFX_InitSystem), 0x0040AA50 (SFX_Play), 0x0040AE40 (SFX_SetHandleVolume) |
| `0x004A3EEC` | `.bss` | `–` | 2 | sfx_pool_semaphore | 0x0040A3D0 (SFX_InitSystem), 0x0040AA50 (SFX_Play) |
| `0x004A3EF0` | `.bss` | `–` | 5 | sfx_channels[6], stride 0x34; SfxChannels[], stride 0x34 | 0x0040A4B0 (SFX_ResetChannelPool), 0x0040AA50 (SFX_Play), 0x0040AE80 (SFX_FindChannelByHandle), 0x0040AEC0 (SFX_StopAll) |
| `0x004A4028` | `.bss` | `–` | 4 | sfx_bank_table_ptr | 0x0040A3D0 (SFX_InitSystem), 0x0040A470 (SFX_ShutdownSystem), 0x0040A590 (SFX_LoadBank), 0x0040AA50 (SFX_Play) |
| `0x004A4040` | `.bss` | `–` | 6 | sfx_max_channels; SfxChannelCount | 0x0040A3D0 (SFX_InitSystem), 0x0040A4B0 (SFX_ResetChannelPool), 0x0040AA50 (SFX_Play), 0x0040AE80 (SFX_FindChannelByHandle) |
| `0x004A4050` | `.bss` | `–` | 1 | font_atlas_cel_ptr | 0x004094F0 (FontCel_RenderString) |
| `0x004A4060` | `.bss` | `–` | 1 | music_stream_ctx | 0x00409050 (Music_StreamThreadProc) |
| `0x004A4220` | `.bss` | `–` | 1 | music_dsound_buffer | 0x00409050 (Music_StreamThreadProc) |
| `0x004A4254` | `.bss` | `–` | 1 | music_thread_id | 0x00408F60 (Music_InitThread) |
| `0x004A4258` | `.bss` | `–` | 2 | music_thread_handle | 0x00408F60 (Music_InitThread), 0x00409000 (Music_ShutdownThread) |
| `0x004A425C` | `.bss` | `–` | 2 | music_requested_track | 0x00409050 (Music_StreamThreadProc), 0x00409360 (Music_PlayTrack) |
| `0x004A4260` | `.bss` | `–` | 1 | winmm_timer_id | 0x00408A30 (Hal_KillMultimediaTimer) |
| `0x004A4264` | `.bss` | `–` | 3 | tgv_skip_button_mask; SkipVideoInputFlags | 0x004079A0 (TGV_CheckSkipInput), 0x00408A60 (TGV_PreloadNamedMovie), 0x0040ECE0 (MainGame) |
| `0x004A4268` | `.bss` | `–` | 4 | Menu cel rendering enabled flag; menu_draw_enabled; MenuActiveFlag | 0x00408020 (Frontend_RunMenu), 0x004134C0 (Frontend_DrawMenuItemCels), 0x00413BB0 (Frontend_RunBriefingScreen), 0x00419290 (Debrief_RunActionMenu) |
| `0x004A4269` | `.bss` | `–` | 1 | menu_flags | 0x00408020 (Frontend_RunMenu) |
| `0x004A4270` | `.bss` | `–` | 2 | voice_thread_handle | 0x00407B30 (Voice_InitThread), 0x00407B70 (Voice_ShutdownThread) |
| `0x004A4274` | `.bss` | `–` | 1 | voice_thread_id | 0x00407B30 (Voice_InitThread) |
| `0x004A4278` | `.bss` | `–` | 2 | voice_queue_semaphore; hVoiceMutexSemaphore | 0x00407B30 (Voice_InitThread), 0x0041AB30 (Voice_QueueClips) |
| `0x004A427C` | `.bss` | `–` | 1 | voice_master_volume | 0x00407B30 (Voice_InitThread) |
| `0x004A4284` | `.bss` | `–` | 2 | tgv_loader_thread_handle | 0x00407650 (TGV_PlayFileBlocking), 0x004076D0 (TGV_StartPreload) |
| `0x004A4288` | `.bss` | `–` | 1 | tgv_loader_thread_id | 0x004076D0 (TGV_StartPreload) |
| `0x004A428C` | `.bss` | `–` | 4 | TGV audio enabled flag; tgv_has_audio_flag | 0x00401E50 (TGV_AdvanceVideoCursor), 0x00401F10 (TGV_ShutdownAudioStream), 0x00407780 (TGV_RunPlaybackLoop), 0x00407950 (TGV_StopAndCleanup) |
| `0x004A4290` | `.bss` | `–` | 5 | tgv_load_state; TGV playback abort/status code | 0x00401200 (TGV_PrebufferChunks), 0x00407650 (TGV_PlayFileBlocking), 0x004076D0 (TGV_StartPreload), 0x00407780 (TGV_RunPlaybackLoop) |
| `0x004A42A0` | `.bss` | `–` | 1 | tgv_decoder_ctx, 0x344 bytes | 0x004079F0 (TGV_InitDecoderContext) |
| `0x004A45E4` | `.bss` | `–` | 4 | tgv_decoder_ctx_ptr | 0x00407780 (TGV_RunPlaybackLoop), 0x004079F0 (TGV_InitDecoderContext), 0x00407A80 (TGV_DecodeNextFrame), 0x00408B70 (TGV_PlayNamedMovie) |
| `0x004A45F0` | `.bss` | `–` | 2 | lobby_weapon1_cels[11] | 0x00406C20 (NetLobby_InitUI), 0x004073E0 (NetLobby_FormatSlotRow) |
| `0x004A49C0` | `.bss` | `–` | 2 | lobby_weapon2_cels[11] | 0x00406C20 (NetLobby_InitUI), 0x004073E0 (NetLobby_FormatSlotRow) |
| `0x004A4D90` | `.bss` | `–` | 3 | lobby_menu_items[11] | 0x00406C20 (NetLobby_InitUI), 0x00406DD0 (NetLobby_RunSession), 0x004073E0 (NetLobby_FormatSlotRow) |
| `0x004A4DD0` | `.bss` | `–` | 1 | lobby_row_to_term_idx | 0x00406DD0 (NetLobby_RunSession) |
| `0x004A4DD4` | `.bss` | `–` | 1 | lobby_row_to_term_idx[10] | 0x00407340 (NetLobby_BuildSlotList) |
| `0x004A4E00` | `.bss` | `–` | 1 | lobby_show_host_icon | 0x004073E0 (NetLobby_FormatSlotRow) |
| `0x004A4E04` | `.bss` | `–` | 1 | local_assigned_slot | 0x00406DD0 (NetLobby_RunSession) |
| `0x004A4E08` | `.bss` | `–` | 1 | requested_slot | 0x00406DD0 (NetLobby_RunSession) |
| `0x004A4E90` | `.bss` | `–` | 1 | cursor show/redraw pending flag | 0x00404B50 (HalInput_ShowCenterCursor) |
| `0x004A4E98` | `.bss` | `–` | 2 | cursor save-under buffer A ptr | 0x00404750 (HalInput_InitPad), 0x00404BB0 (HalInput_DrawSoftwareCursor) |
| `0x004A4E9C` | `.bss` | `–` | 2 | cursor save-under buffer B ptr | 0x00404750 (HalInput_InitPad), 0x00404BB0 (HalInput_DrawSoftwareCursor) |
| `0x004A4EA4` | `.bss` | `–` | 2 | cursor semaphore handle | 0x00404750 (HalInput_InitPad), 0x00404970 (HalInput_UpdateSoftwareCursor) |
| `0x004A4EB8` | `.bss` | `–` | 4 | last mouse X 16.16 fixed; CursorPosX_F16 | 0x00404970 (HalInput_UpdateSoftwareCursor), 0x00404B50 (HalInput_ShowCenterCursor), 0x00419570 (Hal_OnMouseLButtonDown), 0x004196E0 (Hal_OnMouseMove) |
| `0x004A4EBC` | `.bss` | `–` | 4 | last mouse Y 16.16 fixed; CursorPosY_F16 | 0x00404970 (HalInput_UpdateSoftwareCursor), 0x00404B50 (HalInput_ShowCenterCursor), 0x00419570 (Hal_OnMouseLButtonDown), 0x004196E0 (Hal_OnMouseMove) |
| `0x004A4F30` | `.bss` | `–` | 2 | input WinMM timer ID | 0x00404750 (HalInput_InitPad), 0x00404800 (HalInput_ShutdownPad) |
| `0x004A4F34` | `.bss` | `–` | 8 | CursorActiveFlag; software cursor active flag; Software cursor active flag | 0x00404750 (HalInput_InitPad), 0x00404870 (HalInput_PollFrame), 0x00404BA0 (HalInput_HideCursor), 0x00414E20 (CoreSimAndRender) |
| `0x004A4F40` | `.bss` | `–` | 1 | Per-frame debug counter 1 | 0x004153E0 (Debug_DrawPerfAndCheatHUD) |
| `0x004A4F48` | `.bss` | `–` | 2 | temporary IDirectDraw ptr; lpDD | 0x00403EE0 (HalDDraw_InitDisplay), 0x00432850 (Hal_WaitVBL) |
| `0x004A4F4C` | `.bss` | `–` | 4 | display initialized flag; display initialized / offscreen mode flag; Separate render surface flag | 0x00403EE0 (HalDDraw_InitDisplay), 0x00404700 (HalDDraw_CopyScreenToSurface), 0x0041BD70 (Hal_DDrawInitSurfaces), 0x0042A830 (MissionFrameLoop) |
| `0x004A4F50` | `.bss` | `–` | 1 | bank-switched VRAM flag | 0x00403EE0 (HalDDraw_InitDisplay) |
| `0x004A4F54` | `.bss` | `–` | 1 | hardware blt supported flag | 0x00403EE0 (HalDDraw_InitDisplay) |
| `0x004A4F58` | `.bss` | `–` | 4 | pending unit-cycle delta; MenuClickCounter | 0x00402F70 (Tact_Update), 0x00403BC0 (Tact_DrawWidgets), 0x00419570 (Hal_OnMouseLButtonDown), 0x00419630 (Hal_OnMouseRButtonDown) |
| `0x004A4F60` | `.bss` | `–` | 2 | pending order target unit index; pending order packet: unit_idx | 0x00402470 (Tact_Init), 0x00403660 (Tact_BuildOrderPacket) |
| `0x004A4F64` | `.bss` | `–` | 1 | pending order packet: order_id | 0x00403660 (Tact_BuildOrderPacket) |
| `0x004A4F68` | `.bss` | `–` | 1 | pending order packet: arg1 | 0x00403660 (Tact_BuildOrderPacket) |
| `0x004A4F6C` | `.bss` | `–` | 1 | pending order packet: arg2 | 0x00403660 (Tact_BuildOrderPacket) |
| `0x004A4F70` | `.bss` | `–` | 1 | pending order packet: arg3/flags | 0x00403660 (Tact_BuildOrderPacket) |
| `0x004A5020` | `.bss` | `–` | 1 | secondary pending order unit index | 0x00402470 (Tact_Init) |
| `0x004A503C` | `.bss` | `–` | 2 | simulated overwatch/guard state | 0x00402B20 (Tact_RebuildOrderQueueUI), 0x004038A0 (Tact_GetOrderIconFlags) |
| `0x004A5040` | `.bss` | `–` | 1 | next-order preview widget index | 0x00402B20 (Tact_RebuildOrderQueueUI) |
| `0x004A5044` | `.bss` | `–` | 2 | currently selected order type ID | 0x00402710 (Tact_RefreshUnitPanel), 0x00402F70 (Tact_Update) |
| `0x004A5048` | `.bss` | `–` | 1 | Freeze-Time invert display flag | 0x004028F0 (Tact_UpdateMeters) |
| `0x004A504C` | `.bss` | `–` | 1 | UI click feedback SFX pitch/code | 0x00403660 (Tact_BuildOrderPacket) |
| `0x004A5050` | `.bss` | `–` | 1 | pending order-cycle delta | 0x00402F70 (Tact_Update) |
| `0x004A5054` | `.bss` | `–` | 1 | pending order valid flag | 0x00403660 (Tact_BuildOrderPacket) |
| `0x004A5055` | `.bss` | `–` | 2 | can append more orders flag | 0x00402B20 (Tact_RebuildOrderQueueUI), 0x00402F70 (Tact_Update) |
| `0x004A5058` | `.bss` | `–` | 4 | tactical selected Terminator index; g_fallback_term_idx | 0x00402490 (Tact_OpenScreen), 0x00402710 (Tact_RefreshUnitPanel), 0x00403B10 (Tact_CycleSelectedUnit), 0x00428900 (Draw_Main_View) |
| `0x004A505C` | `.bss` | `–` | 3 | active unit order queue ptr | 0x00402710 (Tact_RefreshUnitPanel), 0x00402B20 (Tact_RebuildOrderQueueUI), 0x00403570 (Tact_ApplyPendingOrder) |
| `0x004A5060` | `.bss` | `–` | 3 | current queued order count 0..5; current queued order count; SelectedWaypointIdx | 0x00402B20 (Tact_RebuildOrderQueueUI), 0x00402F70 (Tact_Update), 0x00436970 (Scanner_DrawWaypoints) |
| `0x004A5064` | `.bss` | `–` | 1 | candidate Terminator index | 0x00403B10 (Tact_CycleSelectedUnit) |
| `0x004A506C` | `.bss` | `–` | 2 | tgv_video_eof | 0x00407780 (TGV_RunPlaybackLoop), 0x00407A80 (TGV_DecodeNextFrame) |
| `0x004A5070` | `.bss` | `–` | 2 | TGV audio bytes per 1/15s video frame; TGV audio bytes per video frame | 0x00401290 (TGV_InitAudioStream), 0x004016E0 (TGV_AdvanceAudioClock) |
| `0x004A5074` | `.bss` | `–` | 1 | TGV last audio clock byte offset | 0x004016E0 (TGV_AdvanceAudioClock) |
| `0x004A507C` | `.bss` | `–` | 2 | TGV stereo flag = channels - 1; TGV stereo flag | 0x00401290 (TGV_InitAudioStream), 0x00401780 (TGV_DecodeNextAudioChunk) |
| `0x004A5080` | `.bss` | `–` | 2 | TGV current audio payload ptr | 0x00401780 (TGV_DecodeNextAudioChunk), 0x00401CD0 (TGV_GetNextAudioChunk) |
| `0x004A5084` | `.bss` | `–` | 2 | TGV WinMM timer ID | 0x004014F0 (TGV_StartFrameTimer), 0x00401EF0 (TGV_StopFrameTimer) |
| `0x004A5088` | `.bss` | `–` | 5 | TGV decoded audio frame count; tgv_audio_frame_clock | 0x00401000 (TGV_InitStreamBuffer), 0x00401510 (TGV_AudioThreadProc), 0x004016E0 (TGV_AdvanceAudioClock), 0x00401780 (TGV_DecodeNextAudioChunk) |
| `0x004A508C` | `.bss` | `–` | 4 | TGV played audio frame clock; tgv_timer_frame_clock | 0x00401000 (TGV_InitStreamBuffer), 0x00401510 (TGV_AudioThreadProc), 0x004016E0 (TGV_AdvanceAudioClock), 0x00407780 (TGV_RunPlaybackLoop) |
| `0x004A50A4` | `.bss` | `–` | 1 | TGV stream file descriptor | 0x00401070 (TGV_OpenStreamFile) |
| `0x004A50A8` | `.bss` | `–` | 4 | TGV ring buffer base | 0x00401000 (TGV_InitStreamBuffer), 0x00401BD0 (TGV_GetNextVideoChunk), 0x00401CD0 (TGV_GetNextAudioChunk), 0x00401EC0 (TGV_CloseStreamBuffer) |
| `0x004A50B0` | `.bss` | `–` | 3 | TGV video read cursor | 0x00401000 (TGV_InitStreamBuffer), 0x00401BD0 (TGV_GetNextVideoChunk), 0x00401E50 (TGV_AdvanceVideoCursor) |
| `0x004A50B4` | `.bss` | `–` | 2 | TGV DirectSound volume in hundredths of dB; TGV DirectSound volume | 0x00401510 (TGV_AudioThreadProc), 0x00401670 (TGV_StartAudioPlay) |
| `0x004A50B8` | `.bss` | `–` | 4 | TGV stream write cursor | 0x00401000 (TGV_InitStreamBuffer), 0x00401200 (TGV_PrebufferChunks), 0x00401BD0 (TGV_GetNextVideoChunk), 0x00401CD0 (TGV_GetNextAudioChunk) |
| `0x004A50C0` | `.bss` | `–` | 2 | TGV audio compression shift / ADPCM flag; TGV audio compression shift | 0x00401290 (TGV_InitAudioStream), 0x00401780 (TGV_DecodeNextAudioChunk) |
| `0x004A50C4` | `.bss` | `–` | 1 | EA ADPCM decoder state L | 0x00401780 (TGV_DecodeNextAudioChunk) |
| `0x004A50C8` | `.bss` | `–` | 3 | TGV DirectSound write cursor | 0x00401510 (TGV_AudioThreadProc), 0x004018B0 (TGV_WriteAudioPCM), 0x00401AB0 (TGV_FillSilenceToPlayCursor) |
| `0x004A50E4` | `.bss` | `–` | 5 | TGV audio read cursor | 0x00401000 (TGV_InitStreamBuffer), 0x00401200 (TGV_PrebufferChunks), 0x00401CD0 (TGV_GetNextAudioChunk), 0x00401E50 (TGV_AdvanceVideoCursor) |
| `0x004A50E8` | `.bss` | `–` | 1 | TGV reader thread ID | 0x00401070 (TGV_OpenStreamFile) |
| `0x004A50EC` | `.bss` | `–` | 2 | TGV reader thread handle | 0x00401070 (TGV_OpenStreamFile), 0x00401EC0 (TGV_CloseStreamBuffer) |
| `0x004A50F0` | `.bss` | `–` | 4 | TGV DirectSound buffer byte size | 0x00401290 (TGV_InitAudioStream), 0x004016E0 (TGV_AdvanceAudioClock), 0x004018B0 (TGV_WriteAudioPCM), 0x00401AB0 (TGV_FillSilenceToPlayCursor) |
| `0x004A50F4` | `.bss` | `–` | 1 | EA ADPCM decoder state R | 0x00401780 (TGV_DecodeNextAudioChunk) |
| `0x004A50F8` | `.bss` | `–` | 3 | TGV 16-bit PCM flag; TGV 16-bit sample flag | 0x00401290 (TGV_InitAudioStream), 0x00401780 (TGV_DecodeNextAudioChunk), 0x00401AB0 (TGV_FillSilenceToPlayCursor) |
| `0x004A50FC` | `.bss` | `–` | 8 | TGV IDirectSoundBuffer | 0x00401290 (TGV_InitAudioStream), 0x00401510 (TGV_AudioThreadProc), 0x00401670 (TGV_StartAudioPlay), 0x004016B0 (TGV_StopAudioPlay) |
| `0x004A5100` | `.bss` | `–` | 4 | TGV audio EOF flag; tgv_audio_eof | 0x00401510 (TGV_AudioThreadProc), 0x004016B0 (TGV_StopAudioPlay), 0x00401780 (TGV_DecodeNextAudioChunk), 0x00407780 (TGV_RunPlaybackLoop) |
| `0x004A5104` | `.bss` | `–` | 2 | TGV audio worker thread handle | 0x00401290 (TGV_InitAudioStream), 0x00401F10 (TGV_ShutdownAudioStream) |
| `0x004A5108` | `.bss` | `–` | 2 | TGV 8-bit sample flag; TGV 8-bit PCM flag | 0x00401290 (TGV_InitAudioStream), 0x00401780 (TGV_DecodeNextAudioChunk) |
| `0x004A510C` | `.bss` | `–` | 2 | TGV current audio payload size | 0x00401780 (TGV_DecodeNextAudioChunk), 0x00401CD0 (TGV_GetNextAudioChunk) |
| `0x004A5114` | `.bss` | `–` | 3 | TGV file EOF flag | 0x00401BD0 (TGV_GetNextVideoChunk), 0x00401CD0 (TGV_GetNextAudioChunk), 0x00401EC0 (TGV_CloseStreamBuffer) |
| `0x004A5115` | `.bss` | `–` | 5 | TGV audio playing flag | 0x00401000 (TGV_InitStreamBuffer), 0x00401670 (TGV_StartAudioPlay), 0x004016B0 (TGV_StopAudioPlay), 0x004016E0 (TGV_AdvanceAudioClock) |
| `0x004A5118` | `.bss` | `–` | 5 | TGV ring buffer wrap end; TGV ring buffer wrap end = base + 0x40000 | 0x00401000 (TGV_InitStreamBuffer), 0x00401BD0 (TGV_GetNextVideoChunk), 0x00401CD0 (TGV_GetNextAudioChunk), 0x00401E50 (TGV_AdvanceVideoCursor) |
| `0x004A511C` | `.bss` | `–` | 3 | TGV timer active flag | 0x00401000 (TGV_InitStreamBuffer), 0x004014F0 (TGV_StartFrameTimer), 0x00401EF0 (TGV_StopFrameTimer) |
| `0x004A511D` | `.bss` | `–` | 3 | TGV audio stop request flag | 0x00401510 (TGV_AudioThreadProc), 0x00401CD0 (TGV_GetNextAudioChunk), 0x00401F10 (TGV_ShutdownAudioStream) |
