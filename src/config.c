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

#include "config.h"

#include <ctype.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>

#ifndef MOONLIGHT_WIIU_PATH
#define MOONLIGHT_WIIU_PATH "/vol/external01/wiiu/apps/moonlight"
#endif
#define CONF MOONLIGHT_WIIU_PATH "/moonlight-ng.conf"

extern int disable_gamepad, swap_buttons, autostream;
extern mouse_modes mouse_mode;
bool inputAdded = false;
int pointer_slop;

static char *trim(char *s) {
  while (isspace((unsigned char)*s)) s++;
  char *end = s + strlen(s);
  while (end > s && isspace((unsigned char)end[-1])) *--end = 0;
  return s;
}

static bool replace(char **dest, const char *s) {
  char *copy = strdup(s);
  if (!copy) return false;
  free(*dest);
  *dest = copy;
  return true;
}

bool config_select_host(PCONFIGURATION c, int index) {
  if (index < 0 || index >= c->host_count || !replace(&c->address, c->hosts[index])) return false;
  c->host_index = index;
  return true;
}

static bool host_ok(const char *s) {
  if (!s || !*s || strlen(s) > 253) return false;
  bool numeric = true;
  for (const char *p = s; *p; ++p) {
    if (!isalnum((unsigned char)*p) && *p != '-' && *p != '.' && *p != '_') return false;
    if (!isdigit((unsigned char)*p) && *p != '.') numeric = false;
  }
  if (!numeric) {
    // One trailing dot is valid for an absolute DNS name.
    while (*s) {
      size_t len = strcspn(s, ".");
      if (!len || len > 63 || *s == '-' || s[len-1] == '-') return false;
      s += len;
      if (*s == '.') ++s;
    }
    return true;
  }
  for (int i = 0; i < 4; ++i) {
    char *end;
    long n = strtol(s, &end, 10);
    if (end == s || end-s > 3 || (end-s > 1 && *s == '0') || n > 255 || *end != (i == 3 ? 0 : '.')) return false;
    if (i != 3) s = end+1;
  }
  return true;
}

static int flag(const char *v) {
  if (!strcasecmp(v,"true") || !strcasecmp(v,"yes") || !strcasecmp(v,"on") || !strcmp(v,"1")) return 1;
  if (!strcasecmp(v,"false") || !strcasecmp(v,"no") || !strcasecmp(v,"off") || !strcmp(v,"0")) return 0;
  return -1;
}

static bool apply(PCONFIGURATION c, const char *key, char *v) {
  size_t len = strlen(v);
  if (len >= 2 && v[0] == '"' && v[len-1] == '"') {
    v[len-1] = 0;
    ++v;
  }
  if (!*v || strpbrk(v, "\n\r")) return false;
  char *end;
  long n = strtol(v, &end, 10);
  int b = flag(v);
#define IS(name) (!strcasecmp(key, #name))
#define NUMBER(name, field, lo, hi, step) if (IS(name)) { \
    if (*end || n < (lo) || n > (hi) || n % (step)) return false; \
    c->field = (int)n; return true; }
