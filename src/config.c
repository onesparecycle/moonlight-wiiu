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
#include "wiiu/host_key.h"
#include "wiiu/video_color.h"
#include "storage.h"

#include <ctype.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#define CONF WARPU_CONFIG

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

bool config_valid_host(const char *s) {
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

enum option_type { NUMBER, ZERO_OR_RANGE, BITRATE, POWER_OF_TWO, BOOLEAN, REMOTE, COLOR, MOUSE, SURROUND, LEVELS, MATRIX };

#define OPTIONS(X) \
  X(width, c->stream.width, NUMBER, 854, 320, 1920, 2) \
  X(height, c->stream.height, NUMBER, 480, 180, 1080, 2) \
  X(fps, c->stream.fps, NUMBER, 60, 1, 60, 1) \
  X(bitrate, c->stream.bitrate, BITRATE, 3500, 250, 50000, 1) \
  X(packetsize, c->stream.packetSize, NUMBER, 1392, 512, 1456, 16) \
  X(video_buffer_kib, c->video_buffer_kib, ZERO_OR_RANGE, 0, 128, 2816, 16) \
  X(backlog_ms, c->backlog_ms, ZERO_OR_RANGE, 0, 34, 250, 1) \
  X(remote, c->stream.streamingRemotely, REMOTE, STREAM_CFG_AUTO, 0, 0, 1) \
  X(color_range, c->stream.colorRange, COLOR, COLOR_RANGE_LIMITED, 0, 0, 1) \
  X(surround, c->stream.audioConfiguration, SURROUND, AUDIO_CONFIGURATION_STEREO, 0, 0, 1) \
  X(mouse_mode, mouse_mode, MOUSE, MOUSE_MODE_RELATIVE, 0, 0, 1) \
  X(pointer_slop, pointer_slop, NUMBER, 0, 0, 24, 1) \
  X(overlay, c->overlay, NUMBER, 2, 0, 2, 1) \
  X(logs, c->logs, NUMBER, 2, 0, 2, 1) \
  X(input_poll_ms, c->input_poll_ms, NUMBER, 8, 2, 16, 1) \
  X(audio_samples, c->audio_samples, POWER_OF_TWO, 1024, 256, 4096, 1) \
  X(audio_queue_ms, c->audio_queue_ms, ZERO_OR_RANGE, 60, 10, 500, 1) \
  X(gamepad_only, c->gamepad_only, BOOLEAN, 0, 0, 0, 1) \
  X(rumble, c->rumble, BOOLEAN, 0, 0, 0, 1) \
  X(latest_frame, c->latest_frame, BOOLEAN, 0, 0, 0, 1) \
  X(adaptive_poll, c->adaptive_poll, BOOLEAN, 0, 0, 0, 1) \
  X(disable_gamepad, disable_gamepad, BOOLEAN, 0, 0, 0, 1) \
  X(swap_buttons, swap_buttons, BOOLEAN, 0, 0, 0, 1) \
  X(autostream, autostream, BOOLEAN, 0, 0, 0, 1) \
  X(quitappafter, c->quitappafter, BOOLEAN, 0, 0, 0, 1) \
  X(viewonly, c->viewonly, BOOLEAN, 0, 0, 0, 1) \
  X(dsu, c->dsu, BOOLEAN, 0, 0, 0, 1) \
  X(dsu_motion, c->dsu_motion, BOOLEAN, 0, 0, 0, 1) \
  X(localaudio, c->localaudio, BOOLEAN, 0, 0, 0, 1) \
  X(auto_discover, c->auto_discover, BOOLEAN, 1, 0, 0, 1) \
  X(audio_ax, c->audio_ax, BOOLEAN, 0, 0, 0, 1) \
  X(display_age_ms, c->display_age_ms, ZERO_OR_RANGE, 0, 1, 250, 1) \
  X(video_levels, c->video_levels, LEVELS, VIDEO_LEVELS_AUTO, 0, 0, 1) \
  X(video_matrix, c->video_matrix, MATRIX, VIDEO_MATRIX_AUTO, 0, 0, 1) \
  X(chroma_filter, c->chroma_filter, NUMBER, 2, 0, 2, 1) \
  X(home_check_tv, c->home_check_tv, BOOLEAN, 0, 0, 0, 1) \
  X(home_feedback, c->home_feedback, BOOLEAN, 0, 0, 0, 1)

#define OPTION_ENUM(key, field, type, initial, min, max, step) OPT_##key,
enum option_id { OPTIONS(OPTION_ENUM) OPTION_COUNT };
#undef OPTION_ENUM
_Static_assert(OPTION_COUNT == PROFILE_OPTION_COUNT && OPTION_COUNT <= 64, "profile options storage");

#define OPTION_DESC(key, field, type, initial, min, max, step) { #key, type, min, max, step },
static const struct {
  const char *name;
  enum option_type type;
  int min, max, step;
} options[] = { OPTIONS(OPTION_DESC) };
#undef OPTION_DESC

#define OPTION_DEFAULT(key, field, type, initial, min, max, step) initial,
static const int option_defaults[] = { OPTIONS(OPTION_DEFAULT) };
#undef OPTION_DEFAULT

static void read_options(const CONFIGURATION *c, int values[OPTION_COUNT]) {
#define OPTION_READ(key, field, type, initial, min, max, step) values[OPT_##key] = field;
  OPTIONS(OPTION_READ)
#undef OPTION_READ
}

static void write_options(PCONFIGURATION c, const int values[OPTION_COUNT]) {
#define OPTION_WRITE(key, field, type, initial, min, max, step) field = values[OPT_##key];
  OPTIONS(OPTION_WRITE)
#undef OPTION_WRITE
}
#undef OPTIONS

#define OPTION_BIT(id) (UINT64_C(1) << (id))

static void override_option(struct profile_options *overrides, enum option_id id, int value) {
  overrides->mask |= OPTION_BIT(id);
  overrides->values[id] = value;
}

static void overlay_options(int values[OPTION_COUNT], const struct profile_options *overrides) {
  for (int id = 0; id < OPTION_COUNT; ++id)
    if (overrides->mask & OPTION_BIT(id)) values[id] = overrides->values[id];
}

struct choice { const char *name; int value; };
static const struct choice mouse_choices[] = {
  { "relative", MOUSE_MODE_RELATIVE }, { "absolute", MOUSE_MODE_ABSOLUTE },
  { "touchscreen", MOUSE_MODE_TOUCHSCREEN }, { NULL, 0 }
};
static const struct choice color_choices[] = {
  { "limited", COLOR_RANGE_LIMITED }, { "full", COLOR_RANGE_FULL }, { NULL, 0 }
};
static const struct choice levels_choices[] = {
  { "auto", VIDEO_LEVELS_AUTO }, { "limited", VIDEO_LEVELS_LIMITED },
  { "full", VIDEO_LEVELS_FULL }, { "legacy", VIDEO_LEVELS_LEGACY }, { NULL, 0 }
};
static const struct choice matrix_choices[] = {
  { "auto", VIDEO_MATRIX_AUTO }, { "bt601", VIDEO_MATRIX_601 }, { "bt709", VIDEO_MATRIX_709 }, { NULL, 0 }
};
static const struct choice surround_choices[] = {
  { "2.0", AUDIO_CONFIGURATION_STEREO }, { "5.1", AUDIO_CONFIGURATION_51_SURROUND },
  { "7.1", AUDIO_CONFIGURATION_71_SURROUND }, { NULL, 0 }
};

static const struct choice *choices(enum option_type type) {
  switch (type) {
    case MOUSE: return mouse_choices;
    case COLOR: return color_choices;
    case LEVELS: return levels_choices;
    case MATRIX: return matrix_choices;
    case SURROUND: return surround_choices;
    default: return NULL;
  }
}

static bool option_parse(struct profile_options *overrides, const char *key, const char *value,
                         bool preset) {
  if (!strcasecmp(key, "absolute_positioning")) {
    int b = flag(value);
    if (b < 0) return false;
    override_option(overrides, OPT_mouse_mode, b ? MOUSE_MODE_ABSOLUTE : MOUSE_MODE_RELATIVE);
    return true;
  }
  enum option_id id = 0;
  while (id < OPTION_COUNT && strcasecmp(key, options[id].name)) ++id;
  if (id == OPTION_COUNT || (preset && id == OPT_autostream)) return false;
  enum option_type type = options[id].type;
  const struct choice *choice = choices(type);
  int n;
  if (choice) {
    while (choice->name && strcasecmp(value, choice->name)) ++choice;
    if (!choice->name) return false;
    n = choice->value;
  } else if (type == REMOTE && !strcasecmp(value, "auto")) {
    n = STREAM_CFG_AUTO;
  } else if (type == BOOLEAN || type == REMOTE) {
    n = flag(value);
    if (n < 0) return false;
    if (type == REMOTE) n = n ? STREAM_CFG_REMOTE : STREAM_CFG_LOCAL;
  } else {
    char *end;
    long number = strtol(value, &end, 10);
    if (end == value || *end) return false;
    if (!(type == BITRATE && number == -1) && !(type == ZERO_OR_RANGE && number == 0)) {
      if (number < options[id].min || number > options[id].max || number % options[id].step)
        return false;
      if (type == POWER_OF_TWO && (number & (number - 1))) return false;
    }
    n = (int)number;
  }
  override_option(overrides, id, n);
  return true;
}

#define DISPLAY_OPTIONS (OPTION_BIT(OPT_width) | OPTION_BIT(OPT_height) | OPTION_BIT(OPT_fps) | \
                         OPTION_BIT(OPT_bitrate) | OPTION_BIT(OPT_gamepad_only) | OPTION_BIT(OPT_latest_frame))
