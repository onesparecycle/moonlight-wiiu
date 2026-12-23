// SPDX-License-Identifier: GPL-3.0-or-later
package main

import (
	"errors"
	"os"
	"path/filepath"
	"strconv"
	"strings"
	"syscall"
	"unsafe"
)

// Read a small number of known HKLM values. Never run shell scripts or parse
// localized command output. Only presence booleans and the OS build leave here.
func machine(key, value string) string {
	var handle syscall.Handle
	sub, _ := syscall.UTF16PtrFromString(key)
	if syscall.RegOpenKeyEx(syscall.HKEY_LOCAL_MACHINE, sub, 0, syscall.KEY_WOW64_64KEY|syscall.KEY_QUERY_VALUE, &handle) != nil {
		return ""
	}
	defer syscall.RegCloseKey(handle)
	if value == "" {
		return "present"
	}
	var buf [1024]uint16
	name, _ := syscall.UTF16PtrFromString(value)
	size := uint32(len(buf) * 2)
	var typ uint32
	if syscall.RegQueryValueEx(handle, name, nil, &typ, (*byte)(unsafe.Pointer(&buf[0])), &size) != nil || typ != syscall.REG_SZ {
		return ""
	}
	return syscall.UTF16ToString(buf[:])
}

func processCheck() (bool, bool) {
	snap, e := syscall.CreateToolhelp32Snapshot(syscall.TH32CS_SNAPPROCESS, 0)
	if e != nil {
		return false, false
	}
	defer syscall.CloseHandle(snap)
	var p syscall.ProcessEntry32
	p.Size = uint32(unsafe.Sizeof(p))
	for e = syscall.Process32First(snap, &p); e == nil; e = syscall.Process32Next(snap, &p) {
		if strings.EqualFold(syscall.UTF16ToString(p.ExeFile[:]), "sunshine.exe") {
			return true, true
		}
	}
	return false, e == syscall.ERROR_NO_MORE_FILES
}

func platformInspect(h *localHost) {
	const version = `SOFTWARE\Microsoft\Windows NT\CurrentVersion`
	const services = `SYSTEM\CurrentControlSet\Services\`
	build, _ := strconv.Atoi(machine(version, "CurrentBuildNumber"))
	arch := os.Getenv("PROCESSOR_ARCHITEW6432")
	if arch == "" {
		arch = os.Getenv("PROCESSOR_ARCHITECTURE")
	}
	if arch != "" {
		h.Arch = strings.ToLower(arch)
	}
	h.Version = "build " + strconv.Itoa(build)
	h.Legacy = build >= 10240 && build < 22000
	h.Supported = h.Arch == "amd64" && build >= 10240 && machine(version, "InstallationType") == "Client"
	if !h.Supported {
		h.Reason = "A Windows 10 or 11 x64 desktop is required."
	}
	base := machine(`SOFTWARE\Microsoft\Windows\CurrentVersion`, "ProgramFilesDir")
	if filepath.IsAbs(base) {
		install := filepath.Join(base, "Sunshine")
		h.dir = filepath.Join(install, "config")
		h.Sunshine = regular(filepath.Join(install, "sunshine.exe"))
	}
	h.Sunshine = h.Sunshine || machine(services+"SunshineService", "") != ""
	h.Driver = machine(services+"libvirtualhid_broker", "") != ""
	h.Vigem = machine(services+"ViGEmBus", "") != ""
	h.Running, h.checked = processCheck()
}

func markDownload(path string) error {
	return os.WriteFile(path+":Zone.Identifier", []byte("[ZoneTransfer]\r\nZoneId=3\r\n"), 0600)
}

func systemDir() string {
	var buf [32768]uint16
	proc := syscall.NewLazyDLL("kernel32.dll").NewProc("GetSystemDirectoryW")
	n, _, _ := proc.Call(uintptr(unsafe.Pointer(&buf[0])), uintptr(len(buf)))
	if n == 0 || n >= uintptr(len(buf)) {
		return ""
	}
	return syscall.UTF16ToString(buf[:n])
}

// ShellExecute's default open verb keeps native installer dialogs, SmartScreen
// and elevation prompts in the OS. WarpU never invokes runas or accepts a path
// from the browser.
func openWindows(path string) error {
	if !filepath.IsAbs(path) {
		return protected
	}
	return shellOpen(path)
}

// The URL is constructed by main from our bound IPv4 listener and random token.
func launch(url string) error {
	if !strings.HasPrefix(url, "http://127.0.0.1:") {
		return protected
	}
	return shellOpen(url)
}
func browserError() {
	d := systemDir()
	if d == "" {
		return
	}
	t, _ := syscall.UTF16PtrFromString("WarpU Setup")
	m, _ := syscall.UTF16PtrFromString("Cannot open a local setup page. Check your default browser and reopen WarpU Setup.")
	syscall.NewLazyDLL(filepath.Join(d, "user32.dll")).NewProc("MessageBoxW").Call(0, uintptr(unsafe.Pointer(m)), uintptr(unsafe.Pointer(t)), 0x30)
}
func shellOpen(path string) error {
	dir := systemDir()
	if dir == "" {
		return protected
	}
	file, e := syscall.UTF16PtrFromString(path)
	if e != nil {
		return protected
	}
	verb, _ := syscall.UTF16PtrFromString("open")
	proc := syscall.NewLazyDLL(filepath.Join(dir, "shell32.dll")).NewProc("ShellExecuteW")
	result, _, _ := proc.Call(0, uintptr(unsafe.Pointer(verb)), uintptr(unsafe.Pointer(file)), 0, 0, 1)
	if result <= 32 {
		return errors.New("Windows declined to open this item. Check the system prompt and the manual guide.")
	}
	return nil
}
func launchPackage(path, action string) (string, error) {
	if err := openWindows(path); err != nil {
		return "", err
	}
	return "Verified the download and requested the Windows installer. Review its publisher and prompts, finish setup, then check again.", nil
}
func platformOpen(h localHost, action string) (string, error) {
	name := "services.msc"
	message := "Find the Sunshine service, choose Start and check again."
	if action == "gamepad" {
		name = "joy.cpl"
		message = "During a Direct stream, select the virtual controller, open Properties and test both sticks."
	}
	if err := openWindows(filepath.Join(systemDir(), name)); err != nil {
		return "", err
	}
	return message, nil
}
