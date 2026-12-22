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

#define MAX_INPUTS 6

enum codecs { CODEC_UNSPECIFIED, CODEC_H264, CODEC_HEVC, CODEC_AV1 };

typedef enum mouse_modes {
  MOUSE_MODE_RELATIVE,
  MOUSE_MODE_ABSOLUTE,
  MOUSE_MODE_TOUCHSCREEN
} mouse_modes;

typedef struct _CONFIGURATION {
  STREAM_CONFIGURATION stream;
  int debug_level;
  int overlay, logs, input_poll_ms, audio_samples, audio_queue_ms;
  int gamepad_only, latest_frame, rumble, video_buffer_kib, backlog_ms, adaptive_poll;
  int host_count, host_index, warnings;
  char hosts[8][256];
  char* app;
  char* action;
  char* address;
  char* mapping;
  char* platform;
  char* audio_device;
  char* config_file;
  char key_dir[4096];
  bool sops;
  bool localaudio;
  bool fullscreen;
  int rotate;
  bool unsupported;
  bool quitappafter;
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

bool config_select_host(PCONFIGURATION config, int index);
bool config_save_ui(PCONFIGURATION config);