#define TIMING_OPTIONS (OPTION_BIT(OPT_input_poll_ms) | OPTION_BIT(OPT_audio_samples) | OPTION_BIT(OPT_audio_queue_ms))
static const struct {
  const char *id;
  struct profile_options options;
} builtin_presets[] = {
  { "balanced", { DISPLAY_OPTIONS | TIMING_OPTIONS, {
    [OPT_width] = 854, [OPT_height] = 480, [OPT_fps] = 60, [OPT_bitrate] = 3500,
    [OPT_input_poll_ms] = 8, [OPT_audio_samples] = 1024, [OPT_audio_queue_ms] = 60
  } } },
  { "gamepad-fast", { DISPLAY_OPTIONS | TIMING_OPTIONS, {
    [OPT_width] = 854, [OPT_height] = 480, [OPT_fps] = 60, [OPT_bitrate] = 3500,
    [OPT_gamepad_only] = 1, [OPT_latest_frame] = 1,
    [OPT_input_poll_ms] = 4, [OPT_audio_samples] = 512, [OPT_audio_queue_ms] = 40
  } } },
  { "audio-fast", { OPTION_BIT(OPT_audio_ax) | OPTION_BIT(OPT_audio_samples) | OPTION_BIT(OPT_audio_queue_ms), {
    [OPT_audio_ax] = 0, [OPT_audio_samples] = 256, [OPT_audio_queue_ms] = 20
  } } },
  { "tv-quality", { DISPLAY_OPTIONS | TIMING_OPTIONS, {
    [OPT_width] = 1280, [OPT_height] = 720, [OPT_fps] = 60, [OPT_bitrate] = 7000,
    [OPT_input_poll_ms] = 8, [OPT_audio_samples] = 1024, [OPT_audio_queue_ms] = 60
  } } },
};
#undef DISPLAY_OPTIONS
#undef TIMING_OPTIONS

