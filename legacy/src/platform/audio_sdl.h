#ifndef SH_AUDIO_SDL_H
#define SH_AUDIO_SDL_H

#include "config_ini.h"
#include "formats/sh_audio_formats.h"

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum ShAudioBus {
    SH_BUS_MUSIC = 0,
    SH_BUS_VOICE = 1,
    SH_BUS_SFX   = 2
} ShAudioBus;

int  sh_audio_init(const ShConfig *cfg);
void sh_audio_shutdown(void);
void sh_audio_set_volumes(int master, int music, int sfx, int voice);

/* Play a parsed PCM WAV on a bus (copies PCM into mixer-owned buffer so caller may free).
 * pan: -1.0f (left) .. 0.0f (center) .. +1.0f (right). Returns channel index or <0 on error. */
int  sh_audio_play_wav(ShAudioBus bus, const ShWavInfo *wav, float volume, float pan, int loop);
void sh_audio_stop_bus(ShAudioBus bus);
int  sh_audio_is_bus_playing(ShAudioBus bus);

#ifdef __cplusplus
}
#endif

#endif /* SH_AUDIO_SDL_H */
