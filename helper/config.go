// SPDX-License-Identifier: GPL-3.0-or-later
package main

import (
	"bytes"
	"embed"
	"encoding/json"
	"errors"
	"io"
	"os"
	"path/filepath"
	"strings"
	"unicode/utf8"
)

//go:embed presets/*.conf
var profiles embed.FS

func ProfileText(profile string) string {
	switch profile {
	case "macos", "windows-amd", "windows-intel", "windows-nvidia":
		body, err := profiles.ReadFile("presets/" + profile + ".conf")
		if err != nil {
			return ""
		}
		text := strings.TrimSpace(string(body)) + "\n"
		if profile == "macos" {
			// A named sink captures that input instead of the system mix.
			text += "audio_sink =\n"
		} else {
			text += "controller = enabled\ngamepad = x360\nstream_audio = enabled\n"
		}
		return text
	}
	return ""
}

func saveUnique(dir, pattern string, data []byte) (string, error) {
	f, e := os.CreateTemp(dir, pattern)
	if e != nil {
		return "", e
	}
	_, err := f.Write(data)
	if err == nil {
		err = f.Sync()
	}
	if e = f.Close(); err == nil {
		err = e
	}
	if err != nil {
		os.Remove(f.Name())
		return "", err
	}
	return filepath.Base(f.Name()), nil
}

const maxConfig = 1024 * 1024

var malformed = errors.New("Unusual or duplicate settings. Keep the existing file and choose Export for a manual merge.")
var protected = errors.New("Cannot safely update the default config here. Use Export and enter the values in Sunshine. Do not elevate the helper.")

// Only simple key=value configs are rewritten. Avoid parsing multiline
// commands (including potentially ambiguous brackets) or undocumented syntax.
func mergeConfig(old []byte, fragment string) ([]byte, error) {
	if len(old) > maxConfig || bytes.IndexByte(old, 0) >= 0 || !utf8.Valid(old) || strings.TrimSpace(fragment) == "" {
		return nil, malformed
	}
	data := string(old)
	bom := ""
	if strings.HasPrefix(data, "\ufeff") {
		bom = "\ufeff"
		data = strings.TrimPrefix(data, bom)
	}
	sep := "\n"
	if strings.Contains(data, "\r\n") {
		sep = "\r\n"
		data = strings.ReplaceAll(data, sep, "\n")
		if strings.Contains(strings.ReplaceAll(string(old), "\r\n", ""), "\n") {
			return nil, malformed
		}
	}
	if strings.Contains(data, "\r") {
		return nil, malformed
	}
	values := map[string]string{}
	var keys []string
	for _, line := range strings.Split(fragment, "\n") {
		if strings.HasPrefix(line, "#") || line == "" {
			continue
		}
		k, v, ok := strings.Cut(line, "=")
		if !ok {
			return nil, malformed
		}
		k = strings.TrimSpace(k)
		keys = append(keys, k)
		values[k] = strings.TrimSpace(v)
	}
	if len(keys) == 0 {
		return nil, malformed
	}
	seen := map[string]bool{}
	lines := strings.Split(strings.TrimSuffix(data, "\n"), "\n")
	if data == "" {
		lines = nil
	}
	for i, s := range lines {
		a, comment, has := strings.Cut(s, "#")
		if strings.TrimSpace(a) == "" {
			continue
		}
		key, value, ok := strings.Cut(a, "=")
		k := strings.ToLower(strings.TrimSpace(key))
		plain := strings.TrimSpace(value)
		// Windows device IDs often contain braces. Only a value that starts
		// with '[' opens a potential multiline list in Sunshine.
		list := strings.HasPrefix(plain, "[")
		if !ok || k == "" || strings.ContainsAny(k, " \t[]{}") || (list && !json.Valid([]byte(plain))) || strings.HasSuffix(plain, "\\") {
			return nil, malformed
		}
		if _, ok = values[k]; !ok {
			continue
		}
		if seen[k] || strings.TrimSpace(key) != k {
			return nil, malformed
		}
		seen[k] = true
		if values[k] == "" {
			// A trailing comment can be mistaken for a nonempty audio sink.
			lines[i] = k + " ="
			if has {
				lines[i] = "#" + comment + sep + lines[i]
			}
			continue
		}
		if plain == values[k] {
			continue
		}
		lines[i] = strings.TrimRight(k+" = "+values[k], " ")
		if has {
			lines[i] += "  #" + comment
		}
	}
	for _, k := range keys {
		if !seen[k] {
			lines = append(lines, strings.TrimRight(k+" = "+values[k], " "))
		}
	}
	return []byte(bom + strings.Join(lines, sep) + sep), nil
}

func readConfig(path string) ([]byte, error) {
	if !regular(path) {
		return nil, protected
	}
	f, e := os.Open(path)
	if e != nil {
		return nil, protected
	}
	defer f.Close()
	b, e := io.ReadAll(io.LimitReader(f, maxConfig+1))
	if e != nil || len(b) > maxConfig {
		return nil, protected
	}
	return b, nil
}

func applyConfig(dir, fragment string, stopped func() bool) (string, error) {
	if !dirExists(dir) {
		return "", protected
	}
	path := filepath.Join(dir, "sunshine.conf")
	old, e := readConfig(path)
	if e != nil {
		return "", e
	}
	next, e := mergeConfig(old, fragment)
	if e != nil {
		return "", e
	}
	if bytes.Equal(next, old) {
		return "These settings already match. No file was changed.", nil
	}
	stage, e := saveUnique(dir, ".warpU-stage-*", next)
	if e != nil {
		return "", protected
	}
	temp := filepath.Join(dir, stage)
	defer os.Remove(temp)
	backup, e := saveUnique(dir, "sunshine.conf.warpu-*.bak", old)
	if e != nil {
		return "", protected
	}
	isStopped := stopped()
	latest, e := readConfig(path)
	if e != nil || !bytes.Equal(old, latest) || !isStopped {
		return "", errors.New("Sunshine restarted or the config changed. No settings were applied. Close other editors and retry.")
	}
	if os.Rename(temp, path) != nil {
		return "", protected
	}
	return "Settings applied. Backup beside sunshine.conf: " + backup + ". Start Sunshine again.", nil
}
