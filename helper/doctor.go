// SPDX-License-Identifier: GPL-3.0-or-later
package main

import (
	"bytes"
	"encoding/json"
	"path/filepath"
	"strings"
	"unicode/utf8"
)

// A hint from the default file. Sunshine can use a different file or still
// have an earlier configuration in memory. Never emit raw keys or values.
type Diagnostics struct {
	Readable   bool   `json:"readable"`
	Controller string `json:"controller"`
	Audio      string `json:"audio"`
	Sink       string `json:"sink"`
	Driver     string `json:"driver"`
}

func inspectSettings(dir string) Diagnostics {
	if !dirExists(dir) {
		return Diagnostics{}
	}
	data, err := readConfig(filepath.Join(dir, "sunshine.conf"))
	if err != nil {
		return Diagnostics{}
	}
	return settingsSummary(data)
}

func toggle(s string) string {
	switch s {
	case "true", "1", "on", "enabled", "yes":
		return "on"
	case "false", "0", "off", "disabled", "no":
		return "off"
	}
	return "unknown"
}

func settingsSummary(b []byte) Diagnostics {
	if len(b) > maxConfig || !utf8.Valid(b) || bytes.IndexByte(b, 0) >= 0 {
		return Diagnostics{}
	}
	var d Diagnostics
	seen := map[string]bool{}
	for _, line := range strings.Split(strings.TrimPrefix(string(b), "\ufeff"), "\n") {
		raw, _, _ := strings.Cut(strings.TrimSuffix(line, "\r"), "#")
		if strings.TrimSpace(raw) == "" {
			continue
		}
		name, value, ok := strings.Cut(raw, "=")
		key := strings.ToLower(strings.TrimSpace(name))
		value = strings.TrimSpace(value)
		// Ignore the whole file on structural ambiguity. A multiline command
		// could contain a line that happens to look like a controller setting.
		if !ok || key == "" || strings.ContainsAny(key, " \t[]{}") || strings.Contains(raw, "\r") ||
			strings.HasSuffix(value, "\\") || (strings.HasPrefix(value, "[") && !json.Valid([]byte(value))) {
			return Diagnostics{}
		}
		switch key {
		case "controller", "stream_audio", "audio_sink", "gamepad_driver":
			if seen[key] || strings.TrimSpace(name) != key {
				return Diagnostics{}
			}
			seen[key] = true
		default:
			continue
		}
		value = strings.ToLower(value)
		switch key {
		case "controller":
			d.Controller = toggle(value)
		case "stream_audio":
			d.Audio = toggle(value)
		case "gamepad_driver":
			switch value {
			case "virtualhid":
				d.Driver = "virtualhid"
			case "vigem", "vigembus":
				d.Driver = "vigem"
			default:
				d.Driver = "unknown"
			}
		case "audio_sink":
			d.Sink = "named"
			if value == "" {
				d.Sink = "empty"
			}
		}
	}
	d.Readable = true
	return d
}
