// SPDX-License-Identifier: GPL-3.0-or-later
// WarpU Setup uses the system browser as a local, single-session view.
// No native operation can be requested by URL navigation or by an HTML form.
package main

import (
	"context"
	"crypto/rand"
	"crypto/subtle"
	"embed"
	"encoding/base64"
	"encoding/json"
	"fmt"
	"io"
	"log"
	"net"
	"net/http"
	"os"

	"path/filepath"
	"runtime"
	"sync/atomic"
	"time"
)

//go:embed ui.html ui.css ui.js doctor.js icon.png
var assets embed.FS

type wizard struct {
	host, token string
	inspect     func() Host
	execute     func(string, string) (string, error)
	stop        func()
	idle        atomic.Int64
	busy        atomic.Bool
}
type command struct {
	Action  string `json:"action"`
	Lang    string `json:"lang"`
	Profile string `json:"profile"`
}

func (s *wizard) ServeHTTP(w http.ResponseWriter, r *http.Request) {
	h := w.Header()
	h.Set("Content-Security-Policy", "default-src 'none'; script-src 'self'; style-src 'self'; img-src 'self'; connect-src 'self'; frame-ancestors 'none'; object-src 'none'; base-uri 'none'; form-action 'none'")
	h.Set("Cache-Control", "no-store")
	h.Set("Referrer-Policy", "no-referrer")
	h.Set("X-Content-Type-Options", "nosniff")
	h.Set("X-Frame-Options", "DENY")
	h.Set("Cross-Origin-Resource-Policy", "same-origin")
	if r.Host != s.host || r.URL.RawQuery != "" {
		http.Error(w, "Invalid address", 403)
		return
	}
	if r.Method == "GET" {
		name := map[string]string{"/": "ui.html", "/ui.js": "ui.js", "/doctor.js": "doctor.js", "/ui.css": "ui.css", "/icon.png": "icon.png"}[r.URL.Path]
		if name == "" {
			http.NotFound(w, r)
			return
		}
		data, err := assets.ReadFile(name)
		if err != nil {
			http.Error(w, "Resource missing", 500)
			return
		}
		h.Set("Content-Type", map[string]string{".js": "text/javascript; charset=utf-8", ".html": "text/html; charset=utf-8", ".css": "text/css; charset=utf-8", ".png": "image/png"}[filepath.Ext(name)])
		w.Write(data)
		return
	}
	if r.Method != "POST" || r.URL.Path != "/session" || r.Header.Get("Origin") != "http://"+s.host ||
		r.Header.Get("Content-Type") != "application/json" || subtle.ConstantTimeCompare([]byte(r.Header.Get("X-WarpU")), []byte(s.token)) != 1 {
		http.Error(w, "Restart WarpU Setup", 403)
		return
	}
	var c command
	dec := json.NewDecoder(http.MaxBytesReader(w, r.Body, 1024))
	dec.DisallowUnknownFields()
	if dec.Decode(&c) != nil || dec.Decode(new(any)) != io.EOF {
		http.Error(w, "Invalid request", 400)
		return
	}
	if !s.busy.CompareAndSwap(false, true) {
		http.Error(w, "Action in progress", 409)
		return
	}
	defer s.busy.Store(false)
	defer func() { s.idle.Store(time.Now().Unix()) }()
	h.Set("Content-Type", "application/json")
	out := json.NewEncoder(w)
	localize := func(text string) string {
		if c.Lang == "ru" {
			return LocalMessage(text)
		}
		return text
	}
	switch c.Action {
	case "close":
		out.Encode(map[string]bool{"closed": true})
		s.stop()
	case "inspect":
		info := s.inspect()
		info.Reason = localize(info.Reason)
		profiles := map[string]string{}
		for _, key := range []string{"macos", "windows-amd", "windows-intel", "windows-nvidia"} {
			if fragment := ProfileText(key); fragment != "" {
				profiles[key] = fragment
			}
		}
		out.Encode(map[string]any{"host": info, "profiles": profiles, "ips": localIPs()})
	case "apply", "export", "install", "driver", "broker", "gamepad", "start":
		if c.Action == "apply" || c.Action == "export" {
			if c.Profile != "macos" && c.Profile != "windows-amd" && c.Profile != "windows-nvidia" && c.Profile != "windows-intel" {
				http.Error(w, "Select a profile", 400)
				return
			}
			if (runtime.GOOS == "darwin" && c.Profile != "macos") || (runtime.GOOS == "windows" && c.Profile == "macos") {
				http.Error(w, "Invalid platform", 400)
				return
			}
		} else if c.Profile != "" {
			http.Error(w, "Unexpected profile", 400)
			return
		}
		message, err := s.execute(c.Action, c.Profile)
		if err != nil {
			out.Encode(map[string]string{"error": localize(err.Error())})
			return
		}
		out.Encode(map[string]string{"message": localize(message)})
	default:
		http.Error(w, "Unknown command", 400)
	}
}

// Shown only to the local user. Exclude public, loopback and link-local addresses.
func localIPs() []string {
	values := []string{}
	addrs, _ := net.InterfaceAddrs()
	for _, addr := range addrs {
		if network, ok := addr.(*net.IPNet); ok && network.IP.To4() != nil && network.IP.IsPrivate() {
			values = append(values, network.IP.String())
		}
	}
	return values
}
func main() {
	if runtime.GOOS != "windows" && runtime.GOOS != "darwin" {
		fmt.Fprintln(os.Stderr, "Use WarpU Setup on Windows or macOS.")
		return
	}
	l, err := net.Listen("tcp4", "127.0.0.1:0")
	if err != nil {
		return
	}
	defer l.Close()
	buf := make([]byte, 32)
	if _, err = rand.Read(buf); err != nil {
		return
	}
	done, cancel := context.WithCancel(context.Background())
	defer cancel()
	s := &wizard{host: l.Addr().String(), token: base64.RawURLEncoding.EncodeToString(buf), inspect: Inspect, execute: Execute, stop: cancel}
	s.idle.Store(time.Now().Unix())
	server := http.Server{Handler: s, ReadHeaderTimeout: 5 * time.Second, ReadTimeout: 10 * time.Second, IdleTimeout: 30 * time.Second, MaxHeaderBytes: 8192, ErrorLog: log.New(io.Discard, "", 0)}
	go func() { _ = server.Serve(l); cancel() }()
	url := "http://" + s.host + "/#" + s.token
	if err = launch(url); err != nil {
		browserError()
		return
	}
	timer := time.NewTicker(5 * time.Second)
	defer timer.Stop()
	for {
		select {
		case <-timer.C:
			if !s.busy.Load() && time.Now().Unix()-s.idle.Load() > 1800 {
				cancel()
			}
		case <-done.Done():
			ctx, stop := context.WithTimeout(context.Background(), 3*time.Second)
			defer stop()
			_ = server.Shutdown(ctx)
			return
		}
	}
}
