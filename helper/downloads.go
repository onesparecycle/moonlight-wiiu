// SPDX-License-Identifier: GPL-3.0-or-later
package main

import (
	"context"
	"crypto/sha256"
	"encoding/hex"
	"errors"
	"io"
	"net/http"
	"os"
	"path/filepath"
	"strings"
	"time"
)

type asset struct {
	repo, tag, file, digest string
	size                    int64
}

func (a asset) url() string {
	return "https://github.com/" + a.repo + "/releases/download/" + a.tag + "/" + a.file
}

const sunRepo = "SunshineStream/Sunshine"
const hidRepo = "LizardByte/libvirtualhid"

// Pinned by release, filename, length and SHA-256. No remote manifest controls
// the executable or destination. See README.md for the update procedure.
var (
	macSun    = asset{sunRepo, "v2026.1222.2918", "Sunshine-macOS-arm64.dmg", "c8dd1d1f73ebad39ad31e68482a2e240ff76cc304b891d6257f266834bf33934", 39479712}
	macHID    = asset{hidRepo, "v2026.1221.331.14", "libvirtualhid-macOS-universal.dmg", "b30753063abf695684f78ba4905037285a1e73f7dcc5167f57d84faa81d02aea", 5112179}
	winSun    = asset{sunRepo, "v2026.914.233613", "Sunshine-Windows-AMD64-installer.msi", "1d7fed8beecd5889dc7ff14cf9f42d6d38f37c3066c13c6c2a5f4e91847e0ccf", 33710080}
	winLegacy = asset{sunRepo, "v2025.924.154138", "Sunshine-Windows-AMD64-installer.exe", "51b62bb830fd2a4dd4aeb1caf418876b0a2c1ebf38d33d8a4294521f61516c13", 16788961}
	winHID    = asset{hidRepo, "v2026.914.1218.10", "libvirtualhid-Windows-AMD64-driver-installer.msi", "bc31539a41f71939c13decb171ccbd4306fae1fed63273434a4f5ceccaf3e71c", 2772992}
)

func redirects(req *http.Request, via []*http.Request) error {
	u := req.URL
	if len(via) < 6 && u.Scheme == "https" && u.User == nil && u.Port() == "" {
		switch strings.ToLower(u.Host) {
		case "github.com", "release-assets.githubusercontent.com", "objects.githubusercontent.com":
			return nil
		}
	}
	return errors.New("Unexpected release redirect.")
}

func downloadClient() *http.Client {
	return &http.Client{CheckRedirect: redirects, Timeout: 8 * time.Minute}
}

func fetch(ctx context.Context, c *http.Client, dir string, a asset) (string, error) {
	req, e := http.NewRequestWithContext(ctx, "GET", a.url(), nil)
	if e != nil {
		return "", errors.New("Invalid release path.")
	}
	req.Header.Set("Accept", "application/octet-stream")
	req.Header.Set("User-Agent", "WarpU-Setup/3.5")
	resp, e := c.Do(req)
	if e != nil {
		return "", errors.New("Could not reach the official release. Check internet access and try again.")
	}
	defer resp.Body.Close()
	if resp.StatusCode != 200 {
		return "", errors.New("The official download is unavailable. Use the release guide.")
	}
	invalid := errors.New("Release size or SHA-256 mismatch. Nothing was opened. Use a newer WarpU Setup or consult the release guide.")
	if resp.ContentLength >= 0 && resp.ContentLength != a.size {
		return "", invalid
	}
	disk := errors.New("Download failed. Check free space, Downloads access and your connection.")
	tmp, e := os.MkdirTemp(dir, "WarpU-*")
	if e != nil {
		return "", disk
	}
	success := false
	defer func() {
		if !success {
			os.RemoveAll(tmp)
		}
	}()
	filename := filepath.Join(tmp, a.file)
	// Never leave an unverified file with an executable extension.
	f, e := os.OpenFile(filename+".part", os.O_CREATE|os.O_EXCL|os.O_WRONLY, 0600)
	if e != nil {
		return "", disk
	}
	hash := sha256.New()
	n, copyErr := io.Copy(io.MultiWriter(f, hash), io.LimitReader(resp.Body, a.size+1))
	closeErr := f.Close()
	if copyErr != nil || closeErr != nil {
		return "", disk
	}
	if n != a.size || hex.EncodeToString(hash.Sum(nil)) != a.digest {
		return "", invalid
	}
	if markDownload(f.Name()) != nil {
		return "", errors.New("Could not mark this as an internet download. Use your browser to get the official release.")
	}
	if os.Rename(f.Name(), filename) != nil {
		return "", disk
	}
	success = true
	return filename, nil
}
