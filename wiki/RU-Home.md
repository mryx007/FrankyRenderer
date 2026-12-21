[English](Home.md) · [Deutsch](DE-Home.md) · [中文](ZH-Home.md) · **Русский**

Добро пожаловать в **руководство по настройкам FrankyRenderer**.

Руководство сверено с меню версии для разработки от **21 декабря 2026 года**. Новые функции доступны в [сборках Nightly](https://github.com/mryx007/FrankyRenderer-Nightly/releases/latest); в более старой стабильной версии настроек может быть меньше. Ссылки на исходный код ведут в ветку разработки, и она могла измениться после этой сверки.

На странице [«Работа с меню»](RU-Using-the-menu.md) показано, где искать настройки и как их сбрасывать.

## Настройки и использование

| Раздел | Место в меню / тема |
| --- | --- |
| [Общие](RU-General.md) | Общие: вывод, режимы дисплея, анализ, диагностика, фон и оформление |
| [Обработка](RU-Processing.md) | Обработка: очистка изображения, деинтерлейсинг и дизеринг |
| [Чёрные полосы и масштаб](RU-Black-Bars-and-Zoom.md) | Обработка: чёрные полосы / масштаб |
| [Масштабирование](RU-Scaling.md) | Масштабирование: фильтры, плавное движение, RTX VSR и роль пользовательского фильтра |
| [Коррекция цвета](RU-Color-Adjustment.md) | Цвет: настройки изображения |
| [Управление цветом](RU-Color-Management.md) | Цвет: калибровка, ICC и 3D LUT |
| [HDR и отображение цвета](RU-HDR-and-Color-Mapping.md) | Вывод HDR, Dolby Vision и [выбор кривой тонального отображения](RU-HDR-and-Color-Mapping.md#choosing-a-tone-mapping-function) |
| [Шейдеры](RU-Shaders.md) | Шейдеры: автоматический или ручной порядок, встроенные шейдеры и свои файлы |
| [Профили](RU-Profiles.md) | Профили: основной профиль, дисплеи и профили для папок, файлов и типов видео |
| [Сочетания клавиш](RU-Shortcuts.md) | Сочетания клавиш: настройки и действия рендерера |
| [Устранение неполадок](RU-Troubleshooting.md) | Статистика, сбои RTX и диагностические отчёты |

## Последние изменения

- Новое: [HDR 3D LUT](RU-Color-Management.md#color-management-hdr-3d-lut), [Статистика поверх верхней полосы](RU-General.md#general-image-analysis-statistics-over-top-bar), фильтры spline36, spline64 и lanczos4 в разделе [Масштабирование](RU-Scaling.md#scaling-filters) и [сочетание клавиш](RU-Shortcuts.md) для открытия настроек.
- [Вертикальное положение изображения](RU-Black-Bars-and-Zoom.md#black-bars-zoom-detection-zoom-vertical-image-position) выравнивает активное изображение и при включённой защите субтитров оставляет найденные вшитые субтитры видимыми в обрезанных полосах.
- [Использовать Dolby Vision](RU-HDR-and-Color-Mapping.md#hdr-color-mapping-hdr-output-use-dolby-vision): при значении **Выкл.** для профилей 7 и 8 используется базовый слой HDR10 или HLG.
- [LUT из папки видео](RU-Color-Management.md#color-management-3d-lut-lut-from-video-folder) выбирает файл .cube, лежащий рядом с видео.
- Обновлены инструкции по темам: [оформление и статистика](RU-General.md#general-themes), [порядок шейдеров](RU-Shaders.md#shaders-chain-controls-automatic-order), [резервные копии настроек](RU-Profiles.md#settings-backup-and-restore) и [время рендеринга в Ctrl+J](RU-Troubleshooting.md#rendering-time-and-drops).

Меняйте по одной настройке для выбранного дисплея и профиля. Сравнивайте одну и ту же сцену и нажимайте **Ctrl+J**, чтобы увидеть, какая обработка работает.

## Плееры и ссылки

Нужен совместимый 64-битный плеер. Выберите FrankyRenderer в **MPC-BE 1.9.3 или новее**, в **PotPlayer 261030 Beta 64-bit или новее** со встроенной поддержкой либо в **MPC-HC 2.8.5.14 или новее** в разделе «Настройки > Воспроизведение > Вывод».

При переходе на свежую сборку Nightly с версии 1.2.1 или старше один раз запустите Install.cmd от имени администратора: он удалит старый скрипт установки и резервную копию регистрации.

На странице [«Источники»](RU-Sources.md) описано, на каком коде и документации основано руководство. [Стабильные версии](https://github.com/mryx007/FrankyRenderer/releases/latest) · [Сборки Nightly](https://github.com/mryx007/FrankyRenderer-Nightly/releases/latest) · [Сообщить об ошибке](https://github.com/mryx007/FrankyRenderer/issues)
