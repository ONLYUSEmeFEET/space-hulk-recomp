# 02 – PE Import Tables & DirectDraw / DirectPlay Shim Boundaries

All virtual addresses (`VA`) and raw file offsets (`raw`) below were verified directly against `HULKW95.EXE` (`ImageBase = 0x00400000`, `EP = 0x0044A340`) and `HULKSET.EXE` (`ImageBase = 0x00400000`, `EP = 0x00404AB0`).

## 1. PE Section Maps

### `HULKW95.EXE` (591,360 bytes)

| Section | Virtual Address | Virtual Size | Raw Offset | Raw Size | Notes |
| :--- | :---: | :---: | :---: | :---: | :--- |
| `.text` | `0x00401000` | `0x571A6` | `0x00400` | `0x57200` | Code (`VA - 0x00400C00 = raw`) |
| `.rdata` | `0x00459000` | `0x001B5` | `0x57600` | `0x00200` | Read-only constants |
| `.data` | `0x0045A000` | `0x4C254` | `0x57800` | `0x29800` | Initialized data (`0x45A000..0x483800`) + BSS (`0x483800..0x4A6254`); includes static 74,796-byte `.MIS` buffer at `0x00460500..0x0047292C` |
| `.idata` | `0x004A7000` | `0x00D9E` | `0x81000` | `0x00E00` | Import directory & IAT |
| `.rsrc` | `0x004A8000` | `0x00C64` | `0x81E00` | `0x00E00` | Icon & `VS_VERSION_INFO` |
| `.reloc` | `0x004A9000` | `0x0981E` | `0x82C00` | `0x09A00` | Base relocations |

### `HULKSET.EXE` (99,840 bytes)

| Section | Virtual Address | Virtual Size | Raw Offset | Raw Size |
| :--- | :---: | :---: | :---: | :---: |
| `.text` | `0x00401000` | `0x10A6F` | `0x00400` | `0x10C00` |
| `.rdata` | `0x00412000` | `0x0020C` | `0x11000` | `0x00400` |
| `.data` | `0x00413000` | `0x04D7C` | `0x11400` | `0x03200` |
| `.idata` | `0x00418000` | `0x00F26` | `0x14600` | `0x01000` |
| `.rsrc` | `0x00419000` | `0x01AD4` | `0x15600` | `0x01C00` |
| `.reloc` | `0x0041B000` | `0x00F6B` | `0x17200` | `0x01000` |

---

## 2. Complete PE Import Summaries

### 2.1 `HULKW95.EXE` (8 DLLs, 125 Total Imports)

- **`DDRAW.dll` (1):** `DirectDrawCreate` (`IAT VA 0x004A7300`, `raw 0x81300`)
- **`DPLAY.dll` (2, by ordinal):**
  - `Ordinal#1` (`DirectPlayCreate`, `IAT VA 0x004A7308`, `raw 0x81308`)
  - `Ordinal#2` (`DirectPlayEnumerate`, `IAT VA 0x004A730C`, `raw 0x8130C`)
