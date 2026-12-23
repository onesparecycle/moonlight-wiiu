// SPDX-License-Identifier: GPL-3.0-or-later
package main

import (
	"context"
	"errors"
	"fmt"
	"os"
	"os/exec"
	"path/filepath"
	"strconv"
	"strings"
	"time"
)

func native(timeout time.Duration, cmd string, args ...string) (string, error) {
	ctx, cancel := context.WithTimeout(context.Background(), timeout)
	defer cancel()
	b, err := exec.CommandContext(ctx, cmd, args...).Output()
	return strings.TrimSpace(string(b)), err
}

func appPath(dir string) string {
	for _, name := range []string{"Sunshine.app", "sunshine.app"} {
		p := filepath.Join(dir, name)
		if dirExists(p) {
			return p
		}
	}
	return ""
}

func platformInspect(h *localHost) {
	version, _ := native(2*time.Second, "/usr/bin/sw_vers", "-productVersion")
	major, _, _ := strings.Cut(version, ".")
	n, _ := strconv.Atoi(major)
	h.Version = version
	h.Supported = h.Arch == "arm64" && n >= 15
	if !h.Supported {
		h.Reason = "Use the Apple silicon build on macOS 15 or newer."
	}
	h.Profile = "macos"
	h.Sunshine = appPath("/Applications") != "" || present("/opt/homebrew/bin/sunshine")
	h.Broker = dirExists("/Applications/VirtualHIDBroker.app")
	if home, err := os.UserHomeDir(); err == nil && filepath.IsAbs(home) {
		h.dir = filepath.Join(home, ".config", "sunshine")
		h.Sunshine = h.Sunshine || appPath(filepath.Join(home, "Applications")) != ""
	}
	_, e := native(2*time.Second, "/usr/bin/pgrep", "-ix", "sunshine")
	h.Running = e == nil
	var exit *exec.ExitError
	h.checked = h.Running || (errors.As(e, &exit) && exit.ExitCode() == 1)
}

func markDownload(path string) error {
	_, e := native(10*time.Second, "/usr/bin/xattr", "-w", "com.apple.quarantine", fmt.Sprintf("0081;%x;WarpU;", time.Now().Unix()), path)
	return e
}

func finder(path string) error {
	if _, e := native(15*time.Second, "/usr/bin/open", path); e != nil {
		return errors.New("macOS did not open the item. Check the system prompt and the manual guide.")
	}
	return nil
}

func launchPackage(path, action string) (string, error) {
	if action == "broker" {
		if err := finder(path); err != nil {
			return "", err
		}
		return "Verified the broker disk image and requested Finder. Review Install libvirtualhid.command before running it. It requires administrator approval. Check permissions and licensing after installation.", nil
	}
	// Attach read-only. Only copy a signed, Gatekeeper-approved app from this
	// pinned volume. Never replace an existing bundle or request privilege.
	mount, e := os.MkdirTemp("", "warpu-dmg-*")
	if e != nil {
		return "", errors.New("Could not prepare a disk image mount point.")
	}
	defer os.Remove(mount)
	_, e = native(90*time.Second, "/usr/bin/hdiutil", "attach", "-readonly", "-nobrowse", "-mountpoint", mount, path)
	if e != nil {
		return "", errors.New("Could not mount the verified image. Check Downloads and the system prompts.")
	}
	mounted := true
	defer func() {
		if mounted {
			native(20*time.Second, "/usr/bin/hdiutil", "detach", mount)
		}
	}()
	source := appPath(mount)
	if source == "" {
		return "", errors.New("The disk layout changed. Use the manual install guide.")
	}
	verify := func(app string) bool {
		if _, e := native(45*time.Second, "/usr/bin/codesign", "--verify", "--deep", "--strict", app); e != nil {
			return false
		}
		_, e := native(60*time.Second, "/usr/sbin/spctl", "--assess", "--type", "execute", app)
		return e == nil
	}
	if !verify(source) {
		return "", errors.New("macOS could not verify the Sunshine app. Stop here and check the publisher. Keep Gatekeeper enabled.")
	}
	stage, e := os.MkdirTemp("/Applications", ".warpu-*")
	if e != nil {
		// Detach first, then let Finder handle drag-and-drop with native prompts.
		if _, e := native(20*time.Second, "/usr/bin/hdiutil", "detach", mount); e != nil {
			return "", errors.New("Eject the Sunshine image in Finder, then reopen it from Downloads.")
		}
		mounted = false
		if err := finder(path); err != nil {
			return "", err
		}
		return "Finder needs your permission. Drag Sunshine to Applications, approve the system prompt and eject the disk image.", nil
	}
	defer os.RemoveAll(stage)
	tmp := filepath.Join(stage, "Sunshine.app")
	if _, e := native(90*time.Second, "/usr/bin/ditto", source, tmp); e != nil {
		return "", errors.New("Could not copy the bundle. Check Applications permissions and free space.")
	}
	if markDownload(tmp) != nil || !verify(tmp) {
		return "", errors.New("Could not validate the copied app. No app was installed.")
	}
	if appPath("/Applications") != "" || os.Rename(tmp, "/Applications/Sunshine.app") != nil {
		return "", errors.New("Cannot install into Applications. Check for an existing copy and avoid replacing it.")
	}
	return "Sunshine was verified and copied to Applications. Launch it and approve the macOS screen, system audio and local network requests.", nil
}

func platformOpen(h localHost, action string) (string, error) {
	app := appPath("/Applications")
	message := "Requested Sunshine. Allow screen, system sound and local network access, then check again."
	if action == "gamepad" {
		app = "/Applications/VirtualHIDControl.app"
		message = "Check permissions, license and one test controller in Virtual HID Control. Remove the test controller when done."
	}
	if !dirExists(app) {
		return "", errors.New("The app was not found in Applications. Check its installation first.")
	}
	if err := finder(app); err != nil {
		return "", err
	}
	return message, nil
}

func launch(url string) error { return finder(url) }
func browserError() {
	native(60*time.Second, "/usr/bin/osascript", "-e", `display alert "WarpU Setup" message "Cannot open a local setup page. Check your default browser and reopen WarpU Setup."`)
}