static int find_builtin_preset(const char *id) {
  for (unsigned i = 0; i < sizeof builtin_presets / sizeof *builtin_presets; ++i)
    if (!strcasecmp(builtin_presets[i].id, id)) return (int)i;
  return -1;
}

static int find_custom_preset(const struct config_profiles *profiles, const char *id) {
  for (int i = 0; i < MAX_PRESETS && *profiles->presets[i].id; ++i)
    if (!strcasecmp(profiles->presets[i].id, id)) return i;
  return -1;
}

static void resolve_auto_bitrate(int values[OPTION_COUNT]) {
  if (values[OPT_bitrate] != -1) return;
  int area = values[OPT_width] * values[OPT_height];
  int base = area <= 640*360 ? 1000 : area <= 854*480 ? 1500 :
             area <= 1366*768 ? 5000 : 10000;
  int bitrate = base * values[OPT_fps] / 30;
  values[OPT_bitrate] = bitrate < 250 ? 250 : bitrate;
}

static void resolve_profile(const struct config_profiles *profiles, int index,
                            int values[OPTION_COUNT]) {
  const struct host_profile *host = index < 0 ? NULL : &profiles->hosts[index];
  const char *preset = host && *host->preset ? host->preset : profiles->preset;
  memcpy(values, option_defaults, sizeof option_defaults);
  overlay_options(values, &profiles->general);
  int builtin = find_builtin_preset(preset);
  int custom = find_custom_preset(profiles, preset);
  if (builtin >= 0) overlay_options(values, &builtin_presets[builtin].options);
  if (custom >= 0) overlay_options(values, &profiles->presets[custom].options);
  if (host) overlay_options(values, &host->options);
  resolve_auto_bitrate(values);
}