- **`DSOUND.dll` (1):** `DirectSoundCreate` (`IAT VA 0x004A7314`, `raw 0x81314`) – single thunk at `0x004382FE` (`raw 0x376FE`), called once at `0x004298B9` (`raw 0x28CB9`)
- **`WINMM.dll` (4):** `joyGetPosEx`, `joyGetDevCapsA`, `timeSetEvent`, `timeKillEvent` *(note: `timeSetEvent` drives a periodic multimedia timer thread that also locks the DirectSound buffer – see string `"TimeFunc() could not lock DirectSoundBuffer"` at `0x00477E98`)*
- **`KERNEL32.dll` (89):** File I/O (`CreateFileA`, `ReadFile`, `WriteFile`, `SetFilePointer`, `CloseHandle`), threading/sync (`CreateThread`, `TerminateThread`, `SetThreadPriority`, `CreateEventA`, `SetEvent`, `ResetEvent`, `CreateSemaphoreA`, `ReleaseSemaphore`, `WaitForSingleObject`, `Sleep`, `InterlockedIncrement/Decrement`), timers (`GetTickCount`, `QueryPerformanceCounter`, `QueryPerformanceFrequency`), memory (`LocalAlloc/Free`, `GlobalAlloc/Free`, `Heap*`), CRT support, `CreateProcessA` (launches `HulkData\Bin\HulkSet.exe`).
- **`USER32.dll` (19):** Window & message loop (`RegisterClassA`, `CreateWindowExA`, `DestroyWindow`, `DefWindowProcA`, `PeekMessageA`, `GetMessageA`, `TranslateMessage`, `DispatchMessageA`, `PostQuitMessage`, `BeginPaint`, `EndPaint`, `UpdateWindow`, `SetFocus`, `GetSystemMetrics`), cursor (`LoadCursorA`, `SetCursor`, `GetCursorPos`, `SetCursorPos`), `LoadIconA`.
- **`GDI32.dll` (1):** `GetStockObject`.
- **`ADVAPI32.dll` (8):** `RegOpenKeyExA`, `RegCloseKey`, `RegQueryValueExA`, `RegSetValueExA`, `RegEnumValueA`, `RegQueryInfoKeyA`, `RegDeleteValueA`, `GetUserNameA`.

### 2.2 `HULKSET.EXE` (7 DLLs, 99 Total Imports)

- **`DDRAW.dll`:** **None** (pure Win32 GDI/PropertySheet configuration GUI).
- **`DPLAY.dll` (2, by ordinal):**
  - `Ordinal#2` (`DirectPlayEnumerate`, `IAT VA 0x0041842C`, `raw 0x14A2C`) -> thunk `0x004043DE` (`raw 0x037DE`) -> called at `0x0040136E` (`raw 0x0076E`) and `0x00401DF0` (`raw 0x011F0`) to populate the network provider list.
  - `Ordinal#1` (`DirectPlayCreate`, `IAT VA 0x00418430`, `raw 0x14A30`) -> thunk `0x004043E4` (`raw 0x037E4`) -> called at `0x0040207B` (`raw 0x0147B`) purely as a probe: if `SUCCEEDED`, immediately calls `lpDP->Release()` (`[eax + 0x08]` at `0x00402096`, `raw 0x01496`).
- **`WINMM.dll` (3):** `joyGetNumDevs`, `joyGetDevCapsA`, `joyGetPosEx`.
- **`COMCTL32.dll` (1):** `PropertySheetA`.
- **`KERNEL32.dll` (54)**, **`USER32.dll` (33)**, **`GDI32.dll` (1: `GetStockObject`)**, **`ADVAPI32.dll` (5: `RegOpenKeyExA`, `RegCreateKeyExA`, `RegQueryValueExA`, `RegSetValueExA`, `RegCloseKey`)**.

---

## 3. Isolated `DDRAW.DLL` Call Sites & SDL2/OpenGL Shim Boundary (`HULKW95.EXE`)

### 3.1 Entry Point & Global COM State

- **DLL Entry Thunk:** `DirectDrawCreate` IAT `0x004A7300` -> JMP thunk `0x004382F8` (`raw 0x376F8`) -> **single call site** `0x00403EF9` (`raw 0x032F9`) inside `dd_init()` (`0x00403EE0`).
- **Global COM Pointers & Video State:**
  - `0x004A4F48` / `0x0045F28C`: `IDirectDraw* g_lpDD`
  - `0x0045F278`: `IDirectDrawSurface* g_lpDDSPrimary` (flipping primary surface, `dwCaps = 0x200218`: `PRIMARYSURFACE | FLIP | COMPLEX | VIDEOMEMORY`, `dwBackBufferCount = 1`)
  - `0x0045F27C`: `IDirectDrawSurface* g_lpDDSBack` (attached back buffer)
  - `0x0045F290` / `0x0045C9CC`: `IDirectDrawPalette* g_lpDDPalette` (256-entry `PALETTEENTRY` array at `0x0049BCB0`)
  - `0x0045A6FC`: `BOOL g_bHighRes16Bit` (`0` = `320x240x8` paletted mode; `1` = `640x480x16` mode with 2x software 8->16-bit palette LUT blitter at `0x00438F0C` using 16-bit LUT `[0x0049CA18]`)
  - `0x0045F280`, `0x0045F284`, `0x0045F288`: active software render surface pointers/pitch managed by `0x0041BD70`

