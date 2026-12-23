// SPDX-License-Identifier: GPL-3.0-or-later
package main

import (
	"context"
	"errors"
	"net"
	"os"
	"path/filepath"
	"runtime"
	"time"
)

// All strings returned to the local UI are either constants or coarse status.
// Do not expose paths, OS errors, command output, config bytes or credentials.
type Host struct {
	Settings  Diagnostics `json:"settings"`
	Process   string      `json:"process"`
	OS        string      `json:"os"`
	Arch      string      `json:"arch"`
	Version   string      `json:"version"`
	Supported bool        `json:"supported"`
	Legacy    bool        `json:"legacy"`
	Sunshine  bool        `json:"sunshine"`
	Running   bool        `json:"running"`
	Web       bool        `json:"web"`
	Config    bool        `json:"config"`
	Broker    bool        `json:"broker"`
	Driver    bool        `json:"driver"`
	Vigem     bool        `json:"vigem"`
	Profile   string      `json:"profile"`
	Reason    string      `json:"reason"`
}

type localHost struct {
	Host
	dir string
	// A failed process check must never be treated as permission to edit files.
	checked bool
}

func present(path string) bool { _, err := os.Stat(path); return err == nil }
func regular(path string) bool {
	s, err := os.Lstat(path)
	return err == nil && s.Mode().IsRegular()
}

func dirExists(path string) bool {
	s, err := os.Lstat(path)
	return err == nil && s.IsDir()
}

func inspect() localHost {
	h := localHost{Host: Host{OS: runtime.GOOS, Arch: runtime.GOARCH}}
	platformInspect(&h)
	if h.checked {
		h.Process = "stopped"
		if h.Running {
			h.Process = "running"
		}
	}
	if h.dir != "" {
		h.Config = regular(filepath.Join(h.dir, "sunshine.conf"))
	}
	// This is a reachability indicator only. Do not fetch a page, accept a
	// certificate, send a PIN or try to log into another local service.
	c, err := net.DialTimeout("tcp", "127.0.0.1:47990", 220*time.Millisecond)
	if err == nil {
		c.Close()
		h.Web = true
		h.Running = true
	}
	return h
}

func Inspect() Host {
	h := inspect()
	if h.Config {
		h.Settings = inspectSettings(h.dir)
	}
	return h.Host
}

func downloads() (string, error) {
	home, e := os.UserHomeDir()
	if e != nil || !filepath.IsAbs(home) {
		return "", errors.New("Could not locate your home folder.")
	}
	dir := filepath.Join(home, "Downloads")
	if !dirExists(dir) {
		return "", errors.New("A local Downloads folder is needed. Use the manual links if it has moved.")
	}
	return dir, nil
}

func Execute(action, profile string) (string, error) {
	h := inspect()
	switch action {
	case "install", "broker", "driver":
		pin, err := choose(h, action)
		if err != nil {
			return "", err
		}
		dir, err := downloads()
		if err != nil {
			return "", err
		}
		ctx, cancel := context.WithTimeout(context.Background(), 8*time.Minute)
		defer cancel()
		path, err := fetch(ctx, downloadClient(), dir, pin)
		if err != nil {
			return "", err
		}
		return launchPackage(path, action)
	case "start", "gamepad":
		return platformOpen(h, action)
	case "export", "apply":
		fragment := ProfileText(profile)
		if fragment == "" || (h.OS == "darwin") != (profile == "macos") || (h.OS != "darwin" && h.OS != "windows") {
			return "", errors.New("Choose a profile for this computer.")
		}
		if action == "export" {
			dir, err := downloads()
			if err != nil {
				return "", err
			}
			name, err := saveUnique(dir, "WarpU-"+profile+"-*.conf", []byte(fragment))
			if err != nil {
				return "", errors.New("Cannot save the profile. Check free space and access to Downloads.")
			}
			return "Saved " + name + " in Downloads. Copy the settings into Sunshine. Keep your existing configuration file.", nil
		}
		if err := canApply(h); err != nil {
			return "", err
		}
		return applyConfig(h.dir, fragment, func() bool { return canApply(inspect()) == nil })
	default:
		return "", errors.New("Unknown setup step.")
	}
}

func canApply(h localHost) error {
	switch {
	case !h.Supported:
		return errors.New("Choose Export for this OS.")
	case h.Running:
		return errors.New("Stop Sunshine first. On Windows stop the Sunshine service, then retry.")
	case !h.checked:
		return errors.New("Cannot verify that Sunshine stopped. Use Export instead.")
	case !h.Sunshine || !h.Config || h.dir == "":
		return errors.New("Launch Sunshine once and save settings in its web UI. For a custom location use Export.")
	}
	return nil
}

func choose(h localHost, action string) (asset, error) {
	if !h.Supported {
		return asset{}, errors.New("Use the manual guide for this host.")
	}
	switch action {
	case "install":
		if h.Sunshine || h.Config || h.Running {
			return asset{}, errors.New("An existing setup or active host was detected. Back up your settings and use the manual upgrade guide.")
		}
		if h.OS == "darwin" {
			return macSun, nil
		}
		if h.OS == "windows" {
			if h.Legacy {
				return winLegacy, nil
			}
			return winSun, nil
		}
	case "broker":
		if h.OS == "darwin" {
			if h.Broker {
				return asset{}, errors.New("Virtual HID Broker is already present. Check its permissions and license.")
			}
			return macHID, nil
		}
	case "driver":
		if h.OS == "windows" && !h.Legacy {
			if h.Driver {
				return asset{}, errors.New("Virtual HID Driver is already present. Check its status in Sunshine.")
			}
			return winHID, nil
		}
	}
	return asset{}, errors.New("This package is unavailable for this OS.")
}