static const char *profile_app(const struct config_profiles *profiles, int index) {
  if (index >= 0 && *profiles->hosts[index].app) return profiles->hosts[index].app;
  return *profiles->app ? profiles->app : "Desktop";
}

static bool text_ok(const char *s, size_t capacity) {
  return s && *s && strlen(s) < capacity && !strpbrk(s, "\n\r");
}

static void capture_profile(PCONFIGURATION c) {
  int actual[OPTION_COUNT], expected[OPTION_COUNT];
  struct host_profile *host = &c->profiles.hosts[c->host_index];
  read_options(c, actual);
  resolve_profile(&c->profiles, c->host_index, expected);
  for (int i = 0; i < OPTION_COUNT; ++i)
    if (actual[i] != expected[i]) override_option(&host->options, i, actual[i]);
  if (text_ok(c->app, sizeof host->app) && strcmp(c->app, profile_app(&c->profiles, c->host_index)))
    strcpy(host->app, c->app);
}

// Do this on Apply only. Preserve the flat profile as general defaults
// when the first per-host protocol edit requires sectioned storage.
bool config_set_protocol(PCONFIGURATION c, enum host_protocol protocol) {
  if (config_host_protocol(c)==protocol) return true;
  if (!c->address || c->host_index<0 || c->host_index>=c->host_count ||
      c->host_count>MAX_HOSTS || !text_ok(c->app,sizeof c->profiles.app) ||
      (protocol!=HOST_SUNSHINE && protocol!=HOST_STEAM)) return false;
  if (!c->profiles.sectioned) {
    c->profiles.sectioned=true;
    strcpy(c->profiles.app,c->app);
    read_options(c,c->profiles.general.values);
    c->profiles.general.mask=UINT64_MAX;
  }
  c->profiles.hosts[c->host_index].protocol=protocol;
  return true;
}

bool config_select_host(PCONFIGURATION c, int index) {
  if (index < 0 || index >= c->host_count) return false;
  char *address = strdup(c->hosts[index]);
  if (!address) return false;
  if (c->profiles.sectioned && (!c->address || index != c->host_index)) {
    char *app = strdup(profile_app(&c->profiles, index));
    if (!app) { free(address); return false; }
    if (c->address) capture_profile(c);
    free(c->app);
    c->app = app;
    int values[OPTION_COUNT];
    resolve_profile(&c->profiles, index, values);
    write_options(c, values);
    // Keep recovery's auto-start override when a different saved host
    // becomes the default. The user can still opt back in from Settings.
    if (c->recovery) autostream = 0;
  }
  free(c->address);
  c->address = address;
  c->host_index = index;
  return true;
}

// Only an explicit selection adds a host. Never let a Bonjour advertisement
// replace an existing address, inherit a Steam profile, or save itself.
bool config_add_sunshine(PCONFIGURATION c, const char *address) {
  if (!config_valid_host(address)) return false;
  for (int i=0; i<c->host_count; ++i) {
    if (c->profiles.sectioned && c->profiles.hosts[i].protocol != HOST_SUNSHINE) continue;
    if (host_same(address,c->hosts[i])) return config_select_host(c,i);
  }
  int i=c->host_count;
  if (i<0 || i>=MAX_HOSTS) return false;
  memset(&c->profiles.hosts[i],0,sizeof c->profiles.hosts[i]);
  strcpy(c->hosts[i],address);
  c->host_count++;
  if (config_select_host(c,i)) return true;
  c->host_count--;
  c->hosts[i][0]=0;
  return false;
}

static const struct host_profile *active_profile(const CONFIGURATION *c) {
  if (!c->profiles.sectioned || !c->host_count || c->host_index < 0 || c->host_index >= c->host_count)
    return NULL;
  return &c->profiles.hosts[c->host_index];
}

enum host_protocol config_host_protocol(const CONFIGURATION *c) {
  const struct host_profile *host = active_profile(c);
  return host ? host->protocol : HOST_SUNSHINE;
}

const char *config_host_name(const CONFIGURATION *c) {
  const struct host_profile *host = active_profile(c);
  return host && *host->name ? host->name : host && *host->id ? host->id : NULL;
}