### 3.2 Complete DirectDraw COM Vtable Call-Site Table

| Interface | Method (Vtable Offset) | Call Site VA (Raw Offset) | Owning Function & Role |
| :--- | :--- | :--- | :--- |
| `IDirectDraw` | `SetCooperativeLevel` (`+0x50`) | `0x00403F32` (`0x03332`) | `0x00403EE0` – passes `DDSCL_FULLSCREEN \| EXCLUSIVE \| ALLOWMODEX \| ALLOWREBOOT` (`0x53`) |
| `IDirectDraw` | `SetDisplayMode` (`+0x54`) | `0x00403F5A` (`0x0335A`), `0x00403F77` (`0x03377`), `0x00403FA9` (`0x033A9`) | `0x00403EE0` – tries `640x480x16` if `[0x45A6FC]`, else/fallback `320x240x8` |
| `IDirectDraw` | `GetCaps` (`+0x2C`) | `0x00403FD8` (`0x033D8`) | `0x00403EE0` – probes hardware capabilities |
| `IDirectDraw` | `CreateSurface` (`+0x18`) | `0x004040FB` (`0x034FB`), `0x0040429F` (`0x0369F`) | `0x004040B0` (primary+back chain), `0x00404240` (offscreen `DDSCAPS_OFFSCREENPLAIN` / `SYSTEMMEMORY` surfaces) |
| `IDirectDraw` | `CreatePalette` (`+0x14`) | `0x0040EB00` (`0x0DF00`), `0x0040EC9D` (`0x0E09D`), `0x00429158` (`0x28558`) | `0x0040EA10`, `0x0040EC50`, `0x00429090` – `DDPCAPS_8BIT \| DDPCAPS_ALLOW256` (`0x44`) from `0x0049BCB0` |
| `IDirectDraw` | `WaitForVerticalBlank` (`+0x58`) | `0x00432865` (`0x31C65`) | `0x00432850` – vsync wait |
| `IDirectDrawPalette` | `SetEntries` (`+0x18`) | `0x00429187` (`0x28587`) | `0x00429090` – updates 256 RGB entries in 8-bit mode |
| `IDirectDrawSurface` | `GetCaps` (`+0x38`) | `0x00404127` (`0x03527`), `0x0040418C` (`0x0358C`) | `0x004040B0` – verifies primary & back surface memory placement |
| `IDirectDrawSurface` | `GetAttachedSurface` (`+0x30`) | `0x00404160` (`0x03560`) | `0x004040B0` – retrieves `g_lpDDSBack` (`DDSCAPS_BACKBUFFER = 4`) |
| `IDirectDrawSurface` | `GetPixelFormat` (`+0x54`) | `0x004041C0` (`0x035C0`) | `0x004040B0` – queries RGB bitmasks for 16-bit LUT construction (`0x00417610`) |
| `IDirectDrawSurface` | `SetPalette` (`+0x7C`) | `0x004044EC` (`0x038EC`) | `0x004044E0` – attaches palette to primary surface |
| `IDirectDrawSurface` | `Blt` (`+0x14`) | `0x00404369` (`0x03769`) | `0x00404330` – color-fill clear (`DDBLT_COLORFILL \| DDBLT_WAIT = 0x1000400`) |
| `IDirectDrawSurface` | `BltFast` (`+0x1C`) | `0x00404514` (`0x03914`), `0x0042A9AA` (`0x29DAA`) | `0x00404500` (offscreen -> back blit in 8-bit mode), `0x0042A830` (UI/TGV surface blit) |
| `IDirectDrawSurface` | `Lock` (`+0x64`) | `0x00404565` (`0x03965`) | `0x00404540` – centralized surface lock with `DDERR_SURFACELOST` restore loop |
| `IDirectDrawSurface` | `Unlock` (`+0x80`) | `0x004045CF` (`0x039CF`) | `0x004045C0` – centralized surface unlock |
| `IDirectDrawSurface` | `Flip` (`+0x2C`) | `0x0041BE3D` (`0x1B23D`) | `0x0041BE30` – page flip with `DDERR_SURFACELOST` recovery |
| `IDirectDrawSurface` | `Restore` (`+0x6C`) | `0x00404376` (`0x03776`), `0x00404572` (`0x03972`), `0x00404584` (`0x03984`), `0x0041BE5C` (`0x1B25C`) | Lost-surface recovery inside `Clear`, `Lock`, and `Flip` |
| `IDirectDrawSurface` | `GetBltStatus` (`+0x34`) | `0x004043A4` (`0x037A4`), `0x00419855` (`0x18C55`) | Busy-wait for async blit completion |
| `IDirectDrawSurface` | `GetFlipStatus` (`+0x48`) | `0x00408EDE` (`0x082DE`), `0x00408EFC` (`0x082FC`), `0x004166BE` (`0x15ABE`), `0x004166DC` (`0x15ADC`) | Busy-wait for flip completion |

