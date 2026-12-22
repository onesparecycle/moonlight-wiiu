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

#include "connection.h"
#include "wiiu/metrics.h"

#include <stdio.h>
#include <stdarg.h>
#include <signal.h>
#include <errno.h>
#include <string.h>

#ifdef __WIIU__
#include "wiiu/wiiu.h"
#endif

#ifdef HAVE_SDL
#include <SDL.h>
#endif

ConnListenerRumble rumble_handler = NULL;
ConnListenerRumbleTriggers rumble_triggers_handler = NULL;
ConnListenerSetMotionEventState set_motion_event_state_handler = NULL;
ConnListenerSetControllerLED set_controller_led_handler = NULL;

static void connection_terminated(int errorCode) {
  metrics_event("terminated", errorCode);
  switch (errorCode) {
  case ML_ERROR_GRACEFUL_TERMINATION:
    printf("Connection has been terminated gracefully.\n");
#ifdef __WIIU__
    sprintf(message_buffer, "Connection has been terminated gracefully.\n");
    is_error = 0;
#endif
    break;
  case ML_ERROR_NO_VIDEO_TRAFFIC:
    printf("No video received from host. Check the host PC's firewall and port forwarding rules.\n");
#ifdef __WIIU__
    sprintf(message_buffer, "No video received from host.\n Check the host PC's firewall and port forwarding rules.\n");
    is_error = 1;
#endif
    break;
  case ML_ERROR_NO_VIDEO_FRAME:
    printf("Your network connection isn't performing well. Reduce your video bitrate setting or try a faster connection.\n");
#ifdef __WIIU__
    sprintf(message_buffer, "Your network connection isn't performing well.\n Reduce your video bitrate setting or try a faster connection.\n");
    is_error = 1;
#endif
    break;
  case ML_ERROR_UNEXPECTED_EARLY_TERMINATION:
    printf("The connection was unexpectedly terminated by the host due to a video capture error. Make sure no DRM-protected content is playing on the host.\n");
#ifdef __WIIU__
    sprintf(message_buffer, "The connection was unexpectedly terminated by the host due to a video capture error.\n Make sure no DRM-protected content is playing on the host.\n");
    is_error = 1;
#endif
    break;
  case ML_ERROR_PROTECTED_CONTENT:
    printf("The connection was terminated by the host due to DRM-protected content. Close any DRM-protected content on the host and try again.\n");
#ifdef __WIIU__
    sprintf(message_buffer, "The connection was terminated by the host due to DRM-protected content.\n Close any DRM-protected content on the host and try again.\n");
    is_error = 1;
#endif
    break;
  default:
    printf("Connection terminated with error: %d\n", errorCode);
#ifdef __WIIU__
    sprintf(message_buffer, "Connection terminated with error: %d\n", errorCode);
    is_error = 1;
#endif
    break;
  }

#ifndef __WIIU__
  #ifdef HAVE_SDL
      SDL_Event event;
      event.type = SDL_QUIT;
      SDL_PushEvent(&event);
  #endif
#else
  state = STATE_STOP_STREAM;
#endif
}

static void connection_log_message(const char* format, ...) {
  int saved_errno = errno;
  va_list arglist;
  va_start(arglist, format);
  // Only persist known numeric diagnostics. Arbitrary log lines can contain
  // URLs, host addresses, and pairing data. Patterns match common-c 046c231b.
  char line[160];
  vsnprintf(line, sizeof line, format, arglist);
  int value = 0;
  if (sscanf(line,"Recovered %d video data shards", &value) == 1 && strstr(line,"video data shards"))
    metrics_event("fec_shards", value);
  else if (sscanf(line,"Unrecoverable frame %d", &value) == 1)
    metrics_event("unrecoverable_frame", value);
  else if (sscanf(line,"Network dropped %d", &value) == 1)
    metrics_event("network_dropped", value);
  else if (sscanf(line,"Video Receive: recvUdpSocket() failed: %d", &value) == 1)
    metrics_event("video_socket_error", value);
  else if (sscanf(line,"Control stream connection failed: %d", &value) == 1)
    metrics_event("control_error", value);
  else if (sscanf(line,"Received first video packet after %d", &value) == 1)
    metrics_event("first_packet_ms", value);
  else if (strstr(line,"Video decode unit queue overflow"))
    metrics_event("decode_queue_overflow", 1);
  else if (strstr(line,"Requesting IDR frame on behalf of DR"))
    metrics_event("request_idr", 1);
  else if (strstr(line,"Waiting for IDR frame"))
    metrics_event("waiting_idr", 1);
#ifdef DEBUG
  fputs(line, stdout);
#endif
  va_end(arglist);
  errno = saved_errno;
}

static void rumble(unsigned short controllerNumber, unsigned short lowFreqMotor, unsigned short highFreqMotor) {
  wiiu_rumble(controllerNumber, lowFreqMotor, highFreqMotor);
  if (rumble_handler)
    rumble_handler(controllerNumber, lowFreqMotor, highFreqMotor);
}

static void rumble_triggers(unsigned short controllerNumber, unsigned short leftTrigger, unsigned short rightTrigger) {
  if (rumble_triggers_handler)
    rumble_triggers_handler(controllerNumber, leftTrigger, rightTrigger);
}

static void set_motion_event_state(unsigned short controllerNumber, unsigned char motionType, unsigned short reportRateHz) {
  if (set_motion_event_state_handler)
    set_motion_event_state_handler(controllerNumber, motionType, reportRateHz);
}

static void set_controller_led(unsigned short controllerNumber, unsigned char r, unsigned char g, unsigned char b) {
  if (set_controller_led_handler)
    set_controller_led_handler(controllerNumber, r, g, b);
}

static void connection_status_update(int status) {
  metrics_event("connection_status", status);
  switch (status) {
    case CONN_STATUS_OKAY:
      printf("Connection is okay\n");
      break;
    case CONN_STATUS_POOR:
      printf("Connection is poor\n");
      break;
  }
}

static void stage_start(int stage) { metrics_event("stage_start", stage); }
static void stage_done(int stage) { metrics_event("stage_done", stage); }
static void stage_failed(int stage, int code) {
  metrics_event("stage_failed", stage);
  metrics_event("stage_error", code);
}
static void started(void) { metrics_event("connected", 1); }

CONNECTION_LISTENER_CALLBACKS connection_callbacks = {
  .stageStarting = stage_start,
  .stageComplete = stage_done,
  .stageFailed = stage_failed,
  .connectionStarted = started,
  .connectionTerminated = connection_terminated,
  .logMessage = connection_log_message,
  .rumble = rumble,
  .connectionStatusUpdate = connection_status_update,
  .setHdrMode = NULL,
  .rumbleTriggers = rumble_triggers,
  .setMotionEventState = set_motion_event_state,
  .setControllerLED = set_controller_led,
};