struct file_config {
  struct config_profiles profiles;
  char addresses[MAX_HOSTS][256];
  bool invalid_protocol[MAX_HOSTS];
  char default_id[PROFILE_ID_LENGTH];
  int count, default_number, warnings;
  bool default_set, invalid_default;
};

enum section_kind { GENERAL, HOST, PRESET, SKIP_SECTION };
struct section { enum section_kind kind; int index; };

static bool id_ok(const char *id) {
  static const char digits[] = "0123456789";
  return *id && strlen(id) < PROFILE_ID_LENGTH && id[strspn(id, digits)] &&
         !id[strspn(id, "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789_-")];
}

static int find_host(const struct config_profiles *profiles, int count, const char *id) {
  for (int i = 0; i < count; ++i)
    if (!strcasecmp(profiles->hosts[i].id, id)) return i;
  return -1;
}

static bool parse_section(struct file_config *file, struct section *section, char *line) {
  size_t len = strlen(line);
  *section = (struct section){ SKIP_SECTION, 0 };
  if (line[len-1] != ']') return false;
  line[len-1] = '\0';
  char *label = trim(line + 1);
  if (!strcasecmp(label, "general")) {
    *section = (struct section){ GENERAL, 0 };
  } else if (!strncasecmp(label, "host.", 5) && id_ok(label + 5)) {
    const char *id = label + 5;
    int index = find_host(&file->profiles, file->count, id);
    if (index < 0) {
      if (file->count == MAX_HOSTS) return false;
      index = file->count++;
      strcpy(file->profiles.hosts[index].id, id);
    }
    *section = (struct section){ HOST, index };
  } else if (!strncasecmp(label, "preset.", 7) && id_ok(label + 7) && strcasecmp(label + 7, "none")) {
    const char *id = label + 7;
    int index = find_custom_preset(&file->profiles, id);
    if (index < 0) {
      index = 0;
      while (index < MAX_PRESETS && *file->profiles.presets[index].id) ++index;
      if (index == MAX_PRESETS) return false;
      strcpy(file->profiles.presets[index].id, id);
    }
    *section = (struct section){ PRESET, index };
  } else return false;
  file->profiles.sectioned = true;
  return true;
}

static bool parse_default(struct file_config *file, const char *value) {
  file->default_set = true;
  char *end;
  long number = strtol(value, &end, 10);
  if (end != value && !*end && number >= 1 && number <= MAX_HOSTS) {
    file->default_number = (int)number;
    *file->default_id = '\0';
  } else if (id_ok(value)) {
    strcpy(file->default_id, value);
    file->default_number = 0;
  } else {
    file->invalid_default = true;
    return false;
  }
  file->invalid_default = false;
  return true;
}

static bool apply_setting(struct file_config *file, struct section section, const char *key, char *value) {
  size_t len = strlen(value);
  if (len >= 2 && value[0] == '"' && value[len-1] == '"') {
    value[len-1] = '\0';
    ++value;
  }
  if (section.kind == GENERAL && !strcasecmp(key, "default_host")) return parse_default(file, value);
  if (section.kind == HOST && !strcasecmp(key, "protocol")) {
    enum host_protocol protocol;
    if (!strcasecmp(value, "sunshine")) protocol = HOST_SUNSHINE;
    else if (!strcasecmp(value, "steam")) protocol = HOST_STEAM;
    else {
      file->invalid_protocol[section.index] = true;
      return false;
    }
    file->profiles.hosts[section.index].protocol = protocol;
    file->invalid_protocol[section.index] = false;
    return true;
  }
  if (!text_ok(value, 1024)) return false;
  if (section.kind == PRESET)
    return option_parse(&file->profiles.presets[section.index].options, key, value, true);

  struct host_profile *host = section.kind == HOST ? &file->profiles.hosts[section.index] : NULL;
  if (!strcasecmp(key, "address")) {
    if (!config_valid_host(value) || (!host && file->count == MAX_HOSTS)) return false;
    strcpy(file->addresses[host ? section.index : file->count++], value);
  } else if (!strcasecmp(key, "app")) {
    if (strlen(value) >= sizeof file->profiles.app) return false;
    strcpy(host ? host->app : file->profiles.app, value);
  } else if (!strcasecmp(key, "preset")) {
    if (!id_ok(value)) return false;
    strcpy(host ? host->preset : file->profiles.preset, value);
    file->profiles.sectioned = true;
  } else if (host && !strcasecmp(key, "name")) {
    if (strlen(value) >= sizeof host->name) return false;
    strcpy(host->name, value);
  } else {
    return option_parse(host ? &host->options : &file->profiles.general, key, value, false);
  }
  return true;
}