#define FLAG(name, field) if (IS(name)) { if (b < 0) return false; field = b; return true; }
  NUMBER(width, stream.width, 320, 1920, 2)
  NUMBER(height, stream.height, 180, 1080, 2)
  NUMBER(fps, stream.fps, 1, 60, 1)
  if (IS(bitrate) && !strcmp(v,"-1")) { c->stream.bitrate = -1; return true; }
  NUMBER(bitrate, stream.bitrate, 250, 50000, 1)
  NUMBER(packetsize, stream.packetSize, 512, 1456, 16)
  if (IS(video_buffer_kib) && n && n < 128) return false;
  NUMBER(video_buffer_kib, video_buffer_kib, 0, 2816, 16)
  if (IS(backlog_ms) && n && n < 34) return false;
  NUMBER(backlog_ms, backlog_ms, 0, 250, 1)
  FLAG(adaptive_poll, c->adaptive_poll)
  NUMBER(default_host, host_index, 1, 8, 1)
  NUMBER(overlay, overlay, 0, 2, 1)
  NUMBER(logs, logs, 0, 2, 1)
  NUMBER(input_poll_ms, input_poll_ms, 2, 16, 1)
  if (IS(audio_samples) && (n < 256 || n > 4096 || (n & (n-1)))) return false;
  NUMBER(audio_samples, audio_samples, 256, 4096, 1)
  if (IS(audio_queue_ms) && n && n < 10) return false;
  NUMBER(audio_queue_ms, audio_queue_ms, 0, 500, 1)
  FLAG(latest_frame, c->latest_frame)
  FLAG(gamepad_only, c->gamepad_only)
  FLAG(rumble, c->rumble)
  FLAG(autostream, autostream)
  FLAG(swap_buttons, swap_buttons)
  FLAG(disable_gamepad, disable_gamepad)
  FLAG(localaudio, c->localaudio)
  FLAG(quitappafter, c->quitappafter)
  FLAG(viewonly, c->viewonly)
  FLAG(dsu, c->dsu)
  FLAG(dsu_motion, c->dsu_motion)

  if (IS(address)) {
    if (c->host_count >= 8 || !host_ok(v)) return false;
    strcpy(c->hosts[c->host_count++], v);
  } else if (IS(app)) {
    return strlen(v) <= 255 && replace(&c->app, v);
  } else if (IS(remote)) {
    if (!strcasecmp(v,"auto")) c->stream.streamingRemotely = STREAM_CFG_AUTO;
    else if (b >= 0) c->stream.streamingRemotely = b ? STREAM_CFG_REMOTE : STREAM_CFG_LOCAL;
    else return false;
  } else if (IS(color_range)) {
    if (!strcasecmp(v,"full")) c->stream.colorRange = COLOR_RANGE_FULL;
    else if (!strcasecmp(v,"limited")) c->stream.colorRange = COLOR_RANGE_LIMITED;
    else return false;
  } else if (IS(mouse_mode)) {
    if (!strcasecmp(v,"absolute")) mouse_mode = MOUSE_MODE_ABSOLUTE;
    else if (!strcasecmp(v,"relative")) mouse_mode = MOUSE_MODE_RELATIVE;
    else if (!strcasecmp(v,"touchscreen")) mouse_mode = MOUSE_MODE_TOUCHSCREEN;
    else return false;
  } else if (IS(absolute_positioning)) {
    if (b < 0) return false;
    mouse_mode = b ? MOUSE_MODE_ABSOLUTE : MOUSE_MODE_RELATIVE;
  } else if (IS(pointer_slop)) {
    if (*end || n < 0 || n > 24) return false;
    pointer_slop = (int)n;
  } else if (IS(surround)) {
    if (!strcmp(v,"5.1")) c->stream.audioConfiguration = AUDIO_CONFIGURATION_51_SURROUND;
    else if (!strcmp(v,"7.1")) c->stream.audioConfiguration = AUDIO_CONFIGURATION_71_SURROUND;
    else if (!strcmp(v,"2.0")) c->stream.audioConfiguration = AUDIO_CONFIGURATION_STEREO;
    else return false;
  } else return false;
  return true;
#undef IS
#undef NUMBER
#undef FLAG
}

bool config_file_parse(char *filename, PCONFIGURATION c) {
  FILE *fp = fopen(filename, "rb");
  if (!fp) return false;
  char line[1024];
  int lineno = 0;
  c->host_index = 1; // One-based during parsing only.
  c->host_count = 0;
  while (fgets(line, sizeof line, fp)) {
    ++lineno;
    if (!strchr(line,'\n') && !feof(fp)) {
      int ch;
      do { ch = fgetc(fp); } while (ch != EOF && ch != '\n');
    } else {
      char *key = trim(line);
      if (lineno == 1 && !strncmp(key, "\xef\xbb\xbf", 3)) key = trim(key+3);
      if (!*key || *key == '#' || *key == ';') continue;
      char *eq = strchr(key,'=');
      if (eq) {
        *eq = 0;
        if (apply(c,trim(key),trim(eq+1))) continue;
      }
    }
    fprintf(stderr,"Ignored invalid configuration line %d\n",lineno);
    ++c->warnings;
  }
  bool ok = !ferror(fp);
  fclose(fp);
  if (--c->host_index >= c->host_count) {
    if (c->host_index) ++c->warnings;
    c->host_index = 0;
  }
  return ok && (!c->host_count || config_select_host(c,c->host_index));
}

void config_parse(int argc, char **argv, PCONFIGURATION c) {
  (void)argc; (void)argv;
  memset(c,0,sizeof *c);
  LiInitializeStreamConfiguration(&c->stream);
  c->stream.width = 854;
  c->stream.height = 480;
  c->stream.fps = 60;
  c->stream.bitrate = 3500;
  c->stream.packetSize = 1392;
  c->stream.streamingRemotely = STREAM_CFG_AUTO;
  c->stream.audioConfiguration = AUDIO_CONFIGURATION_STEREO;
  c->stream.supportedVideoFormats = VIDEO_FORMAT_H264;
  c->stream.encryptionFlags = ENCFLG_NONE;
  c->app = strdup("Desktop");
  c->unsupported = true;
  c->fullscreen = true;
  c->codec = CODEC_H264;
  c->port = 47989;
  c->overlay = 2;
  c->logs = 2;
  c->input_poll_ms = 8;
  c->audio_samples = 1024;
  c->audio_queue_ms = 60;
  disable_gamepad = swap_buttons = autostream = 0;
  mouse_mode = MOUSE_MODE_RELATIVE;
  pointer_slop = 0;
  strcpy(c->key_dir, MOONLIGHT_WIIU_PATH "/keys");
  mkdir(MOONLIGHT_WIIU_PATH, 0755);
  if (!config_file_parse(CONF,c)) {
    if (config_file_parse(CONF ".bak",c)) ++c->warnings;
    else if (errno != ENOENT) ++c->warnings;
  }
  if (c->stream.bitrate == -1) {
    int area = c->stream.width*c->stream.height;
    int base = area <= 640*360 ? 1000 : area <= 854*480 ? 1500 :
               area <= 1366*768 ? 5000 : 10000;
    c->stream.bitrate = base*c->stream.fps/30;
    if (c->stream.bitrate < 250) c->stream.bitrate = 250;
  }
}

