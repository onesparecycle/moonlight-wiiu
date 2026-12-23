// SPDX-License-Identifier: GPL-3.0-or-later
package main

import (
	"bytes"
	"context"
	"crypto/sha256"
	"encoding/hex"
	"encoding/json"
	"errors"
	"io"
	"net/http"
	"net/url"
	"os"
	"path/filepath"
	"runtime"
	"strings"
	"testing"
)

func TestReleaseSelection(t *testing.T) {
	for _, tc := range []struct {
		osName         string
		legacy         bool
		install, extra asset
		step           string
	}{
		{"windows", false, winSun, winHID, "driver"},
		{"windows", true, winLegacy, asset{}, "driver"},
		{"darwin", false, macSun, macHID, "broker"},
	} {
		h := localHost{Host: Host{OS: tc.osName, Supported: true, Legacy: tc.legacy}}
		pin, err := choose(h, "install")
		if err != nil || pin != tc.install {
			t.Fatal(tc, pin, err)
		}
		extra, e := choose(h, tc.step)
		if (e != nil) != tc.legacy || extra != tc.extra {
			t.Fatal(tc, extra, e)
		}
		h.Broker = true
		h.Driver = true
		if _, e := choose(h, tc.step); e == nil {
			t.Fatal("overwrote a driver")
		}
		if _, e := choose(h, "other"); e == nil {
			t.Fatal("unknown action")
		}
		for _, field := range []*bool{&h.Running, &h.Sunshine, &h.Config} {
			*field = true
			if _, e := choose(h, "install"); e == nil {
				t.Fatal("overwrote an installation")
			}
			*field = false
		}
		h.Supported = false
		if _, e := choose(h, "install"); e == nil {
			t.Fatal("wrong platform")
		}
	}
	for _, a := range []asset{winSun, winLegacy, winHID, macSun, macHID} {
		if !strings.HasPrefix(a.url(), "https://github.com/") || filepath.Base(a.file) != a.file || a.size < 1 || len(a.digest) != 64 {
			t.Fatal(a)
		}
		if _, e := hex.DecodeString(a.digest); e != nil {
			t.Fatal(e)
		}
	}
}

func TestProfileSelection(t *testing.T) {
	for _, p := range []string{"windows-amd", "windows-intel", "windows-nvidia", "macos"} {
		text := ProfileText(p)
		for _, want := range []string{"controller = enabled", "stream_audio = enabled", "gamepad = ", "encoder = "} {
			if !strings.Contains(text, want) {
				t.Fatalf("%s missing %s", p, want)
			}
		}
		b, e := os.ReadFile("../server/profiles/" + p + ".conf")
		if e == nil && !strings.HasPrefix(text, strings.TrimSpace(string(b))+"\n") {
			t.Fatal("preset and guide diverged", p)
		}
	}
	for _, p := range []string{"", "windows", "../../go.mod", "MACOS", "macos\x00"} {
		if ProfileText(p) != "" {
			t.Fatal("accepted custom profile")
		}
	}
}
func TestSummaryPrivacy(t *testing.T) {
	h := localHost{dir: "secretpath", checked: true}
	b, e := json.Marshal(h)
	if e != nil || bytes.Contains(b, []byte("secretpath")) || bytes.Contains(b, []byte("checked")) {
		t.Fatal("unexpected data in Host")
	}
	if _, err := Execute("invalid", ""); err == nil {
		t.Fatal("unknown action accepted")
	}
}

type fakeTransport func(*http.Request) (*http.Response, error)

func (f fakeTransport) RoundTrip(req *http.Request) (*http.Response, error) { return f(req) }