static void validate_preset(struct file_config *file, char *id) {
  if (!*id || !strcasecmp(id, "none") || find_builtin_preset(id) >= 0 ||
      find_custom_preset(&file->profiles, id) >= 0) return;
  fprintf(stderr, "Ignored unknown configuration preset %s\n", id);
  ++file->warnings;
  *id = '\0';
}

static int finish_reading(struct file_config *file) {
  validate_preset(file, file->profiles.preset);
  int requested = *file->default_id ? find_host(&file->profiles, file->count, file->default_id) :
                file->default_number - 1;
  int count = 0, selected = -1;
  for (int i = 0; i < file->count; ++i) {
    struct host_profile *host = &file->profiles.hosts[i];
    if (!*file->addresses[i]) {
      fprintf(stderr, "Ignored configuration host without a valid address: %s\n", host->id);
      ++file->warnings;
      continue;
    }
    validate_preset(file, host->preset);
    if (i == requested) selected = count;
    if (i != count) {
      strcpy(file->addresses[count], file->addresses[i]);
      file->profiles.hosts[count] = *host;
      file->invalid_protocol[count] = file->invalid_protocol[i];
    }
    ++count;
  }
  for (int i = count; i < file->count; ++i) {
    *file->addresses[i] = '\0';
    memset(&file->profiles.hosts[i], 0, sizeof file->profiles.hosts[i]);
  }
  file->count = count;
  if (!file->default_set || (!count && !*file->default_id && requested == 0)) return 0;
  if (selected >= 0) return selected;
  fprintf(stderr, "Ignored configuration default_host without a matching host\n");
  ++file->warnings;
  file->invalid_default = true;
  return 0;
}

static void suppress_invalid_autostream(struct file_config *file, struct section section, char *key) {
  char *eq = strchr(key, '=');
  if (eq) *eq = '\0';
  key = trim(key);
  if (section.kind == GENERAL && !strcasecmp(key, "default_host")) file->invalid_default = true;
  if (section.kind == HOST && !strcasecmp(key, "protocol")) file->invalid_protocol[section.index] = true;
}

bool config_file_parse(char *filename, PCONFIGURATION c) {
  FILE *fp = fopen(filename, "rb");
  if (!fp) return false;
  struct file_config *file = calloc(1, sizeof *file);
  if (!file) { fclose(fp); errno = ENOMEM; return false; }
  file->default_number = 1;
  struct section section = { GENERAL, 0 };
  char line[1024];
  int lineno = 0;
  while (fgets(line, sizeof line, fp)) {
    ++lineno;
    bool oversized = !strchr(line, '\n') && !feof(fp);
    char *key = trim(line);
    if (lineno == 1 && !strncmp(key, "\xef\xbb\xbf", 3)) key = trim(key + 3);
    if (oversized) {
      int ch;
      do { ch = fgetc(fp); } while (ch != EOF && ch != '\n');
      // Do not interpret the contents of an oversized section as settings.
      if (*key == '[') section.kind = SKIP_SECTION;
      else suppress_invalid_autostream(file, section, key);
    } else {
      if (!*key || *key == '#' || *key == ';') continue;
      if (*key == '[') {
        if (parse_section(file, &section, key)) continue;
      } else if (section.kind == SKIP_SECTION) {
        continue;
      } else {
        char *eq = strchr(key, '=');
        if (eq) {
          *eq = '\0';
          if (apply_setting(file, section, trim(key), trim(eq + 1))) continue;
        } else {
          suppress_invalid_autostream(file, section, key);
        }
      }
    }
    fprintf(stderr, "Ignored invalid configuration line %d\n", lineno);
    ++file->warnings;
  }
  if (ferror(fp)) {
    int read_error = errno;
    fclose(fp);
    free(file);
    errno = read_error;
    return false;
  }
  fclose(fp);

  int index = finish_reading(file);
  const char *app = profile_app(&file->profiles, file->count ? index : -1);
  if (!file->profiles.sectioned && !*file->profiles.app && c->app) app = c->app;
  char *new_app = strdup(app);
  char *address = file->count ? strdup(file->addresses[index]) : NULL;
  if (!new_app || (file->count && !address)) {
    free(new_app);
    free(address);
    free(file);
    errno = ENOMEM;
    return false;
  }

  int values[OPTION_COUNT];
  if (file->profiles.sectioned) {
    resolve_profile(&file->profiles, file->count ? index : -1, values);
  } else {
    read_options(c, values);
    overlay_options(values, &file->profiles.general);
    resolve_auto_bitrate(values);
  }
  if (file->invalid_default || file->invalid_protocol[index]) values[OPT_autostream] = 0;
  write_options(c, values);
  free(c->app);
  c->app = new_app;
  free(c->address);
  c->address = address;
  c->host_index = index;
  c->host_count = file->count;
  c->warnings += file->warnings;
  memcpy(c->hosts, file->addresses, sizeof c->hosts);
  c->profiles = file->profiles;
  free(file);
  return true;
}

