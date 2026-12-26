#pragma once

#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif

#define VERSION_STRING "RC3.9.3"

enum {
  STATE_INVALID,
  STATE_DISCONNECTED,
  STATE_CONNECTING,
  STATE_CONNECTED,
  STATE_PAIRING,
  STATE_START_STREAM,
  STATE_STOP_STREAM,
  STATE_STREAMING,
  STATE_START_STEAM,
  STATE_STEAM,
  STATE_RESOLVING,
};

#include <Limelight.h>
#include <stdint.h>
#include <stdbool.h>
#include "font.h"
#include "video_color.h"

#include <gx2/texture.h>

extern _Atomic int state;
extern int is_error;
extern char message_buffer[1024];

// Only change these while disconnected. Worker threads read a session snapshot.
typedef struct {
  unsigned input_poll_ms;
  unsigned audio_samples;
  unsigned audio_queue_ms;
  bool gamepad_only;
  bool latest_frame;
  bool viewonly;
  bool rumble;
  video_color_config_t color;
} wiiu_media_config_t;

extern wiiu_media_config_t media_config;
extern int wiiu_audio_ax, wiiu_display_age_ms;
void wiiu_media_options(unsigned input_poll_ms, unsigned audio_samples,
                        unsigned audio_queue_ms, bool gamepad_only, bool latest_frame,
                        bool viewonly, bool rumble);

void wiiu_stream_init(uint32_t width, uint32_t height);
void wiiu_stream_draw(void);
void wiiu_stream_fini(void);
void wiiu_setup_renderstate(void);

#define NUM_BUFFERS 3

typedef struct {
  GX2Texture yTex;
  GX2Texture uvTex;
  float color_uniforms[8];  // Snapshot of the completed picture's conversion.
  uint32_t frame_number;
  unsigned steam_space, steam_generation;
  uint64_t queued_us; // Publication time after decode, protected by queueMutex.
  bool in_use;  // Protected by the frame queue mutex.
} yuv_texture_t;

void wiiu_reset_frames(void);
yuv_texture_t* wiiu_acquire_texture(yuv_texture_t* pool);
void wiiu_release_texture(yuv_texture_t* tex);
void wiiu_queue_frame(yuv_texture_t* tex);

extern AUDIO_RENDERER_CALLBACKS audio_callbacks_wiiu;
extern DECODER_RENDERER_CALLBACKS decoder_callbacks_wiiu;

// input
void wiiu_input_init(void);
bool wiiu_boot_recovery(void);
// Configure only while the input thread is stopped.
bool wiiu_start_dsu(const char *host, bool motion);
void wiiu_stop_dsu(void);
void wiiu_reset_rumble(void);
void wiiu_rumble(unsigned short controllerNumber, unsigned short lowFreqMotor,
                 unsigned short highFreqMotor);
void wiiu_input_update(void); // this is only relevant while streaming
uint32_t wiiu_input_num_controllers(void);
uint32_t wiiu_input_buttons_triggered(void); // only really used for the menu
void start_input_thread(void);
void stop_input_thread(void);

// proc
void wiiu_proc_init(void);
int wiiu_proc_uses_hbl_return(void);
void wiiu_proc_shutdown(void);
void wiiu_proc_register_home_callback(void);
int wiiu_proc_running(void);
void wiiu_proc_stop_running(void);
void wiiu_proc_set_home_enabled(int enabled);

// net
enum wiiu_link { LINK_OK, LINK_NO_IP, LINK_NO_SOCKET, LINK_LOCAL_ONLY };
enum wiiu_link wiiu_link_check(void);
void wiiu_net_init(void);
void wiiu_net_shutdown(void);
