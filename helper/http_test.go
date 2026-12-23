// SPDX-License-Identifier: GPL-3.0-or-later
package main

import (
	"fmt"
	"net/http"
	"net/http/httptest"
	"os"
	"strings"
	"testing"
	"time"
)

func TestLocalBoundary(t *testing.T) {
	entered := 0
	s := wizard{host: "127.0.0.1:38001", token: "test-session", execute: func(a, p string) (string, error) { entered++; return "ok", nil }, inspect: func() Host { return Host{} }, stop: func() {}}
	const origin = "http://127.0.0.1:38001"
	for _, tc := range []struct {
		host, source, token, content, body string
		status                             int
	}{
		{s.host, origin, s.token, "application/json", `{"action":"inspect"}`, 200},
		{"localhost", origin, s.token, "application/json", `{"action":"install"}`, 403},
		{s.host, origin, "", "application/json", `{"action":"install"}`, 403},
		{s.host, "https://example.org", s.token, "application/json", `{"action":"install"}`, 403},
		{s.host, origin, s.token, "text/plain", `{"action":"install"}`, 403},
		{s.host, origin, s.token, "application/json", `{"action":"install","profile":"abc"}`, 400},
		{s.host, origin, s.token, "application/json", `{"action":"apply","profile":"unknown"}`, 400},
		{s.host, origin, s.token, "application/json", `{"action":"install","url":"other"}`, 400},
		{s.host, origin, s.token, "application/json", `{"action":"install"}{}`, 400},
		{s.host, origin, s.token, "application/json", `{"action":"install"}`, 200},
	} {
		r := httptest.NewRequest("POST", origin+"/session", strings.NewReader(tc.body))
		r.Host = tc.host
		r.Header.Set("Origin", tc.source)
		r.Header.Set("X-WarpU", tc.token)
		r.Header.Set("Content-Type", tc.content)
		w := httptest.NewRecorder()
		s.ServeHTTP(w, r)
		if w.Code != tc.status {
			t.Errorf("%v => %d", tc, w.Code)
		}
	}
	if entered != 1 {
		t.Fatal(entered)
	}
	for _, path := range []string{"/", "/ui.js", "/doctor.js", "/ui.css", "/icon.png", "/session", "/install"} {
		w := httptest.NewRecorder()
		s.ServeHTTP(w, httptest.NewRequest("GET", origin+path, nil))
		if w.Header().Get("Cache-Control") != "no-store" || w.Header().Get("X-Frame-Options") != "DENY" || strings.Contains(w.Body.String(), s.token) {
			t.Fatal(path)
		}
	}
	if entered != 1 {
		t.Fatal(entered)
	}
}

// Only the test binary exposes this fixture. It never runs native actions.
func TestWizardFixture(t *testing.T) {
	kind := os.Getenv("WARPU_FIXTURE")
	if kind == "" {
		t.Skip("controlled by tests/helper/browser.py")
	}
	done := make(chan bool, 1)
	h := Host{OS: "windows", Supported: true, Arch: "amd64", Version: "build 22631"}
	if kind == "mac" {
		h = Host{OS: "darwin", Supported: true, Arch: "arm64", Version: "15.8", Profile: "macos"}
	}
	if kind == "legacy" {
		h.Legacy = true
		h.Version = "build 19045"
	}
	if kind == "active" {
		h.Running = true
		h.Config = true
		h.Sunshine = true
		h.Web = true
		h.Process = "running"
		h.Settings = Diagnostics{Readable: true, Controller: "off", Audio: "off", Driver: "virtualhid"}
	}
	if kind == "unsupported" {
		h.Supported = false
		h.Reason = "Unsupported"
	}
	s := wizard{token: "demo", stop: func() { done <- true }, inspect: func() Host { return h },
		execute: func(action, profile string) (string, error) {
			switch action {
			case "install":
				h.Sunshine = true
				h.Config = true
			case "broker":
				h.Broker = true
			case "driver":
				h.Driver = true
			case "start":
				h.Running = true
				h.Web = true
			case "apply":
				return "", fmt.Errorf("Fixture write protected")
			}
			return "Fixture " + action, nil
		}}
	server := httptest.NewUnstartedServer(http.Handler(&s))
	s.host = server.Listener.Addr().String()
	server.Start()
	defer server.Close()
	fmt.Println(server.URL + "/#demo")
	select {
	case <-done:
	case <-time.After(60 * time.Second):
		t.Fatal("fixture timeout")
	}
}