static void defaults(PCONFIGURATION c) {
  memset(c, 0, sizeof *c);
  LiInitializeStreamConfiguration(&c->stream);
  write_options(c, option_defaults);
  c->stream.supportedVideoFormats = VIDEO_FORMAT_H264;
  c->stream.encryptionFlags = ENCFLG_NONE;
  c->app = strdup("Desktop");
  c->unsupported = true;
  c->fullscreen = true;
  c->codec = CODEC_H264;
  c->port = 47989;
}

void config_parse(int argc, char **argv, PCONFIGURATION c) {
  (void)argc;
  (void)argv;
  defaults(c);
  if (!storage_prepare()) {
    ++c->warnings;
    return;
  }
  strcpy(c->key_dir, WARPU_KEYS);
  if (!config_file_parse(CONF, c)) {
    int primary_error = errno;
    if (config_file_parse(CONF ".bak", c)) {
      ++c->warnings;
      autostream = 0;
    } else if (errno != ENOENT || primary_error != ENOENT) {
      ++c->warnings;
    }
  }
}

static void save_options(FILE *out, const int values[OPTION_COUNT], uint64_t mask) {
  for (int id = 0; id < OPTION_COUNT; ++id) {
    if (!(mask & OPTION_BIT(id))) continue;
    int value = values[id];
    enum option_type type = options[id].type;
    const struct choice *choice = choices(type);
    fprintf(out, "%s = ", options[id].name);
    if (choice) {
      const char *fallback = choice->name;
      while (choice->name && choice->value != value) ++choice;
      fprintf(out, "%s\n", choice->name ? choice->name : fallback);
    } else if (type == BOOLEAN) {
      fprintf(out, "%s\n", value ? "true" : "false");
    } else if (type == REMOTE) {
      fprintf(out, "%s\n", value == STREAM_CFG_AUTO ? "auto" : value == STREAM_CFG_REMOTE ? "yes" : "no");
    } else {
      fprintf(out, "%d\n", value);
    }
  }
}

static void save_profiles(FILE *out, PCONFIGURATION c) {
  struct config_profiles *profiles = &c->profiles;
  // Assign IDs to legacy addresses mixed into a sectioned file.
  int suffix = 1;
  for (int i = 0; i < c->host_count; ++i) {
    if (*profiles->hosts[i].id) continue;
    char id[PROFILE_ID_LENGTH];
    do { snprintf(id, sizeof id, "host-%d", suffix++); }
    while (find_host(profiles, c->host_count, id) >= 0);
    strcpy(profiles->hosts[i].id, id);
  }
  fputs("[general]\n", out);
  if (c->host_count) fprintf(out, "default_host = %s\n", profiles->hosts[c->host_index].id);
  if (*profiles->app) fprintf(out, "app = \"%s\"\n", profiles->app);
  if (*profiles->preset) fprintf(out, "preset = %s\n", profiles->preset);
  save_options(out, profiles->general.values, profiles->general.mask);
  for (int i = 0; i < c->host_count; ++i) {
    const struct host_profile *host = &profiles->hosts[i];
    fprintf(out, "\n[host.%s]\naddress = %s\n", host->id, c->hosts[i]);
    fprintf(out, "protocol = %s\n", host->protocol == HOST_STEAM ? "steam" : "sunshine");
    if (*host->name) fprintf(out, "name = \"%s\"\n", host->name);
    if (*host->app) fprintf(out, "app = \"%s\"\n", host->app);
    if (*host->preset) fprintf(out, "preset = %s\n", host->preset);
    save_options(out, host->options.values, host->options.mask);
  }
  for (int i = 0; i < MAX_PRESETS && *profiles->presets[i].id; ++i) {
    fprintf(out, "\n[preset.%s]\n", profiles->presets[i].id);
    save_options(out, profiles->presets[i].options.values, profiles->presets[i].options.mask);
  }
}