func TestDownload(t *testing.T) {
	sample := []byte("a verified fixture")
	sum := sha256.Sum256(sample)
	pin := winSun
	pin.digest = hex.EncodeToString(sum[:])
	pin.size = int64(len(sample))
	for _, tc := range []struct {
		name, body string
		status     int
		length     int64
		ok         bool
	}{
		{"valid", string(sample), 200, pin.size, true},
		{"chunked", string(sample), 200, -1, true},
		{"short", string(sample[1:]), 200, -1, false},
		{"wrong length", string(sample), 200, 0, false},
		{"tampered", "b" + string(sample[1:]), 200, pin.size, false},
		{"overflow", string(sample) + "x", 200, -1, false},
		{"error", string(sample), 500, pin.size, false},
		{"broken", "", 0, 0, false},
	} {
		t.Run(tc.name, func(t *testing.T) {
			dir := t.TempDir()
			c := downloadClient()
			c.Transport = fakeTransport(func(req *http.Request) (*http.Response, error) {
				if req.URL.String() != pin.url() || req.Method != "GET" || req.Header.Get("Authorization") != "" {
					t.Fatal("unexpected request")
				}
				if tc.status == 0 {
					return nil, errors.New("private output")
				}
				return &http.Response{StatusCode: tc.status, Body: io.NopCloser(strings.NewReader(tc.body)), ContentLength: tc.length}, nil
			})
			p, e := fetch(context.Background(), c, dir, pin)
			if (e == nil) != tc.ok {
				t.Fatal(p, e)
			}
			if e != nil {
				if strings.Contains(e.Error(), "private") || strings.Contains(e.Error(), dir) {
					t.Fatal("private error")
				}
				entries, e := os.ReadDir(dir)
				if e != nil || len(entries) != 0 {
					t.Fatal("download residue")
				}
			} else {
				data, e := os.ReadFile(p)
				if e != nil || !bytes.Equal(data, sample) || filepath.Base(p) != pin.file {
					t.Fatal("missing verified file")
				}
			}
		})
	}
}

func TestReleaseRedirects(t *testing.T) {
	for _, s := range []string{"http://github.com/", "https://github.com.invalid/", "https://other.invalid@github.com", "https://github.com:8080/", "https://127.0.0.1/", "file:///tmp/file", "https://github.com/", "https://release-assets.githubusercontent.com/"} {
		u, _ := url.Parse(s)
		allowed := s == "https://github.com/" || s == "https://release-assets.githubusercontent.com/"
		if (redirects(&http.Request{URL: u}, nil) == nil) != allowed {
			t.Fatal(s)
		}
		if redirects(&http.Request{URL: u}, make([]*http.Request, 6)) == nil {
			t.Fatal("redirect loop")
		}
	}
}

func TestMerge(t *testing.T) {
	for _, eol := range []string{"\r\n", "\n"} {
		src := "\ufeff# old" + eol + "encoder = auto   # test" + eol + "custom = D:\\Private\\α" + eol + "audio_sink = saved" + eol
		updated, e := mergeConfig([]byte(src), ProfileText("macos"))
		if e != nil {
			t.Fatal(e)
		}
		want := strings.Replace(src, "encoder = auto   #", "encoder = videotoolbox  #", 1)
		want = strings.Replace(want, "audio_sink = saved", "audio_sink =", 1)
		if !bytes.HasPrefix(updated, []byte(want)) || strings.Count(string(updated), "encoder =") != 1 {
			t.Fatal(string(updated))
		}
		second, e := mergeConfig(updated, ProfileText("macos"))
		if e != nil || !bytes.Equal(second, updated) {
			t.Fatal("non-idempotent")
		}
	}
	for _, bad := range []string{"a=1\r\nb=2\n", "foo\x00", "x=\xff", "encoder=a\nencoder=b", "ENCODER=bad", "bad", "cmd=[\nx=1\n]", "cmd=value\\", strings.Repeat("x", maxConfig+1)} {
		if _, e := mergeConfig([]byte(bad), ProfileText("macos")); e == nil {
			t.Fatal("unexpected config accepted")
		}
	}
}