### 3.3 Clean SDL2 / OpenGL Shim Boundary

Because **all** rendering in `HULKW95.EXE` is CPU software rasterization into 8-bit indexed surfaces (with optional 2x software 8->16-bit palette conversion at `0x00404610`), the cleanest replacement boundary sits at the engine's own internal video HAL (`0x00403EE0..0x00404740`, `0x0041BD70..0x0041BE80`, `0x00429090..0x004291D0`, `0x00432850`):

```c
/* Clean Video HAL replacing DDRAW.DLL */
bool     sh_video_init(int width, int height, int bpp, bool fullscreen);
void     sh_video_shutdown(void);
SHSurf*  sh_surf_create(int width, int height, int bpp);
void     sh_surf_clear(SHSurf* s, uint32_t color_index);
void*    sh_surf_lock(SHSurf* s, int* out_pitch);
void     sh_surf_unlock(SHSurf* s);
void     sh_surf_blit(SHSurf* dst, const SHSurf* src, int dx, int dy, const SHRect* src_rect);
void     sh_palette_set(const uint8_t rgba256[256][4]); /* Always resolves palette on GPU/upload -> zero Win7/11 rainbow-color bugs */
void     sh_video_present(void);                         /* Uploads indexed 8-bit or RGB565 texture to OpenGL/SDL2 quad with aspect-correct scaling */
void     sh_video_wait_vsync(void);
```

---

## 4. Isolated `DPLAY.DLL` Call Sites & ENet / Winsock2 Shim Boundary (`HULKW95.EXE`)

### 4.1 Entry Points, GUID & Global State

- **DLL Entry Thunks:**
  - `Ordinal#2` (`DirectPlayEnumerate`): IAT `0x004A730C` -> thunk `0x004470B2` (`raw 0x464B2`) -> **single call site** `0x0043111A` (`raw 0x3051A`) with callback `0x00431140`.
  - `Ordinal#1` (`DirectPlayCreate`): IAT `0x004A7308` -> thunk `0x004470B8` (`raw 0x464B8`) -> **single call site** `0x0043117D` (`raw 0x3057D`).
- **Application GUID (`VA 0x0047A070`, `raw 0x77870`):**
  `{92A53500-D245-11CE-891B-0000E8CCECA9}`