// Keep the user's comment lines and retain the last complete file in .bak.
static bool publish_profile(PCONFIGURATION c, const char *path, const char *tmp, const char *backup) {
  if (!text_ok(c->app, 256) || c->host_index < 0 || c->host_index >= MAX_HOSTS) return false;
  if (c->address && *c->address) {
    if (!config_valid_host(c->address)) return false;
    if (!c->host_count) c->host_count = 1;
    if (c->host_index >= c->host_count) return false;
    strcpy(c->hosts[c->host_index], c->address);
    if (c->profiles.sectioned) capture_profile(c);
  }
  FILE *prev = fopen(path, "rb");
  if (!prev && errno != ENOENT) return false;
  bool had_previous = prev != NULL;
  FILE *out = fopen(tmp, "wb");
  if (!out) { if (prev) fclose(prev); return false; }
  bool ok = true;
  FILE *comments = prev ? prev : fopen(backup, "rb");
  if (comments) {
    char line[1024];
    bool continuation = false;
    while (fgets(line, sizeof line, comments)) {
      bool skip = continuation;
      continuation = !strchr(line, '\n');
      char *p = trim(line);
      if (!strncmp(p, "\xef\xbb\xbf", 3)) p = trim(p + 3);
      if (!skip && (*p == '#' || *p == ';')) fprintf(out, "%s\n", p);
    }
    ok = !ferror(comments);
    fclose(comments);
  }
  if (c->profiles.sectioned) {
    save_profiles(out, c);
  } else {
    for (int i = 0; i < c->host_count; ++i) fprintf(out, "address = %s\n", c->hosts[i]);
    fprintf(out, "default_host = %d\napp = \"%s\"\n", c->host_index + 1, c->app);
    int values[OPTION_COUNT];
    read_options(c, values);
    save_options(out, values, UINT64_MAX);
  }
  if (fflush(out) || ferror(out)) ok = false;
  if (fclose(out)) ok = false;
  if (!ok) { remove(tmp); return false; }
  if (had_previous) {
    remove(backup);
    if (rename(path, backup)) { remove(tmp); return false; }
  }
  if (rename(tmp, path)) {
    if (had_previous) rename(backup, path);
    return false;
  }
  c->warnings = 0;
  return true;
}

bool config_save_ui(PCONFIGURATION c) {
  return !c->recovery && publish_profile(c, CONF, CONF ".tmp", CONF ".bak");
}

bool config_mark_good(PCONFIGURATION c) {
  if (c->warnings || !c->address || !*c->address || c->recovery) return false;
  return publish_profile(c, CONF ".good", CONF ".good.tmp", CONF ".good.bak");
}

bool config_commit_recovery(PCONFIGURATION c) {
  if (!c->recovery || !c->address || !*c->address || c->warnings) return false;
  if (!publish_profile(c, CONF, CONF ".tmp", CONF ".bak")) return false;
  c->recovery = false;
  return true;
}

void config_safe_start(PCONFIGURATION c) {
  defaults(c);
  c->recovery = true;
  c->stream.fps = 30;
  c->stream.bitrate = 2500;
  c->auto_discover = 0;
  c->logs = 0;
  c->overlay = 1;
  if (storage_prepare()) strcpy(c->key_dir, WARPU_KEYS);
}

// Load into a fresh object. The parser also sets a handful of legacy globals.
// Roll those back on any error, never combine a partial parse with a live host.
bool config_recall(PCONFIGURATION c, enum restore_source source) {
  char *paths[] = {CONF, CONF ".good", CONF ".bak"};
  if ((unsigned)source >= sizeof paths / sizeof *paths) return false;
  PCONFIGURATION candidate = calloc(1,sizeof *candidate);
  if (!candidate) return false;
  int previous[OPTION_COUNT];
  read_options(c,previous);
  defaults(candidate);
  bool ok = config_file_parse(paths[source],candidate) && candidate->address && !candidate->warnings;
  if (ok) {
    strcpy(candidate->key_dir, c->key_dir);
    candidate->recovery = true;
    autostream = 0;
    free(c->address);
    free(c->app);
    *c = *candidate;
  } else {
    free(candidate->address);
    free(candidate->app);
    write_options(c,previous);
  }
  free(candidate);
  return ok;
}
