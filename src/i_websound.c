/**
 * i_websound.c - Web Audio API sound implementation for DOOM
 * 
 * Implements the DG_sound_module and DG_music_module interfaces using
 * Web Audio API through JavaScript callbacks.
 * 
 * Sound effects are converted from DOOM's raw format and played via
 * AudioBuffer in the browser. Music uses a simple stub for now.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <emscripten.h>

#include "config.h"
#include "doomtype.h"
#include "deh_str.h"
#include "i_sound.h"
#include "i_system.h"
#include "i_swap.h"
#include "m_argv.h"
#include "m_misc.h"
#include "w_wad.h"
#include "z_zone.h"

#include "web_platform.h"

// Number of sound channels
#define NUM_CHANNELS 8

// Sound cache entry
typedef struct {
    sfxinfo_t *sfxinfo;
    byte *data;
    int length;
    int samplerate;
} cached_sound_t;

// Active channel tracking
static boolean sound_initialized = false;
static sfxinfo_t *channels_playing[NUM_CHANNELS];
static boolean use_sfx_prefix;

// Dummy variables required by i_sound.c when FEATURE_SOUND is defined
// These are normally used for SDL_mixer's libsamplerate support
int use_libsamplerate = 0;
float libsamplerate_scale = 1.0f;

// ---------------------------------------------------------------------------
// JavaScript Interface Functions (implemented in app.js)
// ---------------------------------------------------------------------------

// Initialize Web Audio
EM_JS(int, js_audio_init, (int samplerate), {
    return Module.audioInit ? Module.audioInit(samplerate) : 0;
});

// Shutdown Web Audio
EM_JS(void, js_audio_shutdown, (), {
    if (Module.audioShutdown) Module.audioShutdown();
});

// Play a sound effect
// data: pointer to PCM data (16-bit signed, mono)
// length: number of samples
// samplerate: sample rate of the sound
// channel: channel to play on
// vol: volume (0-127)
// sep: stereo separation (0-255, 127=center)
EM_JS(int, js_audio_play_sound, (const void* data, int length, int samplerate, int channel, int vol, int sep), {
    if (Module.audioPlaySound) {
        return Module.audioPlaySound(data, length, samplerate, channel, vol, sep);
    }
    return -1;
});

// Stop a sound on a channel
EM_JS(void, js_audio_stop_sound, (int channel), {
    if (Module.audioStopSound) Module.audioStopSound(channel);
});

// Check if a sound is playing on a channel
EM_JS(int, js_audio_is_playing, (int channel), {
    if (Module.audioIsPlaying) {
        return Module.audioIsPlaying(channel) ? 1 : 0;
    }
    return 0;
});

// Update sound parameters
EM_JS(void, js_audio_update_params, (int channel, int vol, int sep), {
    if (Module.audioUpdateParams) Module.audioUpdateParams(channel, vol, sep);
});

// Music functions
EM_JS(int, js_music_init, (), {
    return Module.musicInit ? Module.musicInit() : 0;
});

EM_JS(void, js_music_shutdown, (), {
    if (Module.musicShutdown) Module.musicShutdown();
});

EM_JS(void, js_music_set_volume, (int volume), {
    if (Module.musicSetVolume) Module.musicSetVolume(volume);
});

EM_JS(void, js_music_play, (const void* data, int length, int looping), {
    if (Module.musicPlay) Module.musicPlay(data, length, looping);
});

EM_JS(void, js_music_stop, (), {
    if (Module.musicStop) Module.musicStop();
});

EM_JS(void, js_music_pause, (), {
    if (Module.musicPause) Module.musicPause();
});

EM_JS(void, js_music_resume, (), {
    if (Module.musicResume) Module.musicResume();
});

EM_JS(int, js_music_is_playing, (), {
    if (Module.musicIsPlaying) {
        return Module.musicIsPlaying() ? 1 : 0;
    }
    return 0;
});

// ---------------------------------------------------------------------------
// Sound Cache Management
// ---------------------------------------------------------------------------

static void GetSfxLumpName(sfxinfo_t *sfx, char *buf, size_t buf_len)
{
    // Linked sfx lumps? Get the lump number for the sound linked to.
    if (sfx->link != NULL)
    {
        sfx = sfx->link;
    }

    // Doom adds a DS* prefix to sound lumps
    if (use_sfx_prefix)
    {
        M_snprintf(buf, buf_len, "ds%s", DEH_String(sfx->name));
    }
    else
    {
        M_StringCopy(buf, DEH_String(sfx->name), buf_len);
    }
}

// Convert DOOM sound lump to PCM data
// DOOM sound format: 
//   0-1: format (0x03 0x00)
//   2-3: sample rate (16-bit)
//   4-7: length (32-bit)
//   8+:  8-bit unsigned PCM data
static boolean CacheSfx(sfxinfo_t *sfxinfo)
{
    int lumpnum;
    unsigned int lumplen;
    int samplerate;
    unsigned int length;
    byte *data;
    byte *rawdata;
    int16_t *pcmdata;
    unsigned int i;

    lumpnum = sfxinfo->lumpnum;
    rawdata = W_CacheLumpNum(lumpnum, PU_STATIC);
    lumplen = W_LumpLength(lumpnum);

    // Check the header
    if (lumplen < 8 || rawdata[0] != 0x03 || rawdata[1] != 0x00)
    {
        // Invalid sound
        W_ReleaseLumpNum(lumpnum);
        return false;
    }

    // Read header
    samplerate = (rawdata[3] << 8) | rawdata[2];
    length = (rawdata[7] << 24) | (rawdata[6] << 16) | (rawdata[5] << 8) | rawdata[4];

    if (length > lumplen - 8 || length <= 48)
    {
        W_ReleaseLumpNum(lumpnum);
        return false;
    }

    // Skip header and padding (like DMX)
    data = rawdata + 16;
    length -= 32;

    // Convert 8-bit unsigned to 16-bit signed
    pcmdata = (int16_t *)Z_Malloc(length * sizeof(int16_t), PU_STATIC, NULL);
    
    for (i = 0; i < length; i++)
    {
        // Convert unsigned 8-bit to signed 16-bit
        pcmdata[i] = ((int)data[i] - 128) << 8;
    }

    // Store converted data
    cached_sound_t *cached = (cached_sound_t *)Z_Malloc(sizeof(cached_sound_t), PU_STATIC, NULL);
    cached->sfxinfo = sfxinfo;
    cached->data = (byte *)pcmdata;
    cached->length = length;
    cached->samplerate = samplerate;
    
    sfxinfo->driver_data = cached;

    W_ReleaseLumpNum(lumpnum);
    
    return true;
}

// ---------------------------------------------------------------------------
// Sound Module Interface
// ---------------------------------------------------------------------------

static boolean I_Web_InitSound(boolean _use_sfx_prefix)
{
    int i;
    
    use_sfx_prefix = _use_sfx_prefix;
    
    // Initialize channels
    for (i = 0; i < NUM_CHANNELS; i++)
    {
        channels_playing[i] = NULL;
    }
    
    // Initialize JavaScript audio
    if (!js_audio_init(AUDIO_SAMPLE_RATE))
    {
        printf("[DOOM Web Sound] Warning: Web Audio initialization returned false\n");
    }
    
    printf("[DOOM Web Sound] Sound system initialized\n");
    sound_initialized = true;
    
    return true;
}

static void I_Web_ShutdownSound(void)
{
    if (!sound_initialized)
    {
        return;
    }
    
    js_audio_shutdown();
    sound_initialized = false;
    printf("[DOOM Web Sound] Sound system shutdown\n");
}

static int I_Web_GetSfxLumpNum(sfxinfo_t *sfx)
{
    char namebuf[9];
    
    GetSfxLumpName(sfx, namebuf, sizeof(namebuf));
    
    return W_GetNumForName(namebuf);
}

static void I_Web_UpdateSound(void)
{
    int i;
    
    if (!sound_initialized)
    {
        return;
    }
    
    // Check which channels have finished playing
    for (i = 0; i < NUM_CHANNELS; i++)
    {
        if (channels_playing[i] != NULL && !js_audio_is_playing(i))
        {
            channels_playing[i] = NULL;
        }
    }
}

static void I_Web_UpdateSoundParams(int channel, int vol, int sep)
{
    if (!sound_initialized || channel < 0 || channel >= NUM_CHANNELS)
    {
        return;
    }
    
    js_audio_update_params(channel, vol, sep);
}

static int I_Web_StartSound(sfxinfo_t *sfxinfo, int channel, int vol, int sep)
{
    cached_sound_t *cached;
    
    if (!sound_initialized || channel < 0 || channel >= NUM_CHANNELS)
    {
        return -1;
    }
    
    // Load sound if not cached
    if (sfxinfo->driver_data == NULL)
    {
        if (!CacheSfx(sfxinfo))
        {
            return -1;
        }
    }
    
    cached = (cached_sound_t *)sfxinfo->driver_data;
    
    // Play through JavaScript
    if (js_audio_play_sound(cached->data, cached->length, cached->samplerate, channel, vol, sep) >= 0)
    {
        channels_playing[channel] = sfxinfo;
        return channel;
    }
    
    return -1;
}

static void I_Web_StopSound(int channel)
{
    if (!sound_initialized || channel < 0 || channel >= NUM_CHANNELS)
    {
        return;
    }
    
    js_audio_stop_sound(channel);
    channels_playing[channel] = NULL;
}

static boolean I_Web_SoundIsPlaying(int channel)
{
    if (!sound_initialized || channel < 0 || channel >= NUM_CHANNELS)
    {
        return false;
    }
    
    return js_audio_is_playing(channel);
}

static void I_Web_PrecacheSounds(sfxinfo_t *sounds, int num_sounds)
{
    // No-op for web - load on demand
}

// Sound module definition
static snddevice_t sound_web_devices[] = 
{
    SNDDEVICE_SB,
    SNDDEVICE_PAS,
    SNDDEVICE_GUS,
    SNDDEVICE_WAVEBLASTER,
    SNDDEVICE_SOUNDCANVAS,
    SNDDEVICE_AWE32,
};

sound_module_t DG_sound_module = 
{
    sound_web_devices,
    sizeof(sound_web_devices) / sizeof(*sound_web_devices),
    I_Web_InitSound,
    I_Web_ShutdownSound,
    I_Web_GetSfxLumpNum,
    I_Web_UpdateSound,
    I_Web_UpdateSoundParams,
    I_Web_StartSound,
    I_Web_StopSound,
    I_Web_SoundIsPlaying,
    I_Web_PrecacheSounds,
};

// ---------------------------------------------------------------------------
// Music Module Interface
// ---------------------------------------------------------------------------

static boolean music_initialized = false;
static int current_music_volume = 127;
static void *current_music_handle = NULL;

static boolean I_Web_InitMusic(void)
{
    if (!js_music_init())
    {
        printf("[DOOM Web Music] Warning: Music initialization returned false\n");
    }
    
    printf("[DOOM Web Music] Music system initialized\n");
    music_initialized = true;
    
    return true;
}

static void I_Web_ShutdownMusic(void)
{
    if (!music_initialized)
    {
        return;
    }
    
    js_music_shutdown();
    music_initialized = false;
    printf("[DOOM Web Music] Music system shutdown\n");
}

static void I_Web_SetMusicVolume(int volume)
{
    current_music_volume = volume;
    js_music_set_volume(volume);
}

static void I_Web_PauseMusic(void)
{
    if (!music_initialized)
    {
        return;
    }
    
    js_music_pause();
}

static void I_Web_ResumeMusic(void)
{
    if (!music_initialized)
    {
        return;
    }
    
    js_music_resume();
}

// Music registration - store music data for later playback
static void *I_Web_RegisterSong(void *data, int len)
{
    if (!music_initialized)
    {
        return NULL;
    }
    
    // Allocate and copy the music data
    byte *music_data = (byte *)Z_Malloc(len, PU_STATIC, NULL);
    memcpy(music_data, data, len);
    
    // Store length in a structure
    typedef struct {
        byte *data;
        int length;
    } music_handle_t;
    
    music_handle_t *handle = (music_handle_t *)Z_Malloc(sizeof(music_handle_t), PU_STATIC, NULL);
    handle->data = music_data;
    handle->length = len;
    
    return handle;
}

static void I_Web_UnRegisterSong(void *handle)
{
    if (handle == NULL)
    {
        return;
    }
    
    typedef struct {
        byte *data;
        int length;
    } music_handle_t;
    
    music_handle_t *music = (music_handle_t *)handle;
    
    if (music->data != NULL)
    {
        Z_Free(music->data);
    }
    Z_Free(music);
}

static void I_Web_PlaySong(void *handle, boolean looping)
{
    if (!music_initialized || handle == NULL)
    {
        return;
    }
    
    typedef struct {
        byte *data;
        int length;
    } music_handle_t;
    
    music_handle_t *music = (music_handle_t *)handle;
    current_music_handle = handle;
    
    js_music_play(music->data, music->length, looping ? 1 : 0);
}

static void I_Web_StopSong(void)
{
    if (!music_initialized)
    {
        return;
    }
    
    js_music_stop();
    current_music_handle = NULL;
}

static boolean I_Web_MusicIsPlaying(void)
{
    if (!music_initialized)
    {
        return false;
    }
    
    return js_music_is_playing();
}

static void I_Web_PollMusic(void)
{
    // No-op for now - JavaScript handles music looping
}

// Music module definition
static snddevice_t music_web_devices[] =
{
    SNDDEVICE_PAS,
    SNDDEVICE_GUS,
    SNDDEVICE_WAVEBLASTER,
    SNDDEVICE_SOUNDCANVAS,
    SNDDEVICE_GENMIDI,
    SNDDEVICE_AWE32,
};

music_module_t DG_music_module =
{
    music_web_devices,
    sizeof(music_web_devices) / sizeof(*music_web_devices),
    I_Web_InitMusic,
    I_Web_ShutdownMusic,
    I_Web_SetMusicVolume,
    I_Web_PauseMusic,
    I_Web_ResumeMusic,
    I_Web_RegisterSong,
    I_Web_UnRegisterSong,
    I_Web_PlaySong,
    I_Web_StopSong,
    I_Web_MusicIsPlaying,
    I_Web_PollMusic,
};