// Save a fully resolved snapshot. Keep the user's comment lines and retain the
// last complete file (including invalid/unknown lines) in moonlight.conf.bak.
bool config_save_ui(PCONFIGURATION c) {
  if (!c->app || !*c->app || strlen(c->app)>255 || strpbrk(c->app,"\r\n")) return false;
  if (c->address && *c->address) {
    if (!host_ok(c->address) || c->host_index < 0 || c->host_index >= 8) return false;
    if (!c->host_count) c->host_count = 1;
    strcpy(c->hosts[c->host_index], c->address);
  }
  FILE *prev = fopen(CONF,"rb");
  if (!prev && errno != ENOENT) return false;
  bool had_previous = prev != NULL;
  FILE *out = fopen(CONF ".tmp","wb");
  if (!out) { if (prev) fclose(prev); return false; }
  bool ok = true;
  if (prev) {
    char line[1024];
    bool continuation = false;
    while (fgets(line,sizeof line,prev)) {
      bool skip = continuation;
      continuation = !strchr(line,'\n');
      char *p = trim(line);
      if (!strncmp(p, "\xef\xbb\xbf", 3)) p = trim(p+3);
      if (!skip && (*p == '#' || *p == ';')) fprintf(out,"%s\n",p);
    }
    ok = !ferror(prev);
    fclose(prev);
  }
  for (int i = 0; i < c->host_count; ++i) fprintf(out,"address = %s\n", c->hosts[i]);
  fprintf(out,"default_host = %d\napp = \"%s\"\n",c->host_index+1,c->app);
#define NUM(k, x) fprintf(out, #k " = %d\n", (int)(x))
#define STR(k, x) fprintf(out, #k " = %s\n", (x))
#define BOOL(k, x) STR(k, (x) ? "true" : "false")
  NUM(width,c->stream.width);
  NUM(height,c->stream.height);
  NUM(fps,c->stream.fps);
  NUM(bitrate,c->stream.bitrate);
  NUM(packetsize,c->stream.packetSize);
  NUM(video_buffer_kib,c->video_buffer_kib);
  STR(remote,c->stream.streamingRemotely == STREAM_CFG_AUTO ? "auto" :
             c->stream.streamingRemotely == STREAM_CFG_REMOTE ? "yes" : "no");
  STR(color_range,c->stream.colorRange == COLOR_RANGE_FULL ? "full" : "limited");
  STR(surround,c->stream.audioConfiguration == AUDIO_CONFIGURATION_STEREO ? "2.0" :
               c->stream.audioConfiguration == AUDIO_CONFIGURATION_51_SURROUND ? "5.1" : "7.1");
  STR(mouse_mode,mouse_mode == MOUSE_MODE_ABSOLUTE ? "absolute" :
                 mouse_mode == MOUSE_MODE_TOUCHSCREEN ? "touchscreen" : "relative");
  NUM(pointer_slop,pointer_slop);
  NUM(overlay,c->overlay);
  NUM(logs,c->logs);
  NUM(input_poll_ms,c->input_poll_ms);
  NUM(audio_samples,c->audio_samples);
  NUM(audio_queue_ms,c->audio_queue_ms);
  BOOL(gamepad_only,c->gamepad_only);
  BOOL(rumble,c->rumble);
  NUM(backlog_ms,c->backlog_ms);
  BOOL(adaptive_poll,c->adaptive_poll);
  BOOL(latest_frame,c->latest_frame);
  BOOL(disable_gamepad,disable_gamepad);
  BOOL(swap_buttons,swap_buttons);
  BOOL(autostream,autostream);
  BOOL(quitappafter,c->quitappafter);
  BOOL(viewonly,c->viewonly);
  BOOL(dsu,c->dsu);
  BOOL(dsu_motion,c->dsu_motion);
  BOOL(localaudio,c->localaudio);
  if (fflush(out) || ferror(out)) ok = false;
  if (fclose(out)) ok = false;
  if (!ok) { remove(CONF ".tmp"); return false; }
  if (had_previous) {
    remove(CONF ".bak");
    if (rename(CONF,CONF ".bak")) { remove(CONF ".tmp"); return false; }
  }
  if (rename(CONF ".tmp",CONF)) {
    if (had_previous) rename(CONF ".bak",CONF);
    return false;
  }
  c->warnings = 0;
  return true;
}