- **Global COM Pointer & State:**
  - `0x0047A080`: `IDirectPlay* g_lpDP`
  - `0x0047A084`: active session/player state flag
  - `0x00484260`: `DPCAPS` struct (`dwSize = 0x1C`)
  - `0x004847A0`: last `HRESULT` error code (`0x004320A0` logs/maps DP errors)
  - `0x004847B0`: enumerated provider array (count at `0x00483CA0`)

### 4.2 Complete DirectPlay 1.0 COM Vtable Call-Site Table

**All** DirectPlay calls reside in a single contiguous networking translation unit (`0x00430980..0x004325B0`) using only **10 `IDirectPlay` methods**:

| Method (Vtable Offset) | Call Count | Call Site VAs (Raw Offsets) | Owning Functions |
| :--- | :---: | :--- | :--- |
| `GetCaps` (`+0x3C`) | 1 | `0x004311C6` (`0x305C6`) | `0x00431170` (post-`DirectPlayCreate`) |
| `Open` (`+0x50`) | 2 | `0x004312A8` (`0x306A8`), `0x004319C5` (`0x30DC5`) | `0x004311E0` (host/create session), `0x00431960` (join session) |
| `Close` (`+0x10`) | 1 | `0x00432568` (`0x31968`) | `0x00432560` (called from `0x00432490` teardown) |
| `CreatePlayer` (`+0x14`) | 1 | `0x0043204A` (`0x3144A`) | `0x00432020` |
| `DestroyPlayer` (`+0x20`) | 1 | `0x0043252E` (`0x3192E`) | `0x00432510` |
| `EnableNewPlayers` (`+0x28`) | 4 | `0x004312C7` (`0x306C7`), `0x00431A05` (`0x30E05`), `0x00431AB4` (`0x30EB4`), `0x00431B44` (`0x30F44`) | Session lock/unlock around lobby start |
| `EnumSessions` (`+0x38`) | 1 | `0x00431358` (`0x30758`) | `0x004312F0` (LAN session browser) |
| `EnumPlayers` (`+0x34`) | 1 | `0x00431446` (`0x30846`) | `0x00431420` (roster sync) |
| `Receive` (`+0x54`) | 6 | `0x004309C1` (`0x2FDC1`), `0x00430E76` (`0x30276`), `0x00431568` (`0x30968`), `0x004317B1` (`0x30BB1`), `0x00431D30` (`0x31130`), `0x00432432` (`0x31832`) | Per-frame game sync (`0x00430980`, `0x00430DC0`), lobby handshake (`0x00431490`, `0x00431760`, `0x00431B30`), drain (`0x00432350`) |
| `Send` (`+0x5C`) | 14 | `0x00430A8B`, `0x00430B33`, `0x00430B85`, `0x00430C5B`, `0x00430D8D`, `0x00430E09`, `0x00430F7F`, `0x00431729`, `0x004318FA`, `0x00431DCB`, `0x00431E0B`, `0x00431E69`, `0x00431EAE`, `0x00431FF5` | Frame-step broadcast (`0x00430980..0x00430F80`), lobby sync (`0x00431490..0x00431FF5`) |

### 4.3 Clean ENet / Winsock2 Shim Boundary

Because **100%** of DirectPlay usage is isolated inside `0x00430980..0x004325B0`, Goal 2 can cleanly replace the entire module (or implement a drop-in `sh_net_*` backend) with two channels:
1. **LAN Discovery + Direct-IP Transport (ENet / UDP):** Replaces `DirectPlayEnumerate` / `EnumSessions` with UDP broadcast LAN discovery plus direct `host:port` connection.
2. **Tick-Decoupled Sync Layer:** Replaces the per-frame blocking `Send`/`Receive` calls in `0x00430980` and `0x00430DC0` with a fixed simulation tick queue (e.g. 20–30 Hz deterministic input/command ring buffer), decoupling local render FPS from peer RTT while preserving vanilla message semantics (plus optional lobby feature flags for non-host Tactical Display and shared/voted Freeze Time).
