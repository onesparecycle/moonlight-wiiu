// SPDX-License-Identifier: GPL-3.0-or-later
//go:build !windows && !darwin

package main

import "errors"

func platformInspect(h *localHost) {
	h.Reason = "The installer is for Windows x64 or an Apple silicon Mac."
}
func markDownload(string) error                      { return nil }
func launchPackage(string, string) (string, error)   { return "", errors.New("Unsupported OS.") }
func platformOpen(localHost, string) (string, error) { return "", errors.New("Unsupported OS.") }

func launch(string) error { return errors.New("Unsupported OS.") }
func browserError()       {}