func TestBackupAndApply(t *testing.T) {
	d := t.TempDir()
	path := filepath.Join(d, "sunshine.conf")
	old := "encoder = auto\npaths = saved\naudio_sink = default_windows\n"
	save := func(s string) {
		if e := os.WriteFile(path, []byte(s), 0600); e != nil {
			t.Fatal(e)
		}
	}
	save(old)
	h := localHost{Host: Host{Config: true, Sunshine: true, Supported: true}, checked: true, dir: d}
	if canApply(h) != nil {
		t.Fatal("ready")
	}
	for _, p := range []*bool{&h.Config, &h.Sunshine, &h.Supported, &h.checked, &h.Running} {
		*p = !*p
		if canApply(h) == nil {
			t.Fatal("unsafe apply")
		}
		*p = !*p
	}
	fragment := ProfileText("windows-intel")
	for _, fn := range []func() bool{func() bool { return false }, func() bool { save("another = change"); return true }} {
		if _, e := applyConfig(d, fragment, fn); e == nil {
			t.Fatal("unexpected write")
		}
		if b, _ := os.ReadFile(path); bytes.Contains(b, []byte("quicksync")) {
			t.Fatal("replaced a changing config")
		}
		save(old)
	}
	for i := 0; i < 2; i++ {
		if _, e := applyConfig(d, fragment, func() bool { return true }); e != nil {
			t.Fatal(e)
		}
	}
	if b, _ := os.ReadFile(path); !bytes.Contains(b, []byte("quicksync")) || !bytes.Contains(b, []byte("paths = saved")) || !bytes.Contains(b, []byte("audio_sink = default_windows")) {
		t.Fatal("bad merge")
	}
	backups, _ := filepath.Glob(path + ".warpu-*.bak")
	if len(backups) != 3 {
		t.Fatal("expected unique backups and no-op on second run")
	}
	for _, p := range backups {
		b, e := os.ReadFile(p)
		if e != nil || string(b) != old {
			t.Fatal("wrong backup")
		}
		s, _ := os.Stat(p)
		if runtime.GOOS != "windows" && s.Mode().Perm()&0077 != 0 {
			t.Fatal("backup permission")
		}
	}
	if runtime.GOOS != "windows" {
		if e := os.Remove(path); e != nil {
			t.Fatal(e)
		}
		if e := os.Symlink(backups[0], path); e != nil {
			t.Fatal(e)
		}
		if _, e := applyConfig(d, fragment, func() bool { return true }); e == nil {
			t.Fatal("followed config symlink")
		}
	}
}

func TestLocalMessage(t *testing.T) {
	for _, tc := range []struct{ text, must string }{
		{"Saved WarpU-macos-9182.conf in Downloads. Copy the settings into Sunshine. Keep your existing configuration file.", "WarpU-macos-9182.conf"},
		{"Settings applied. Backup beside sunshine.conf: sunshine.conf.warpu-456.bak. Start Sunshine again.", "sunshine.conf.warpu-456.bak"},
		{protected.Error(), "Экспортируйте"},
		{malformed.Error(), "Настройки"},
		{"During a Direct stream, select the virtual controller, open Properties and test both sticks.", "стика"},
		{"Could not copy the bundle. Check Applications permissions and free space.", "Программы"},
	} {
		ru := LocalMessage(tc.text)
		if ru == tc.text || !strings.Contains(ru, tc.must) {
			t.Fatal(ru)
		}
	}
}

func TestDeviceIDsAndSystemMix(t *testing.T) {
	src := []byte("output_name = {00000000-0000-0000-0000-000000000001}\r\nprep_cmd = []\r\naudio_sink = headset # old device\r\n")
	for _, profile := range []string{"windows-intel", "macos"} {
		changed, e := mergeConfig(src, ProfileText(profile))
		if e != nil || !bytes.Contains(changed, []byte("output_name = {00000000-0000-0000-0000-000000000001}\r\nprep_cmd = []")) {
			t.Fatal(e)
		}
		if profile == "macos" && !bytes.Contains(changed, []byte("# old device\r\naudio_sink =\r\n")) {
			t.Fatal("Mac system tap must have an empty sink")
		}
		if profile == "windows-intel" && !bytes.HasPrefix(changed, src) {
			t.Fatal("overrode a Windows device")
		}
		twice, e := mergeConfig(changed, ProfileText(profile))
		if e != nil || !bytes.Equal(changed, twice) {
			t.Fatal("profile not idempotent")
		}
	}
}
