// SPDX-License-Identifier: GPL-3.0-or-later
package main

import (
	"encoding/json"
	"os"
	"path/filepath"
	"strings"
	"testing"
)

func TestDoctorSettings(t *testing.T) {
	for _, tc := range []struct {
		conf string
		want Diagnostics
	}{
		{"", Diagnostics{Readable: true}},
		{"\ufeffcontroller= enabled # comment\r\nstream_audio = disabled\r\naudio_sink = PRIVATE\r\n", Diagnostics{Readable: true, Controller: "on", Audio: "off", Sink: "named"}},
		{"controller=off\nstream_audio = yes\naudio_sink= # private\n", Diagnostics{Readable: true, Controller: "off", Audio: "on", Sink: "empty"}},
		{"controller = PRIVATE\nstream_audio=PRIVATE\n", Diagnostics{Readable: true, Controller: "unknown", Audio: "unknown"}},
		{"controller=enabled\ncontroller = disabled", Diagnostics{}},
		{"controller=enabled\ncontroller=false", Diagnostics{}},
		{"# controller=no\nsecret=PRIVATE\npassword=PRIVATE\n", Diagnostics{Readable: true}},
		{"prep_cmd = [\ncontroller=disabled\n]", Diagnostics{}},
		{"prep_cmd = [{\"do\": \"PRIVATE\"}]\ngamepad_driver=virtualhid", Diagnostics{Readable: true, Driver: "virtualhid"}},
		{"gamepad_driver=vigem\ncontroller=0\nstream_audio = 1", Diagnostics{Readable: true, Driver: "vigem", Controller: "off", Audio: "on"}},
		{"gamepad_driver=PRIVATE", Diagnostics{Readable: true, Driver: "unknown"}},
		{"controller=yes\x00", Diagnostics{}},
		{"stream_audio=true\xff", Diagnostics{}},
	} {
		got := settingsSummary([]byte(tc.conf))
		if got != tc.want {
			t.Errorf("%q got %#v expected %#v", tc.conf, got, tc.want)
		}
		raw, err := json.Marshal(got)
		if err != nil || strings.Contains(string(raw), "PRIVATE") {
			t.Fatal("raw value leaked")
		}
	}
}

func TestDoctorReadOnly(t *testing.T) {
	d := t.TempDir()
	path := filepath.Join(d, "sunshine.conf")
	if inspectSettings(d) != (Diagnostics{}) {
		t.Fatal("invented settings")
	}
	conf := []byte(ProfileText("macos") + "audio_device = PRIVATE\n")
	if err := os.WriteFile(path, conf, 0600); err != nil {
		t.Fatal(err)
	}
	if got := inspectSettings(d); got != (Diagnostics{Readable: true, Controller: "on", Audio: "on", Driver: "virtualhid", Sink: "empty"}) {
		t.Fatal(got)
	}
	entries, _ := os.ReadDir(d)
	check, _ := os.ReadFile(path)
	if len(entries) != 1 || string(check) != string(conf) {
		t.Fatal("diagnosis changed local files")
	}
	if err := os.WriteFile(path, make([]byte, maxConfig+1), 0600); err != nil {
		t.Fatal(err)
	}
	if inspectSettings(d).Readable {
		t.Fatal("accepted oversized settings")
	}
	if err := os.Remove(path); err != nil {
		t.Fatal(err)
	}
	outside := filepath.Join(t.TempDir(), "target")
	if err := os.WriteFile(outside, conf, 0600); err != nil {
		t.Fatal(err)
	}
	if err := os.Symlink(outside, path); err == nil && inspectSettings(d).Readable {
		t.Fatal("followed symlink")
	}
}
