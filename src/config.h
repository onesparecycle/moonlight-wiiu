#pragma once
/*
 * This file is part of Moonlight Embedded.
 *
 * Copyright (C) 2015-2017 Iwan Timmer
 *
 * Moonlight is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 3 of the License, or
 * (at your option) any later version.
 *
 * Moonlight is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with Moonlight; if not, see <http://www.gnu.org/licenses/>.
 */

#include <Limelight.h>

#include <stdbool.h>
#include <stdint.h>

#define MAX_INPUTS 6
#define MAX_HOSTS 8
#define MAX_PRESETS 8
#define PROFILE_ID_LENGTH 32
#define PROFILE_NAME_LENGTH 64
#define PROFILE_OPTION_COUNT 37

enum codecs { CODEC_UNSPECIFIED, CODEC_H264, CODEC_HEVC, CODEC_AV1 };

typedef enum mouse_modes {
  MOUSE_MODE_RELATIVE,
  MOUSE_MODE_ABSOLUTE,
  MOUSE_MODE_TOUCHSCREEN
} mouse_modes;

enum host_protocol { HOST_SUNSHINE, HOST_STEAM };

// Inline storage keeps the configuration safe to copy into the menu draft.
struct profile_options {
  uint64_t mask;
  int values[PROFILE_OPTION_COUNT];
};

struct host_profile {
  char id[PROFILE_ID_LENGTH];
  char name[PROFILE_NAME_LENGTH];
  char preset[PROFILE_ID_LENGTH];
  char app[256];
  enum host_protocol protocol;
  struct profile_options options;
};

struct config_profiles {
  bool sectioned;
  char app[256];
  char preset[PROFILE_ID_LENGTH];
  struct profile_options general;
  struct host_profile hosts[MAX_HOSTS];
  struct {
    char id[PROFILE_ID_LENGTH];
    struct profile_options options;
  } presets[MAX_PRESETS];
};

typedef struct _CONFIGURATION {
  STREAM_CONFIGURATION stream;
  int debug_level;
  int overlay, logs, input_poll_ms, audio_samples, audio_queue_ms;
  int audio_ax, display_age_ms;
  int video_levels, video_matrix, chroma_filter; // Wii U display only, separate from the stream request.
  int gamepad_only, latest_frame, rumble, video_buffer_kib, backlog_ms, adaptive_poll;
  int host_count, host_index, warnings, auto_discover;
  char hosts[MAX_HOSTS][256];
  struct config_profiles profiles;
  char* app;
  char* action;
  char* address;
  char* mapping;
  char* platform;
  char* audio_device;
  char* config_file;
  char key_dir[4096];
  bool sops;
  int home_check_tv, home_feedback;
  bool localaudio;
  bool fullscreen;
  int rotate;
  bool unsupported;
  bool quitappafter;
  bool recovery; // Changes stay in memory until explicitly confirmed.
  bool viewonly;
  bool dsu, dsu_motion;
  bool mouse_emulation;
  char* inputs[MAX_INPUTS];
  int inputsCount;
  enum codecs codec;
  bool hdr;
  int pin;
  unsigned short port;
} CONFIGURATION, *PCONFIGURATION;

extern bool inputAdded;
extern int pointer_slop;

bool config_file_parse(char* filename, PCONFIGURATION config);
void config_parse(int argc, char* argv[], PCONFIGURATION config);

bool config_valid_host(const char *address);
bool config_add_sunshine(PCONFIGURATION config, const char *address);
bool config_select_host(PCONFIGURATION config, int index);
enum host_protocol config_host_protocol(const CONFIGURATION *config);
const char *config_host_name(const CONFIGURATION *config);
bool config_save_ui(PCONFIGURATION config);
enum restore_source { RESTORE_CURRENT, RESTORE_GOOD, RESTORE_BACKUP };
void config_safe_start(PCONFIGURATION config);
bool config_recall(PCONFIGURATION config, enum restore_source source);
bool config_commit_recovery(PCONFIGURATION config);
bool config_mark_good(PCONFIGURATION config);
bool config_set_protocol(PCONFIGURATION config, enum host_protocol protocol);
