/*
 * This file is part of Moonlight Embedded.
 *
 * Copyright (C) 2015-2019 Iwan Timmer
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

#include "connection.h"
#include "wiiu/wiiu.h"
#include "wiiu/menu.h"
#include "wiiu/shelf_api.h"
#include "wiiu/jobs.h"
#include "wiiu/quick.h"
#include "wiiu/wake.h"
#include "wiiu/bonjour.h"
#include "wiiu/ip_platform.h"
#include "wiiu/pair_history.h"
#include <vpad/input.h>
#include "wiiu/steam.h"
#include "wiiu/metrics.h"
#include "wiiu/trial.h"
extern int wiiu_video_buffer_kib, wiiu_backlog_ms, wiiu_adaptive_poll;
#include <SDL2/SDL.h>
#include <errors.h>
#include <mbedtls/entropy.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <whb/gfx.h>

#ifdef DEBUG
void Debug_Init(void);
#endif

_Atomic int state = STATE_INVALID;
int is_error;
char message_buffer[1024];
int autostream;
int wiiu_audio_ax, wiiu_display_age_ms;
extern int disable_gamepad, swap_buttons;
extern mouse_modes mouse_mode;

static void clear_server(PSERVER_DATA s) {
  while (s->modes) {
    PDISPLAY_MODE next = s->modes->next;
    free(s->modes);
    s->modes = next;
  }
  free((void*)s->uuid);
  free((void*)s->mac);
  free((void*)s->hostname);
  free((void*)s->gpuType);
  free((void*)s->gsVersion);
  free((void*)s->serverInfo.serverInfoAppVersion);
  free((void*)s->serverInfo.serverInfoGfeVersion);
  free((void*)s->serverInfo.rtspSessionUrl);
  // serverInfo.address borrows the session endpoint in main().
  memset(s, 0, sizeof(*s));
}

static int get_app_id(GS_CLIENT client, PSERVER_DATA server, const char *name) {
  if (server->currentGame) return server->currentGame;
  PAPP_LIST list = NULL;
  int id = -1;
  if (gs_applist(client, server, &list) != GS_OK) return -1;
  for (PAPP_LIST p = list; p; p = p->next) {
    if (p->name && strcmp(p->name, name) == 0) {
      id = p->id;
      break;
    }
  }
  menu_free_apps(list);
  return id;
}

// Sunshine resumes whatever is active. Re-read both the session and app
// identity before opening the relay, even if the cached list looked idle.
static bool confirm_switch(GS_CLIENT client, PSERVER_DATA server, const char *endpoint,
                           bool unsupported, const SwitchLaunch *game) {
  clear_server(server);
  const char *error = NULL;
  int rc = gs_get_status(client, server, endpoint, unsupported);
  if (rc != GS_OK) error = "Cannot check the game. Reconnect to Sunshine.";
  else if (!server->paired) error = "Pair with Sunshine again before starting a Switch game.";
  else if (server->currentGame && server->currentGame != game->id)
    error = "Another app is active. End it on the computer before switching.";
  else {
    PAPP_LIST list = NULL;
    int matches = 0;
    bool same = false;
    if (gs_applist(client, server, &list) == GS_OK) {
      for (PAPP_LIST p = list; p; p = p->next) {
        if (p->id != game->id) continue;
        ++matches;
        same = p->name && !strcmp(game->name, p->name);
      }
    }
    menu_free_apps(list);
    if (!same || matches != 1) error = "Cannot verify the game. Press Right to reload the Switch library.";
  }
  if (!error) return true;
  snprintf(message_buffer, sizeof message_buffer, "%s", error);
  is_error = 1;
  state = rc == GS_OK ? STATE_CONNECTED : STATE_DISCONNECTED;
  return false;
}

struct startup {
  PSERVER_DATA server;
  PCONFIGURATION config;
};

static int connect_stream(void *data) {
  struct startup *op = data;
  return LiStartConnection(&op->server->serverInfo, &op->config->stream, &connection_callbacks,
                           &decoder_callbacks_wiiu, &audio_callbacks_wiiu,
                           NULL, 0, op->config->audio_device, 0);
}

#include "../libgamestream/home_mode.h"

static int stream(GS_CLIENT client, PSERVER_DATA server, PCONFIGURATION config,
                  int selected_id, bool relay, int *started_id) {
  int appId = selected_id ? selected_id : get_app_id(client, server, config->app);
  if (appId < 0) {
    snprintf(message_buffer, sizeof(message_buffer), "App unavailable. Press X to choose an app.");
    return -1;
  }

  *started_id = appId;
  int gamepads = (config->viewonly || relay) ? 0 : wiiu_input_num_controllers();
  int mask = (1 << gamepads) - 1;
  config->stream.supportedVideoFormats = VIDEO_FORMAT_H264;
  server->requestHomeFeedback = config->home_feedback && (config->logs || config->overlay);
  config->stream.homeTrialID = 0;
  server->requestHomeTV = home_tv_request(server->homeModeV1, config->home_check_tv, config->gamepad_only,
                                           config->stream.width, config->stream.height, config->stream.fps);
  metrics_event("home_mode_v1", server->homeModeV1);
  metrics_event("home_tv_requested", server->requestHomeTV);
  int ret = gs_start_app(client, server, &config->stream, appId, server->isGfe, config->sops, config->localaudio, mask);
  if (ret != GS_OK) {
    snprintf(message_buffer, sizeof(message_buffer), "Launch failed (%d). Check the host application.", ret);
    return ret;
  }

  if (config->stream.homeTrialID) metrics_event("home_trial_id", config->stream.homeTrialID);
  metrics_event("home_tv_driver_test", server->homeTVTest);
  connection_reset_termination();
  struct startup op = {server, config};
  ret = job_run(connect_stream, &op, true);
  // A cancellation can coincide with a successful asynchronous start.
  if (!ret && job_cancelled()) {
    LiStopConnection();
    ret = -1;
  }
  if (ret != 0) {
    snprintf(message_buffer, sizeof(message_buffer), "Stream startup failed (%d). Check the Sunshine log.", ret);
  }
  return ret;
}

static void pair(GS_CLIENT client, PSERVER_DATA server) {
  // gs_pair rejects a busy host and attempts to unpair on every error.
  if (server->currentGame) {
    snprintf(message_buffer, sizeof(message_buffer), "End the game on the host before pairing. Press A to reconnect.");
    is_error = 1;
    return;
  }
  // Use fresh entropy for every attempt. Never log the PIN.
  mbedtls_entropy_context entropy;
  mbedtls_entropy_init(&entropy);
  unsigned char digits[4];
  int rc = mbedtls_entropy_func(&entropy, digits, sizeof(digits));
  mbedtls_entropy_free(&entropy);
  if (rc != 0) {
    snprintf(message_buffer, sizeof(message_buffer), "Could not generate a pairing PIN.");
    is_error = 1;
    return;
  }
  char pin[5] = {0};
  for (int i = 0; i < 4; i++) pin[i] = '0' + digits[i] % 10;
  menu_pair(pin, server->serverInfo.address);
  gs_set_timeout(client, 60);
  rc = gs_pair(client, server, pin);
  gs_set_timeout(client, 5);
  is_error = rc != GS_OK;
  if (is_error)
    snprintf(message_buffer, sizeof(message_buffer), "Pairing failed (%d). Check the PIN and retry.", rc);
  else
    snprintf(message_buffer, sizeof(message_buffer), "Paired. Press X to browse apps.");
}

static void stop_session(void) {
  metrics_end_playback();
  stop_input_thread();
  wiiu_stop_dsu();
  LiStopConnection();
  metrics_stop();
  shelf_flush();
  wiiu_proc_set_home_enabled(1);
}

int main(int argc, char* argv[]) {
  wiiu_proc_init();
#ifdef DEBUG
  Debug_Init();
#endif
  if (!WHBGfxInit()) {
    wiiu_proc_shutdown();
    return 1;
  }
  wiiu_setup_renderstate();
  SDL_InitSubSystem(SDL_INIT_AUDIO);
  Font_Init();
  // Distinguish an early network wait from a hang in the launcher or SD setup.
  menu_startup("Starting the Wii U network");
  wiiu_net_init();
  wiiu_input_init();
  menu_startup("Reading warpu.conf");

  static CONFIGURATION config;
  memset(&config, 0, sizeof config);
  if (wiiu_boot_recovery()) config_safe_start(&config);
  else config_parse(argc, argv, &config);
  config.unsupported = true;
  config.sops = false;
  wiiu_stream_init(config.stream.width, config.stream.height);

  GS_CLIENT client = config.key_dir[0] ? gs_new(config.key_dir) : NULL;
  if (config.key_dir[0] && !client && gs_get_error(NULL) == GS_BAD_CONF && gs_conf_init(config.key_dir) == GS_OK)
    client = gs_new(config.key_dir);

  enum wiiu_link link = wiiu_link_check();
  if (!client || !config.app) {
    if (!config.key_dir[0])
      menu_status("SD setup incomplete", "Back up your keys. Check the SD lock, wiiu/apps/warpu/ and any old pairing files.", true);
    else if (!client && gs_get_error(NULL) == GS_BAD_PAIRING_FILES)
      menu_status("Check pairing files", "Back up keys/ and restore the matching client.pem, key.pem and uniqueid.dat.", true);
    else
      menu_status("Cannot initialize the client", "Exit, check the SD card lock switch and free space, then reopen WarpU.", true);
  } else {
    state = STATE_DISCONNECTED;
    if (config.recovery) menu_open_recovery();
    else if (link != LINK_OK) {
      // Keep local setup and help usable. A later manual retry can succeed
      // after DHCP, even when the automatic launch was skipped.
      is_error = 1;
      snprintf(message_buffer, sizeof message_buffer, "%s",
               link == LINK_NO_IP ? "Network has no IP address. Check the cable or Wi-Fi. Press R3 for help." :
               link == LINK_NO_SOCKET ? (wiiu_proc_uses_hbl_return()
                 ? "Network unavailable. Try Homebrew Launcher via Mii Maker. R3 for help."
                 : "Network unavailable. Open WarpU from the Wii U Menu in Aroma. R3 for help.") :
               "Network address is 169.254.x.x. Check the router and retry. R3 for help.");
    } else if (config.address) {
      if (config_host_protocol(&config) == HOST_SUNSHINE) state = STATE_CONNECTING;
      else if (autostream && !config.warnings) state = STATE_START_STEAM;
    } else if (config.auto_discover) menu_open_hosts(&config);
  }

  SERVER_DATA server = {0};
  static Bonjour lookup;
  // gs_get_status retains this pointer. The saved name survives a DHCP change.
  char endpoint[256] = {0};
  bool active = false, using_steam = false;
  bool local_stop_allowed = false, keep_host_game = false;
  bool tuning_done = false;
  bool auto_pending = link == LINK_OK && autostream && config.address && !config.warnings && config_host_protocol(&config) == HOST_SUNSHINE;
  while (!job_exiting() && wiiu_proc_running()) {
    job_reset();
    if ((active || using_steam) && quick_stop() != QUICK_CONTINUE)
      state = STATE_STOP_STREAM;
    if (active && connection_poll_termination()) {
      local_stop_allowed = false;
      state = STATE_STOP_STREAM;
    }
    switch (state) {
      case STATE_INVALID:
        Font_Draw_TVDRC();
        break;
      case STATE_DISCONNECTED:
      case STATE_CONNECTED:
        menu_update(&config, client, &server);
        break;
      case STATE_CONNECTING:
      case STATE_RESOLVING: {
        if (state == STATE_CONNECTING) {
          clear_server(&server);
          if (!menu_take_endpoint(config.address, endpoint)) {
            if (mdns_local_name(config.address)) {
              menu_status("Finding computer", config.address, false);
              state = STATE_RESOLVING;
              break;
            }
            snprintf(endpoint, sizeof endpoint, "%s", config.address);
          }
        } else {
          // Poll the controller once for the cancel action and a fresh clock.
          bool cancel = (wiiu_input_buttons_triggered() & VPAD_BUTTON_B) != 0;
          uint32_t now = ip_platform_input().ms;
          if (!cancel) {
            if (!lookup.active) {
              IpNetwork net = {0};
              ip_platform_local(&net);
              bonjour_open(&lookup, &net, config.address, now);
            }
            bonjour_poll(&lookup, now);
            if (lookup.active && !lookup.count) {
              Font_Draw_TVDRC();
              break;
            }
          }
          bonjour_close(&lookup);
          if (cancel || !lookup.count) {
            auto_pending = false;
            state = STATE_DISCONNECTED;
            is_error = !cancel;
            snprintf(message_buffer, sizeof message_buffer, "%s", cancel ? "Lookup canceled." :
                     "No local answer. Press Up to find computers or Y to enter the IP address.");
            shelf_connect_result(&config,&server,cancel);
            break;
          }
          int best = 0;
          for (int i = 1; i < lookup.count; ++i)
            if (memcmp(lookup.hosts[i].ip, lookup.hosts[best].ip, 4) < 0) best = i;
          ip_format(lookup.hosts[best].ip, endpoint);
        }
        menu_status("Connecting", config.address, false);
        int rc = gs_get_status(client, &server, endpoint, config.unsupported);
        if (rc != GS_OK) {
          snprintf(message_buffer, sizeof(message_buffer), "Connection failed (%d). Check Sunshine and the host address. R3 for help.", rc);
          is_error = 1;
          state = STATE_DISCONNECTED;
        } else {
          state = auto_pending && server.paired ? STATE_START_STREAM : STATE_CONNECTED;
        }
        bool cancelled = job_cancelled();
        shelf_connect_result(&config, &server, cancelled);
        if (menu_tuning() && state==STATE_CONNECTED && !job_cancelled())
          state = menu_tune_host(&server) ? STATE_START_STREAM : STATE_DISCONNECTED;
        // A shelf launch checks the host identity before we learn a new
        // wake address or update the pairing history for this profile.
        if (rc == GS_OK && !cancelled && state != STATE_DISCONNECTED) {
          pair_history_record(config.address, server.paired);
          if (server.mac) wake_remember(config.address, server.mac);
        }
        // Never start automatically after a failed attempt or an intentional stop.
        auto_pending = false;
        break;
      }
      case STATE_PAIRING:
        pair(client, &server);
        if (!is_error && server.paired) pair_history_record(config.address, true);
        state = server.currentGame ? STATE_DISCONNECTED : STATE_CONNECTED;
        break;
      case STATE_START_STEAM:
        wiiu_audio_ax = config.audio_ax;
        wiiu_display_age_ms = config.display_age_ms;
        wiiu_backlog_ms = 0;
        wiiu_adaptive_poll = config.adaptive_poll;
        clear_server(&server);
        menu_status("Steam Remote Play", "Checking the pairing file. Press B to cancel connection.", false);
        quick_reset(true, config.overlay != 0);
        using_steam = steam_begin(&config);
        state = using_steam ? STATE_STEAM : STATE_DISCONNECTED;
        break;
      case STATE_STEAM:
        if (!steam_tick()) state = STATE_STOP_STREAM;
        break;
      case STATE_START_STREAM: {
        SwitchLaunch game = {0};
        bool shelf = menu_take_switch(&game);
        ShelfGame picked = {0};
        bool from_games = shelf_take(&picked);
        if (menu_tuning()) {
          tuning_done=false;
          game.id=menu_tune_desktop(client,&server);
          if (!game.id || job_cancelled()) { menu_tune_return(&config,false); break; }
          strcpy(game.name,"Desktop");
        } else if (from_games) {
          menu_status("Checking game",config.address,false);
          if (!shelf_verify(client,&server,&config,&picked)) break;
          game.id=picked.id;
          strcpy(game.name,picked.name);
          game.motion=picked.motion;
          shelf=picked.is_switch;
        } else if (!server.paired) { state = STATE_PAIRING; break; }
        else if (shelf) {
          menu_status("Checking Switch game", config.address, false);
          if (!confirm_switch(client, &server, endpoint, config.unsupported, &game)) break;
        }
        menu_status(server.currentGame ? "Resuming session" : "Starting stream", config.address, false);
        bool relay = shelf || (config.dsu && !config.viewonly);
        bool motion = shelf ? game.motion : relay && config.dsu_motion;
        // Suppress every Moonlight input path in relay mode, including
        // mouse/touch and external controllers. Local exit stays available.
        wiiu_audio_ax = config.audio_ax;
        wiiu_display_age_ms = config.display_age_ms;
        wiiu_media_options(config.input_poll_ms, config.audio_samples, config.audio_queue_ms,
                           config.gamepad_only, config.latest_frame, config.viewonly || relay,
                           config.rumble && !config.viewonly && !relay && !disable_gamepad);
        media_config.color = (video_color_config_t){
          .requested_range = config.stream.colorRange, .requested_space = config.stream.colorSpace,
          .chroma_filter = config.chroma_filter,
          .levels = config.video_levels, .matrix = config.video_matrix,
        };
        metrics_start(config.overlay, config.logs, config.stream.width, config.stream.height,
                      config.stream.fps, config.stream.bitrate, config.stream.packetSize);
        wiiu_video_buffer_kib = config.video_buffer_kib;
        wiiu_backlog_ms = config.backlog_ms;
        wiiu_adaptive_poll = config.adaptive_poll;
        metrics_event("backlog_ms", wiiu_backlog_ms);
        metrics_event("adaptive_poll", wiiu_adaptive_poll);
        metrics_event("color_range", config.stream.colorRange);
        metrics_event("color_space", config.stream.colorSpace);
        metrics_event("viewonly", config.viewonly);
        metrics_event("rumble", media_config.rumble);
        metrics_event("dsu", relay);
        metrics_event("dsu_motion", motion);
        if (shelf) metrics_event("switch_mode", 1);
        metrics_event("streaming_remotely", config.stream.streamingRemotely);
        metrics_event("localaudio", config.localaudio);
        metrics_event("overlay", config.overlay);
        metrics_event("logs", config.logs);
        metrics_event("mouse_mode", mouse_mode);
        metrics_event("disable_gamepad", disable_gamepad);
        metrics_event("swap_buttons", swap_buttons);
        if (relay && (disable_gamepad || config.stream.streamingRemotely == STREAM_CFG_REMOTE ||
                      !wiiu_start_dsu(server.serverInfo.address, motion))) {
          metrics_event("dsu_unavailable", 1);
          metrics_stop();
          snprintf(message_buffer, sizeof(message_buffer),
                   "DSU unavailable. Check LAN IPv4, GamePad and UDP 26760.");
          is_error = 1;
          state = STATE_CONNECTED;
          break;
        }
        quick_reset(false, config.overlay != 0);
        // Generic Resume has no trustworthy app title. Never record the
        // profile's default title against a different, already active app.
        const char *played_title=game.id ? game.name : server.currentGame ? NULL : config.app;
        int started_id=0;
        int rc = stream(client, &server, &config, game.id, relay, &started_id);
        if (!rc) {
          keep_host_game = shelf || from_games || menu_tuning();
          active = true;
          local_stop_allowed = false;
          wiiu_proc_set_home_enabled(0);
          if (connection_poll_termination()) {
            state = STATE_STOP_STREAM;
            break;
          }
          // The input worker also requests STOP if its creation failed.
          start_input_thread();
          int expected = STATE_START_STREAM;
          if (!atomic_compare_exchange_strong(&state, &expected, STATE_STREAMING) &&
              expected == STATE_STOP_STREAM) {
            snprintf(message_buffer, sizeof(message_buffer), "Controller input could not start on Wii U. Reopen WarpU. R3 for help.");
            is_error = 1;
          } else {
            local_stop_allowed = true;
            if (!menu_tuning()) shelf_note_stream(&config,&server,started_id,played_title,shelf,motion);
          }
        } else {
          wiiu_stop_dsu();
          metrics_event("stream_error", rc);
          metrics_stop();
          is_error = 1;
          state = server.currentGame ? STATE_DISCONNECTED : STATE_CONNECTED;
        }
        break;
      }
      case STATE_STREAMING:
        wiiu_stream_draw();
        if (menu_tuning() && state==STATE_STREAMING) {
          int progress=metrics_trial_progress();
          bool manual=false;
#ifdef WARPU_LIVE
          manual=menu_qa_running();
#endif
          // The QA client reads the completed trial before issuing Stop.
          // A lost client cannot hold a test stream open indefinitely.
          if ((!manual && progress>=TRIAL_TOTAL) || progress==TRIAL_OFF ||
              metrics_us()>=(manual ? 120000000ULL : 100000000ULL)) {
            tuning_done=progress>=TRIAL_TOTAL;
            state=STATE_STOP_STREAM;
          }
        }
        break;
      case STATE_STOP_STREAM:
        if (using_steam) {
          steam_end();
          using_steam = false;
        }
        if (active) {
          stop_session();
          active = false;
          int request = quick_stop();
          bool quit = request == QUICK_QUIT || (request == QUICK_CONTINUE && !keep_host_game && config.quitappafter);
          if (!menu_tuning() && local_stop_allowed && quit && !connection_poll_termination() &&
              gs_quit_app(client, &server) != GS_OK) {
            is_error = 1;
            snprintf(message_buffer, sizeof(message_buffer), "Disconnected. Could not close the app on the host.");
          }
        }
        state = STATE_DISCONNECTED;
        if (menu_tuning())
          menu_tune_return(&config,tuning_done && local_stop_allowed && !job_cancelled() &&
                           quick_stop()==QUICK_CONTINUE && !connection_poll_termination());
        tuning_done=false;
        break;
    }
#ifdef WARPU_LIVE
    if (state==STATE_STREAMING || state==STATE_STEAM) menu_live_stream(&config);
#endif
    if (job_cancelled()) {
      state = STATE_DISCONNECTED;
      is_error = 0;
      snprintf(message_buffer, sizeof(message_buffer), "Canceled. Press A to reconnect.");
    }
    // A failed lookup, canceled connection or failed launch ends the sequence.
    if (menu_tuning() && (state==STATE_CONNECTED || state==STATE_DISCONNECTED || state==STATE_PAIRING))
      menu_tune_return(&config,false);
  }

  if (using_steam) steam_end();
  if (active) stop_session();
  if (menu_tuning()) menu_tune_return(&config,false);
#ifdef WARPU_LIVE
  menu_live_shutdown();
#endif
  bonjour_close(&lookup);
  menu_close();
  clear_server(&server);
  if (client) gs_destroy(client);
  free(config.app);
  free(config.address);
  Font_Deinit();
  wiiu_stream_fini();
  wiiu_net_shutdown();
  SDL_QuitSubSystem(SDL_INIT_AUDIO);
  WHBGfxShutdown();
  wiiu_proc_shutdown();
  return 0;
}
