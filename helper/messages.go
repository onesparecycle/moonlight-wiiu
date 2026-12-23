// SPDX-License-Identifier: GPL-3.0-or-later
package main

import "strings"

// LocalMessage translates engine-owned text. Paths, error output and
// credentials never enter the message catalog.
func LocalMessage(text string) string {
	switch text {
	case "Could not locate your home folder.":
		return "Не удалось найти домашнюю папку."
	case "A local Downloads folder is needed. Use the manual links if it has moved.":
		return "Нужна стандартная папка «Загрузки». Если вы её перенесли, скачайте установщик по ссылке из инструкции."
	case "Choose a profile for this computer.":
		return "Выберите профиль для этого компьютера."
	case "Cannot save the profile. Check free space and access to Downloads.":
		return "Не удалось сохранить профиль. Проверьте свободное место и доступ к папке «Загрузки»."
	case "Unknown setup step.":
		return "Неизвестный шаг настройки."
	case "Choose Export for this OS.":
		return "На этой системе воспользуйтесь экспортом профиля."
	case "Stop Sunshine first. On Windows stop the Sunshine service, then retry.":
		return "Сначала закройте Sunshine. В Windows остановите службу Sunshine и повторите попытку."
	case "Cannot verify that Sunshine stopped. Use Export instead.":
		return "Не удалось проверить, остановлен ли Sunshine. Воспользуйтесь экспортом профиля."
	case "Launch Sunshine once and save settings in its web UI. For a custom location use Export.":
		return "Откройте Sunshine и сохраните настройки через браузер. Если путь установки нестандартный, выберите экспорт."
	case "Use the manual guide for this host.":
		return "Для этого компьютера воспользуйтесь инструкцией по ручной установке."
	case "An existing setup or active host was detected. Back up your settings and use the manual upgrade guide.":
		return "Найден запущенный сервер или предыдущая установка. Сохраните резервную копию настроек и обновите сервер вручную."
	case "Virtual HID Broker is already present. Check its permissions and license.":
		return "Virtual HID Broker уже установлен. Проверьте разрешения и лицензию."
	case "Virtual HID Driver is already present. Check its status in Sunshine.":
		return "Virtual HID Driver уже установлен. Проверьте его состояние в Sunshine."
	case "This package is unavailable for this OS.":
		return "Для этой системы пакет недоступен."
	case "Unexpected release redirect.", "Invalid release path.":
		return "Неожиданный адрес загрузки. Откройте страницу выпуска из инструкции."
	case "Could not reach the official release. Check internet access and try again.":
		return "Не удалось подключиться к GitHub. Проверьте доступ в интернет и повторите попытку."
	case "The official download is unavailable. Use the release guide.":
		return "Файл недоступен. Проверьте страницу выпуска по ссылке из инструкции."
	case "Release size or SHA-256 mismatch. Nothing was opened. Use a newer WarpU Setup or consult the release guide.":
		return "Размер или контрольная сумма SHA-256 не совпадает. Запуск отменён. Обновите WarpU Setup или сверьтесь с инструкцией."
	case "Download failed. Check free space, Downloads access and your connection.":
		return "Не удалось скачать файл. Проверьте подключение к интернету, свободное место и доступ к папке «Загрузки»."
	case "Could not mark this as an internet download. Use your browser to get the official release.":
		return "Не удалось сохранить отметку о загрузке из интернета. Скачайте официальный выпуск через браузер."
	case malformed.Error():
		return "Настройки содержат повторяющиеся ключи или нестандартные записи. Сохраните профиль через экспорт и перенесите параметры вручную."
	case protected.Error():
		return "Нет безопасного доступа к настройкам. Экспортируйте профиль и введите параметры в Sunshine. Запускать мастер от администратора не нужно."
	case "These settings already match. No file was changed.":
		return "Эти параметры уже установлены. Файлы остались без изменений."
	case "Sunshine restarted or the config changed. No settings were applied. Close other editors and retry.":
		return "Sunshine запустился или файл изменился. Настройки не применены. Остановите Sunshine, закройте редакторы и повторите попытку."
	case "Use the Apple silicon build on macOS 15 or newer.":
		return "Нужны Mac с процессором Apple и macOS 15 или новее."
	case "macOS did not open the item. Check the system prompt and the manual guide.":
		return "macOS не открыла файл. Проверьте системное уведомление и инструкцию по ручной установке."
	case "Verified the broker disk image and requested Finder. Review Install libvirtualhid.command before running it. It requires administrator approval. Check permissions and licensing after installation.":
		return "Образ проверен. В Finder изучите Install libvirtualhid.command перед запуском. Потребуется подтверждение администратора. После установки проверьте разрешения и лицензию."
	case "Could not prepare a disk image mount point.":
		return "Не удалось создать временную папку для образа диска."
	case "Could not mount the verified image. Check Downloads and the system prompts.":
		return "Не удалось подключить проверенный образ. Проверьте папку «Загрузки» и системные уведомления."
	case "The disk layout changed. Use the manual install guide.":
		return "Содержимое образа изменилось. Воспользуйтесь инструкцией по ручной установке."
	case "macOS could not verify the Sunshine app. Stop here and check the publisher. Keep Gatekeeper enabled.":
		return "macOS не смогла проверить Sunshine. Остановите установку и проверьте издателя. Оставьте Gatekeeper включённым."
	case "Eject the Sunshine image in Finder, then reopen it from Downloads.":
		return "Извлеките диск Sunshine в Finder и откройте образ заново из папки «Загрузки»."
	case "Finder needs your permission. Drag Sunshine to Applications, approve the system prompt and eject the disk image.":
		return "Нужно подтверждение в Finder. Перетащите Sunshine в «Программы», подтвердите действие и извлеките диск."
	case "Could not copy the bundle. Check Applications permissions and free space.":
		return "Не удалось скопировать приложение. Проверьте свободное место и доступ к папке «Программы»."
	case "Could not validate the copied app. No app was installed.":
		return "Не удалось проверить скопированную программу. Установка отменена."
	case "Cannot install into Applications. Check for an existing copy and avoid replacing it.":
		return "Не удалось установить Sunshine в «Программы». Проверьте, нет ли там другой версии. Не перезаписывайте её."
	case "Sunshine was verified and copied to Applications. Launch it and approve the macOS screen, system audio and local network requests.":
		return "Sunshine проверен и скопирован в «Программы». Запустите его и разрешите запись экрана, звука системы и доступ к локальной сети."
	case "Requested Sunshine. Allow screen, system sound and local network access, then check again.":
		return "Отправлена команда запуска Sunshine. Разрешите запись экрана, звука системы и доступ к локальной сети, затем повторите проверку."
	case "Check permissions, license and one test controller in Virtual HID Control. Remove the test controller when done.":
		return "В Virtual HID Control проверьте разрешения и лицензию. Создайте один тестовый геймпад, проверьте его и удалите после теста."
	case "The app was not found in Applications. Check its installation first.":
		return "В папке «Программы» нет этого приложения. Проверьте установку."
	case "A Windows 10 or 11 x64 desktop is required.":
		return "Нужна Windows 10 или 11 для компьютера с архитектурой x64."
	case "Windows declined to open this item. Check the system prompt and the manual guide.":
		return "Windows не открыла файл. Проверьте системное уведомление и инструкцию по ручной установке."
	case "Verified the download and requested the Windows installer. Review its publisher and prompts, finish setup, then check again.":
		return "Файл проверен. В окне установщика Windows проверьте издателя, завершите установку и повторите проверку."
	case "Find the Sunshine service, choose Start and check again.":
		return "Найдите службу Sunshine, выберите «Запустить» и повторите проверку."
	case "During a Direct stream, select the virtual controller, open Properties and test both sticks.":
		return "Во время стрима в режиме Direct выберите виртуальный геймпад, откройте его свойства и проверьте оба стика."
	case "The installer is for Windows x64 or an Apple silicon Mac.", "Unsupported OS.":
		return "Мастер рассчитан на Windows x64 или Mac с процессором Apple."
	}
	if name, ok := strings.CutPrefix(text, "Saved "); ok {
		if name, ok = strings.CutSuffix(name, " in Downloads. Copy the settings into Sunshine. Keep your existing configuration file."); ok {
			return "Файл " + name + " сохранён в папке «Загрузки». Перенесите параметры в Sunshine, сохранив остальную конфигурацию."
		}
	}
	if name, ok := strings.CutPrefix(text, "Settings applied. Backup beside sunshine.conf: "); ok {
		if name, ok = strings.CutSuffix(name, ". Start Sunshine again."); ok {
			return "Настройки применены. Рядом с sunshine.conf сохранена копия " + name + ". Снова запустите Sunshine."
		}
	}
	return text
}
