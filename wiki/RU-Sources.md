[English](Sources.md) · [Deutsch](DE-Sources.md) · [中文](ZH-Sources.md) · **Русский**

[Главная](RU-Home.md) · [Работа с меню](RU-Using-the-menu.md) · [Устранение неполадок](RU-Troubleshooting.md)

## Объём проверки

Проверено **21 декабря 2026 года** по модели настроек, меню и реализации в ветке разработки. Какие настройки видны, зависит от установленных шейдеров, дисплеев и профилей. Изменения между сборками перечислены в [журнале изменений Nightly](https://github.com/mryx007/FrankyRenderer-Nightly/blob/main/docs/nightly-changelog.md).

## Ссылки на реализацию

- [Элементы меню и сочетания по умолчанию](https://github.com/mryx007/FrankyRenderer-Nightly/blob/main/src/UI/Direct2DSettingsModel.h)
- [Видимая группировка страниц, числа, профили и список шейдеров](https://github.com/mryx007/FrankyRenderer-Nightly/blob/main/src/UI/Direct2DSettingsHost.cpp)
- [Доступные варианты](https://github.com/mryx007/FrankyRenderer-Nightly/blob/main/src/Settings/SettingsChoices.h)
- [Значения по умолчанию и проверка настроек](https://github.com/mryx007/FrankyRenderer-Nightly/blob/main/src/Settings/Settings.h)
- [Выбор профиля по папкам и наследование](https://github.com/mryx007/FrankyRenderer-Nightly/blob/main/src/Settings/ContentProfiles.h)
- [Вход и выход RTX, проверка инициализации и подробности ошибок](https://github.com/mryx007/FrankyRenderer-Nightly/blob/main/src/Renderer/RtxVideoProcessor.h)
- [Повторное использование кадров RTX, метаданные и независимый откат HDR/VSR](https://github.com/mryx007/FrankyRenderer-Nightly/blob/main/src/Renderer/RtxScaling.h)
- [Рендеринг, вывод на дисплей и статистика](https://github.com/mryx007/FrankyRenderer-Nightly/blob/main/src/Renderer/Backend.cpp)
- [Поиск своих шейдеров](https://github.com/mryx007/FrankyRenderer-Nightly/blob/main/src/Settings/CustomShaders.h)
- [Содержимое диагностического отчёта](https://github.com/mryx007/FrankyRenderer-Nightly/blob/main/src/Renderer/DiagnosticReport.h)

## Внешние источники по терминам и алгоритмам

- [Параметры libplacebo](https://libplacebo.org/options/) и [открытые заголовочные файлы](https://github.com/haasn/libplacebo/tree/master/src/include/libplacebo): понятия обработки и фильтров, определения параметров. Версия и интеграция во FrankyRenderer важнее, чем значения по умолчанию исходного проекта.
- [Руководство mpv](https://mpv.io/manual/master/): временны́е фильтры, дизеринг и шейдеры. Команды mpv не являются автоматически настройками меню FrankyRenderer.
- [Вопросы и ответы по NVIDIA RTX Video](https://nvidia.custhelp.com/app/answers/detail/a_id/5448): требования к драйверу и приложению. Принятый запрос рендерера ещё не означает, что драйвер включил функцию.
- [Цели рендеринга ICC от Microsoft](https://learn.microsoft.com/en-us/windows/win32/wcs/rendering-intents): терминология; это не то же самое, что отображение охвата в libplacebo.
- [AMD FidelityFX CAS](https://gpuopen.com/fidelityfx-cas/): сведения об адаптивном к контрасту повышении резкости.
- [Руководство по шейдерам PlayKit](https://github.com/hooke007/mpv_PlayKit/wiki/4_GLSL) и список источников в пакете рендерера: происхождение и конкретные варианты в составе пакета.
- [FSRCNNX](https://github.com/igv/FSRCNN-TensorFlow), [RAVU](https://github.com/bjin/mpv-prescalers), [Anime4K](https://github.com/bloc97/Anime4K), [ArtCNN](https://github.com/Artoriuz/ArtCNN) и [CuNNy](https://github.com/funnyplanter/CuNNy): исходные семейства шейдеров и моделей.

Объяснения и примеры написаны для этого руководства. Проверка кода, автоматический тест и проверка в реальном плеере дают разный уровень уверенности; ни одно из этого само по себе не гарантирует каждое сочетание источника, фильтра и ГП. Для воспроизводимого отчёта используйте страницу [«Устранение неполадок»](RU-Troubleshooting.md).
