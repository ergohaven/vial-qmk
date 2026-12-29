## 1.2

This update brings a shared display experience to Phenom rev1 and adds an on-device calculator.

### What's new
- Phenom, Phenom Mini, and Phenom Micro now share Clock, Player, and a 3×3 Layout view that follows your keypresses. Display settings sync between halves. The Layout view tracks the automatic mouse layer and returns when it clears.
- `Swap Host` on the Phenom family now waits for the other half to confirm the handoff. A single USB-connected half keeps working if the other half is absent.
- Phenom, Phenom Mini, Phenom Micro, SM62, and Macropad v2/v3 now have a `Calc` action. Enter longer calculations, see the result inline, or use `Calc Type` to type it into the active app.

### Before updating
Export your layout and application profiles in Entropy. Choose the UF2 for your model and revision, and update both halves of a split keyboard with matching firmware. Application layouts require Entropy on the connected computer.

Thanks to @Yurii-Q.

[Full changelog](https://github.com/ergohaven/vial-qmk/compare/1.1...1.2)

## 1.1

Switch a compatible split keyboard between two wired computers with `Swap Host`.

### What's new
- **`Swap Host` on Phenom, Phenom Mini, Phenom Micro, and SM62.** Connect one computer by USB to each half, then press `Swap Host` to switch. SM62 shows the action by name on its displays.
- Phenom, Phenom Mini, and Phenom Micro expose Universal Symbols settings, including a separate macOS geometry option. SM62 has clearer symbol labels. QMK language helper actions remain available where supported.
- On Phenom keyboards with pointing modules, a momentary-layer key dismisses the automatic mouse layer so the keyboard returns to ordinary typing when you expect it to.

### Before updating
Export your layout and application profiles in Entropy. Choose the UF2 for your model and hardware revision, and update both halves of a split keyboard with matching firmware. Application layouts require Entropy running on the connected computer.

Thanks to @AlexBSoD and @D19ital.

[Full changelog](https://github.com/ergohaven/vial-qmk/compare/1.0...1.1)

## 1.0

A new QMK release series as we bring our QMK and RMK firmware toward feature parity. **Numbering restarts at 1.0; this is not a rollback from 4.2.0.**

### What's new

- Entropy-managed application layouts for Phenom, Phenom Mini, Phenom Micro, Macropad and SM62.
- A steadier SM62 3×3 keymap view that follows recent keypresses, with smoother transitions and less display redrawing.
- SM62 defaults to English legends and a 500 ms temporary keymap view; Russian legends remain available in settings.
- Persistent Sticky Mode controls and explicit Normal actions for Phenom pointing modules, together or separately for each half. Releasing an older, cancelled mode key no longer overrides a newer held mode.
- Phenom encoder actions follow the configured step count without an additional interval delay.
- Refreshed factory layouts and consistent layer names, with Macropad layer-navigation keys available on all 16 layers.
- Correct Option-key glyphs in Macropad shortcut labels on macOS.

### Before updating

Export your layout and application profiles, and use the latest Entropy. Choose the UF2 matching your model and hardware revision. For split keyboards, update both halves with matching firmware. Application layouts require Entropy running on the connected computer. Factory-default changes do not overwrite saved layouts or display settings.

Thanks to @IgorArkhipov and @D19ital.

[Full changelog](https://github.com/ergohaven/vial-qmk/compare/4.2.0...1.0)

## 4.2.0

QMK/Vial firmware for supported Ergohaven keyboards and pointing devices, combining Macropad display refinements and more reliable split-half settings/lighting synchronization with Space Mission 62 (SM62) production-PCB support. SM62 uses one RP2040/4 MiB image for both halves and the synchronous SINGLE/core0 renderer; this is not the old 2 MiB Pico prototype or an experimental DUAL/core1 build.

### Features

- Added application-identity-aware display wake for Macropad v2/v3 through Entropy: switching applications wakes an enabled standby display without treating repeated layout snapshots as new activity or overriding a disabled display or volume mode.
- Added the official `ergohaven/sm62:v1` target with the production 62-key matrix, 16 layers, split application-layout publication and device-specific USB serial identity ([#56](https://github.com/ergohaven/vial-qmk/pull/56)).
- Added SM62 resident100 storage: 100 application profiles plus one rotating copy-on-write spare, separate from Native Default, with compact transfers and persistent readback. SM62 provides 109 macros in a 6066-byte copy-on-write overlay; Tap Dance is disabled while its historical EEPROM bytes remain reserved ([#56](https://github.com/ergohaven/vial-qmk/pull/56)).
- Added independent per-half Clock, Player, Ship and Keymap views, persistent display-off, brightness and timeout controls, Cyrillic legends, date/language visibility and keypress focus. Factory defaults are LEFT Clock, RIGHT Ship and a 350 ms temporary keymap hold; valid saved production settings are retained ([#56](https://github.com/ergohaven/vial-qmk/pull/56)).

### Improvements

- Made Macropad application-layout shortcut labels static, single-line and scaled to fit, while preserving ordinary multiline labels in builds without application layouts and restoring the normal size for subsequent labels.
- Distinguished Backspace and Delete with left- and right-facing icons, preserving the approved Backspace outline and using its exact horizontal mirror for Delete.
- Updated the Macropad v3 product name to Macropad while retaining its USB vendor/product identity.
- Added conservative CI selection and verified same-tree PR coverage reuse for production pushes, while keeping manual and release validation full. Expanded source-backed wake, label, encoder, split-settings and RGB-layer regressions and made the ZIP CRC-corruption test deterministic.
- Expanded the official firmware matrix from 31 to 32 targets without removing existing targets or reinstating retired release configurations.
- Added production SINGLE SM62 qualification to the existing serial native CI owner: 47 commands, preserving the previous 11 unchanged. Coverage includes application/split codecs and recovery, display/keymap/player controls, resident100 restart/readback, complete macro fault campaigns, locked boot, settings deadlines and the actual production-C interop bridge. Historical cooperative/core1 probes requiring a different LVGL overlay are not production SINGLE qualification.
- Aligned shared firmware/display identity, all 25 USB descriptors and both version fields in all 39 Vial definitions to `4.2.0`, including personal/development keymaps. The version update does not change protocol, storage geometry or production runtime behavior.

### Fixes

- Fixed Macropad encoder volume-overlay selection to follow the binding that actually executes, including application layers, selected stacks and modified volume keys.
- Fixed right-side modifier labels in Macropad application layouts without changing legacy label formatting in other builds.
- Fixed stale split-half LED, pointing and layout settings after startup, settings changes and detected reconnects, including Phenom, Phenom Mini and Phenom Micro. Transfers are cached as synchronized only after the receiver acknowledges application, and failed transfers are retried.
- Prevented boot-time settings reception from being overwritten by local initialization and cleared stale RPC response data so an unavailable receiver cannot appear to acknowledge a new transfer.
- Fixed received split RGB layer changes not redrawing static lighting until a later mode or color change.
- Restored application-layout Combo regression source extraction after the display-wake hook was introduced.
- Integrated SM62 guarded persistent-storage and interrupted-import handling, locked assignment/publication boundaries, preservation-safe post-init and bounded split/RPC recovery from the contributed production stack ([#56](https://github.com/ergohaven/vial-qmk/pull/56)). These are SM62 integration changes, not newly claimed fixes to previously shipped non-SM62 targets.
- Preserved the shared split RPC acknowledgement and stale-response protections from the original `4.2.0` source while combining the SM62 stack. No historical cooperative renderer or permissive storage/security fallback is selected.
- Reconciled native qualification inputs with the actual shipping SINGLE configuration and made compact-USB/restart fixture generation self-contained, without external application checkouts or private fixture paths.

### Verification

- **Replacement preparation only; fresh exact-source CI is pending.** The official release scope contains 32 targets, 39 Vial definitions and 8 intentional exclusions; the previous publication's 31-target/38-definition checks do not qualify this SM62-inclusive replacement.
- Shared numeric/display identity, all 25 USB descriptors and both fields in all 39 Vial definitions are aligned to `4.2.0`. The 66 identity owners change only version tokens relative to the prepared SM62 candidate; protocol, storage geometry and other production runtime bytes are retained. These are source-contract guarantees, not firmware compilation or native firmware execution.
- The earlier candidate's hosted native failures require repaired fixtures and a fresh complete native wave. Earlier successful non-SM62 builds, old `4.2.0` test totals, and contributor/integration results are historical evidence only, not validation of this replacement source. Local native/ARM builds were not repeated because the managed agent cache budget was reached.
- Full-history CI-policy validation remains assigned to the official full-history checkout; the shallow local preparation checkout must not bypass the real-history guard. Fresh complete native CI, all 32 exact-source firmware builds, artifact inventory/checksums, UF2 structure and reserved-storage bounds, and release-asset download/readback remain pending.
- The user approved replacing the already-published `4.2.0` tag and its complete UF2/checksum set with this coherent rebuilt SM62-inclusive source. Tag/release replacement is a separate parent-owned publication step; no `4.2.1` release is intended. Retain the original tag/release evidence and finalize this preparation-only verification from the new exact-tag receipts before publication. The excluded-target policy and draft-first publisher are unchanged.
- Physical keyboard/display/USB/split/power-loss validation has not been performed here. No new ELF-to-UF2 comparison or flash-headroom measurement is claimed; old Macropad v3 measurements must not stand in for a new build.

### Contributors

- @Yurii-Q — Macropad display, shortcut, wake and encoder behavior ([#51](https://github.com/ergohaven/vial-qmk/pull/51)); the SM62 SINGLE resident100 production stack, display/application integration, guarded storage and source-backed qualification fixtures ([#56](https://github.com/ergohaven/vial-qmk/pull/56), original contribution [`d5bc1f85`](https://github.com/ergohaven/vial-qmk/commit/d5bc1f85726bf282fba6951c5568c2acc9e0c77b)). Code from #56 is included; inclusion does not imply that the original PR was merged on GitHub.
- @IgorArkhipov — split-half settings reconciliation and received RGB-layer redraw ([#54](https://github.com/ergohaven/vial-qmk/pull/54), [#55](https://github.com/ergohaven/vial-qmk/pull/55)).
- @kissetfall — Macropad regression integration ([#51](https://github.com/ergohaven/vial-qmk/pull/51)), CI selection/coverage reuse ([#52](https://github.com/ergohaven/vial-qmk/pull/52)), deterministic ZIP regression ([#53](https://github.com/ergohaven/vial-qmk/pull/53)), split-protection integration ([#55](https://github.com/ergohaven/vial-qmk/pull/55), [SM62 integration](https://github.com/ergohaven/vial-qmk/commit/0218f2da7cce343e91773275e248b84350e8c864)), official release/native-CI integration, release-scope maintenance and release preparation.

Back up your layout before updating and use an Entropy build supporting the SM62 application/resident protocol. Choose the UF2 matching your model, hardware revision and module configuration. Update both halves of split keyboards to matching firmware so the receiver can acknowledge settings synchronization. The SM62 production image selects handedness using GP29 (high=LEFT, low=RIGHT), independently of which half is connected over USB; do not use it on the old 2 MiB Pico prototype. Version alignment alone does not require resetting an existing production SM62 or erasing its saved settings.

HPD v2 LCD/trackball (`v2_lcd_ball`) and Macropad v2 CCW (`v2_ccw`) remain excluded from this and future official releases; their source keymaps remain available for personal/development builds.

**Full changelog:** https://github.com/ergohaven/vial-qmk/compare/4.1.0...4.2.0

## 4.1.0

- Added application layouts for M4CR0Pad v2/v3, including v2_ccw, with automatic switching, host-provided labels and encoder actions through Entropy.
- Updated M4CR0Pad v2/v3 action and layer-navigation icons, refined display rendering, and preserved custom clock colors when changing the accent color.
- Fixed Combo processing for Entropy application layouts on M4CR0Pad v2/v3, including key releases after layout or layer changes.
- Fixed scroll-mode keys on Phenom Micro typing product information instead of entering scroll mode.
- Fixed trackball/touchpad DPI synchronization between halves of Phenom, Phenom Mini and Phenom Micro, including retries after failed transfers or reconnects, and fixed coordinate truncation during pointer rotation.
- Removed unavailable layer LED settings and obsolete dynamic-macro bindings from HPD v1.
- Made SM30 startup animation rendering cooperative to avoid blocking keyboard scanning.
- Added HPD v2 LCD/trackball builds to the official release matrix and expanded release-scope and regression checks.
- Contributors / Special thanks: @IgorArkhipov (#37), @D19ital (#40, #42, #43, #45, #50), and @Yurii-Q (#44, #47, #48, #49).

- Добавлены раскладки приложений для M4CR0Pad v2/v3, включая v2_ccw, с автоматическим переключением, подписями с компьютера и действиями энкодеров через Entropy.
- Обновлены пиктограммы действий и переключения слоёв M4CR0Pad v2/v3, доработано отображение экрана и сохранение пользовательских цветов часов при изменении акцентного цвета.
- Исправлена обработка Combo в раскладках приложений Entropy на M4CR0Pad v2/v3, включая отпускание клавиш после смены раскладки или слоя.
- Исправлены клавиши режима прокрутки Phenom Micro, которые печатали информацию об устройстве вместо включения прокрутки.
- Исправлена синхронизация DPI трекболла и тачпада между половинами Phenom, Phenom Mini и Phenom Micro, включая повторную отправку после ошибок передачи и переподключения, а также обрезание координат при повороте указателя.
- Убраны недоступные настройки подсветки слоёв и устаревшие назначения динамических макросов HPD v1.
- Отрисовка стартовой анимации SM30 переведена в пошаговый режим, чтобы не блокировать сканирование клавиатуры.
- В официальную матрицу релиза добавлена сборка HPD v2 с дисплеем и трекболлом, расширены проверки состава релиза и регрессионные тесты.
- Участники / Особая благодарность: @IgorArkhipov (#37), @D19ital (#40, #42, #43, #45, #50) и @Yurii-Q (#44, #47, #48, #49).

## 4.0.6

- Reduced the Vial unlock hold time to 3 seconds on all keyboards.
- Fixed M4CR0Pad v2/v3 waking the home screen on the first key press during a fullscreen animation.
- Added standby-screen settings, custom 32×32 pictograms, and macro/Tap Dance pictogram assignments for M4CR0Pad v2/v3.

- Сокращено время удержания для разблокировки Vial до 3 секунд на всех клавиатурах.
- Исправлено пробуждение основного экрана M4CR0Pad v2/v3 первым нажатием во время полноэкранной анимации.
- Добавлены настройки экрана ожидания, пользовательские пиктограммы 32×32 и назначение пиктограмм для макросов и Tap Dance на M4CR0Pad v2/v3.

## 4.0.5

- Added new settings for **K03 Pro**, **Trackball**, **HPD**, **Phenom**, **Phenom Mini** and **Phenom Micro**:
  - separate vertical and horizontal scroll inversion;
  - separate vertical and horizontal text mode inversion;
  - auto layer timeout setting;
  - encoder interval setting;
  - touchpad gestures enable/disable setting.
- Fixed display sleep on **K03 Pro**.
- Added firmware version reporting:
  - `EH_PRINFO` now shows Ergohaven FW version;
  - VIA now reports firmware version.
- Updated default layouts for **Phenom**, **Phenom Mini** and **Phenom Micro**.

- Добавлены новые настройки для **K03 Pro**, **Trackball**, **HPD**, **Phenom**, **Phenom Mini** и **Phenom Micro**:
  - отдельная инверсия вертикальной и горизонтальной прокрутки;
  - отдельная инверсия вертикального и горизонтального text mode;
  - настройка timeout для auto layer;
  - настройка интервала энкодера;
  - включение/выключение жестов тачпада.
- Исправлен сон дисплея на **K03 Pro**.
- Добавлено отображение версии прошивки:
  - `EH_PRINFO` теперь показывает Ergohaven FW version;
  - VIA теперь отдаёт firmware version.
- Обновлены раскладки по умолчанию для **Phenom**, **Phenom Mini** и **Phenom Micro**.

## 4.0.3

- исправлены лишние переключения раскладки в режиме RuEn M1M2
- поправлена инициализация параметров трекболла и тачпада после прошивки (**HPDv2**, **K:03 PRO**)
- изменена раскладка по-умолчанию для 60-клавишных моделей (убран слой Adjust)

## 4.0.2

- по умолчанию выключен режим Led Blinks (нужен только для управления **Trackball v1/v2** с помощью светодиодов, включить его обратно можно кнопкой `Tg Led Blinks`)
- при заливке новой прошивки полностью очищается память (что должно устранить необходимость нажимать `Clear EEPROM` из-за странных эффектов наподобие выключенного экрана или неработающего трекболла)

## 4.0.1

- исправлен размер шрифтов в прошивке **Macropad v2/v3**
- исправлен баг в прошивке **HPDv2 + joystick**

## 4.0.0

Вкладка с настройками RuEn теперь доступна для всех клавиатур; там же теперь можно настроить режим ввода юникод-символов.

Настройки тачпада и трекболла для **K:03 PRO** и **HPDv2** переехали из вкладки Layout во вкладку настроек:
- теперь можно точно задать DPI и чувствительность различных режимов
- также новая настройка Sticky mode позволяет включить/выключить залипание клавиш при переключении режимов трекболла/тачпада (кнопки `Sniper Mode`, `Scroll Mode`, `Text Mode`)
- для тачпада появились новые настройки (раньше они были только для трекболла)

Исправления прошивки **SM30**:
- таймаут анимации увеличен до 10 секунд
- изменен тип подсветки по-умолчанию
- исправлена работа энкодеров

Небольшие изменения для `Macropad v2/v3`: исправлена раскладка и поправлены имена слоев.

## 4.0.0 rc

✨ Новые фичи:
- возможность настройки имени слоя и параметров RuEn для **Planeta v2**, **Macropad v2/v3**
- возможность использовать **Macropad v2/v3** как MIDI-устройство
- релиз прошивки для **Space Mission 30** (несколько отличается от прошивки устройств, отправленных ранее)
- **HPDv2**: теперь в Vial видно для каких модулей была собрана прошивка

❗️Другие изменения:
- множество подкапотных изменений: переделано отображение раскладки,  проведен рефакторинг кода (и все еще в процессе 😔), изменены шрифты

## 3.8.7

**✨ Новые фичи**:
- **HPD v2** с модулем трекболла, **Trackball**: добавлена возможность включать ускорение и инвертирование прокрутки (настройки во вкладке Layout)
- произведена синхронизация изменений с проектом Vial: добавлены новые настройки Tap Hold, в том числе [Chordal Hold](https://docs.qmk.fm/tap_hold#chordal-hold), а также добавлены новые кнопки (`Repeat key`, `Caps Word`, `Layer Lock`, `PDF(layer)`, `Reboot`, `Clear EEPROM`)
- обновлен [форк Vial](https://github.com/ergohaven/vial-gui/releases/tag/0.7.4-eh1)

**🐞 Исправления**:
- **HPD v2**: вернули включенный по умолчанию режим Automouse
- все устройства с **тачпадом** и **трекболлом**: исправлено некорректное поведение при резком движении курсора
- **Macropad v2**: исправлено отображение пользовательских кнопок (RuEn и других) в раскладке на экране
- вернули возможность задавать цвет светодиода для базового слоя через Vial

**❗ Другие изменения**:
- выключена активация режима CAPS WORD по нажатии двух шифтов; для активации режима предлагается использовать кнопку `Caps Word`, недавно добавленную в Vial

## 3.8.6

- **Trackball Mini**: вместо мигания светодиодов для переключения режимов может использоваться [qmk-hid-host](https://github.com/zzeneg/qmk-hid-host) (большое спасибо @zzeneg за фичу Relay, позволяющую пересылать данные между разными устройствами)
- Настройки режима Auto mouse (для **HPD v2** с модулями тачпада и трекболла, а также для **K:03 Pro**) перенесены в отдельную вкладку QMK Settings; для возможности настройки необходимо скачать [форк Vial](https://github.com/ergohaven/vial-gui/releases/tag/0.7.3-eh1)
- **HPD v2**, **K:03 Pro**: уменьшен порог срабатывания режима Automouse
- **HPD v2**: добавлены прошивки с зеркальной конфигурацией модулей (небольшой спойлер, их еще не анонсировали);
- Произведена синхронизация с основным проектом (чейнджлоги: [20240526](https://github.com/ergohaven/vial-qmk/blob/r3.8.6/docs/ChangeLog/20240526.md), [20240825](https://github.com/ergohaven/vial-qmk/blob/r3.8.6/docs/ChangeLog/20240825.md), [20241124](https://github.com/ergohaven/vial-qmk/blob/r3.8.6/docs/ChangeLog/20241124.md))
- **HPD v2**: добавлена прошивка для модуля джойстика с возможностью управления курсором мыши и назначением произвольных действий в зависимости от слоя
- Кроме того для беспроводных клавиатур появились ссылки на прошивки с дефолтной раскладкой

## 3.8.5

Изменения:
- номер версии устройства, для которого собрана пошивка, теперь отображается в Vial
- для **HPD v2** с тачпадом включен режим автоматического переключения слоя, а также настроен четвертый слой (аналогично версии с трекболлом)
- теперь в режиме прокрутки (`Scroll Mode` для **Trackball Mini**, **K:03 Pro**, **HPD v2**) движения ограничены либо вертикальным, либо горизонтальным
- добавлено отображение версии устройства при нажатии на кнопку `Print Info`
- увеличен размер EEPROM (особенно актуально для **HPD v2**, где в изначальной версии прошивки было мало памяти для макросов)
- модификаторы на цветном экране (**K:03 Pro**, **Planeta v2**) теперь отображаются с учетом режима Mac (OPT вместо ALT и CMD вместо GUI)

## 3.8.4

**✨ Исправления режима RuEn**

- исправлена ошибка в работе RuEn-символов при зажатых модификаторах
- кнопка `RuEn Mod` теперь называется `RuEn Tg/Mod` так как получила новую функцию: переключает раскладку при коротком нажатии (работает как RuEn Toggle) или же временно переключает раскладку при удерживании (уже знакомый режим Mod)

**🔮 Новые режимы работы Trackball Mini**

Для управления трекболлом добавлен новый режим Led blinks, использующий кратковременное мигание светодиодов Num, Scroll и Caps для переключения режимов трекболла. Благодаря этому появилось больше режимов. В дополнении к режимам прокрутки (`Scroll Mode`), улучшенной точности (`Sniper Mode`) и текстовому режиму (`Text Mode`) появились пользовательские режимы (`Mod User 1, 2, 3`), в каждом из которых можно назначить по четыре пользовательских комбинации для четырех направлений. В текстовом режиме также имеется возможность переопределить отправляемые комбинации (таким образом, всего имеется четыре пользовательских режима).

Добавленные клавиши `Scroll Mode`, `Sniper Mode`, `Text Mode`, а также `Mod User 1, 2, 3` можно и удерживать для временной активации режима, и нажимать для постоянного включения.

Для активации нового режима необходимо во вкладке Layout выбрать режим Led Blinks. Кроме этого, в этой вкладке теперь имеется чуть больше возможностей по конфигурированию трекболла.

**✨ Новые режимы работы тачпада для K:03 Pro**

Появилсь новые фичи для K:03 Pro:
- автоматическое переключение на слой при задействовании тачпада
- новые кнопки для дополнительных режимов тачпада: по аналогии с трекболлом добавились режимы `Scroll Mode`, `Sniper Mode` и `Text Mode`
- новая кнопка `Tg Led Blinks` нужна для того, чтобы можно было использовать Trackball Mini вместе с K:03 Pro (по умолчанию Led Blinks для K:03 Pro выключен, но при необходимости его несложно включить)

## 3.8.3

**🚀 Новые устройства и прошивки**
- добавлена прошивка для **K:03 v3**
- добавлена прошивка для **Trackball Mini v2**

**🐞 Исправления**

- увеличен debounce c 5 мс до 10 мс (поможет тем, у кого случались двойные срабатывания при нажатии)
- **K:03**, **Imperial44**: в дефолтной прошивке теперь настройки и раскладка для варианта без энкодеров
- **K:03**, **Imperial44**: поправлен текст настройки энкодеров во вкладке Layout
- **HPD**, **K:02**, **K:03**, **Imperial44**, **Remnant**, **Velvet**: частично исправлена проблема с пробуждением компьютера
- **RuEn**: зажатые модификаторы теперь не влияют на переключение раскладки

## 3.8.2

**✨ Новые фичи**

- Включен [режим ввода юникод](https://docs.qmk.fm/features/unicode) символов; документация и доработки vial по работе с юникодом будут позже
- Режим переключения окон (кнопки `Next Win` и `Prev Win`) теперь автоматически отключается, если изменился слой
- Добавлены RuEn-кнопки для русских символов БЮЖЭХЪЁ; их можно добавить себе в раскладку вместо обычных клавиш, чтобы скорее привыкнуть к универсальным RuEn-символам; при нажатии на такую кнопку в английской раскладке ничего не происходит

**🐞 Исправления**

- исправлен код обработки кастомных клавиш (непонятно, проявлялись ли как-то эти ошибки, но хорошо, что теперь их нет)
- немного обновлена [документация режима RuEn](https://github.com/ergohaven/vial-qmk/blob/vial/keyboards/ergohaven/docs/ruen.md)

## 3.8.1

**✨ Новые фичи**

- Добавлены кнопки `Next Word` и `Prev Word`, позволяющие перемещаться по словам; в зависимости от режима Mac или PC, они шлют разные комбинации
- Добавлены кнопки `RuEn Tg Mac` и `RuEn %` для работы режима RuEn с родной раскладкой MacOS
- Добавлена кнопка `Print Info`, отправляющая текстом информацию о версии прошивки и включенных режимах
- **K:03 PRO**: добавлена функция зума (работает как `Ctrl +/-`)

**🐞 Исправления**

- **K:03**, **Imperial44**, **Macropad v1/v2**: поправлено первое несрабатывание энкодера при смене направления вращения
- **K:03 PRO**: уменьшена задержка при нажатии и удержании для выделения текста/объектов
- **K:03 PRO**: улучшена работа тапа

## 3.8.0

Начиная с версии 3.7 мы перешли на **маленькие частые релизы**, что позволяет получить самые последние изменения, а в случае проблем легко откатиться на предыдущий релиз. Присоединяйтесь к чату [Ergohaven community - Разработка прошивки](https://t.me/c/1464748383/37027), чтобы получать информацию о новых релизах и помогать разработке прошивки. Ниже приведен список основных изменений, внесенных в прошивку после версии с 3.7.0

**🚀 Новые устройства и прошивки**

- **K:03 Pro**: добавлена прошивка для версии с увеличенным тачпадом (отражено в имени файла с прошивкой: `43mm` и `65mm` для обычной и увеличенной версии)
- добавлена прошивка для **Velvet v3**
- **Macropad v2**: добавлена отдельная прошивка для энкодера с другой полярностью (оканчивается на `ccw`, что означает counterclockwise)
- **K:03**, **Imperial44**: имя прошивки оканчивается на `v1_v2`, чтобы подчеркнуть идентичность прошивок первой и второй версии

**🌈 Улучшения цветного экрана**

Для устройств **K:03 Pro**, **Planeta v2**, **Macropad v2** экран стал полезнее и функциональнее:
- при включении устройства показывается сплеш-скрин с новым логотипом и версией прошивки
- при запущенной программе qmk-hid-host вместо модификаторов отображается информация о проигрываемом треке; если нажать на кнопку модификатора, то отображение модификаторов вернется на экран
- теперь отображаются исполнитель и композиция на русском языке
- появилась возможность настраивать яркость подсветки цветного экрана
- увеличена скорость обновления экрана а также улучшена отзывчивость клавиатуры при обновлении экрана
- добавлено отображение режима Scroll Lock
- добавлено отображение режима Mac
- множество косметических изменений экрана: более тонкие границы на экране раскладки для макропада, использование специальных символов для выделения элементов

**🔳 Улучшения черно-белого экрана**

Не забыты также устройства с черно-белым экраном **K:02**, **K:03**, **Imperial44**:
- добавлены экраны, отображающие информацию от qmk-hid-host: время/громкость и название трека
- добавлено отображение режима Scroll Lock для экранов Status (modern) и Status (minimalistic)
- режим экрана Status (minimalistic) получил обновление внешнего вида: обозначения на экране теперь в виде крупных символов

**🔮 Trackball Mini**

- добавлена настройка для изменения ориентации
- добавлен новый режим работы: текстовый курсор
- добавлена настройка для изменения режима работы трекболла

**🖖 Исправления в дефолтных раскладках**

- **M4CR0Pad v1/v2, Imperial44**: в дефолтной раскладке заменены клавиши `Cut`, `Copy`, `Paste`, `Undo` на `Ctrl+X`, `Ctrl+C`, `Ctrl+V`, `Ctrl+Z` как более универсальный вариант
- **Imperial44**: поправлено положение кнопок динамических макросов, чтобы привести в соответствие с брошюрой и добавлена кнопка перепрошивки (`Reset`) в третий слой на место `Shift`
 - **Velvet v3**: поправлено положение кнопки `Alt` в раскладке, чтобы привести в соответствие с брошюрой

**🐞 Прочие исправления**

- **K:03 Pro**: исправлен пропуск нажатий на тач при подключенной левой половинке (на MacOS также не должно быть проблем при любом подключении)
- **K:03 Pro**: исправления в протоколе передачи между половинками сплита и настройках тачпада
- **K:03 Pro**: исправлены подрагивания курсора, когда палец касается тачпада и не движется (возможно, проблема решена не полностью)
- **M4CR0Pad v1/v2**: `LAYER PREV` теперь переключает со слоя 0 на последний 15-й слой
- **K:02**, **K:03**, **K:03 Pro**, **Imperial44**, **Planeta v2**, **Macropad v1/v2**: исправлено отображение слоя, включенного с помощью `DF(0)…DF(15)` на экране и светодиодных индикаторах
- **Imperial44**: теперь вместо пустой строки отображается I44 (сокращение от имени клавиатуры) на основном экране
- **Velvet v1/v2/v3**, **HPD**: изменена скорость обмена данными между половинками, может помочь, если наблюдаются непонятные зависания

## 3.7.19

**Релиз прошивки 3.7.19**

**🐞 Исправления**

 - **Velvet v2/v3**: убрана кнопка режима Mac (клавиатура не имеет дисплея, поэтому трудно диагностировать случайно включенный режим)
 - **K:02**, **K:03**, **Imperial44**: исправлено неотключение экрана на ведомой половинке
- **K:03 Pro**: исправлена ошибка с негаснущим по таймауту экраном при подключении к правой половинке

## 3.7.18

**Релиз прошивки 3.7.18**

**🐞 Исправления**

 - **Velvet v2/v3**: добавлена кнопка режима Mac (`Toggle Ctl Gui`) в третий слой на место `Y`
 - **Imperial44**: добавлена кнопка перепрошивки (`Reset`) в третий слой на место `Shift`
- **Velvet v1/v2/v3**, **HPD**: изменена скорость обмена данными между половинками, может помочь, если наблюдаются непонятные зависания

## 3.7.17

**Релиз прошивки 3.7.17**

**🐞 Исправления**

 - **K:03 Pro**: исправлено несрабатывание тапа двумя пальцами; особенно проявлялось на версии 65 мм

## 3.7.16

**Релиз прошивки 3.7.16**

**✨ Новые фичи**

 - **K:02**, **K:03**, **Imperial44**: режим экрана Status (minimalistic) получил обновление внешнего вида: обозначения на экране теперь в виде крупных символов

## 3.7.15

**Релиз прошивки 3.7.15**

**✨ Новые фичи**

 - **K:03 Pro**, **Planeta v2**, **Macropad v2**: добавлена возможность регулировать яркость подсветки экрана (Vial, вкладка Lighting, ползунок Backlight Brightness), также можно регулировать кнопками `BL …` из вкладки Backlight

## 3.7.14

**Релиз прошивки 3.7.14**

**✨ Новые фичи**

 - **K:02**, **K:03**, **Imperial44**: добавлено отображение модификатора Scroll Lock для режимов экрана Status (modern) и Status (minimalistic)
 - **K:02**, **K:03**, **Imperial44**: в режиме экрана Status (minimalistic) вместо WPM отображаются часы при запущенном qmk-hid-host

**🐞 Исправления**

- **K:03**, **Imperial44**: в имени прошивки теперь постфикс `v1_v2`, чтобы подчеркнуть идентичность прошивок для v1 и v2

## 3.7.13

**Релиз прошивки 3.7.13**

**🐞 Исправления**

 - **K:03 Pro**, **Planeta v2**, **Macropad v2**: увеличена скорость обновления данных на экране

## 3.7.12

**Релиз прошивки 3.7.12**

**✨ Новые фичи**

 - **K:03 Pro**, **Planeta v2**: добавлено отображение модификатора Scroll Lock
 - **K:03 Pro**, **Planeta v2**, **Macropad v2**: добавлено отображение модификатора включенно режима Mac

## 3.7.11

**Релиз прошивки 3.7.11**

**🐞 Исправления**

 - **Imperial44**: поправлено положение кнопок динамических макросов, чтобы привести в соответствие с брошюрой
 - **K:03 Pro**, **Planeta v2**: время и медиа-информация не обновляются на экране во время печати
 - **Velvet v3**: поправлено имя файла прошивки
 - **Velvet v3**: поправлено положение кнопки `Alt` в раскладке, чтобы привести в соответствие с брошюрой

## 3.7.10

**Релиз прошивки 3.7.10**

**✨ Новые устройства**

- **Velvet v3**: добавлена прошивка

**🐞 Исправления**

- **K:03 Pro**, **Planeta v2**: для новых режимов экрана возвращен постоянный показ модификаторов, если не запущен qmk-hid-host; также добавлен таймаут при отображении новой информации на дисплее, чтобы обновление экрана не мешало печати
- **K:03 Pro**: исправлен не отключающийся по таймауту светодиод

## 3.7.9

**Релиз прошивки 3.7.9**

**✨ Новые фичи**

- **K:03 Pro**, **Planeta v2**: освеженный вид экрана, поддержка русских символов в названиях треков, сплеш-скрин при загрузке

**🐞 Исправления**

- **K:03 Pro**: исправления в протоколе передачи между половинками сплита и настройках тачпада

**♻️ Подкапотные изменения**

- **K:03 Pro**, **Planeta v2**, **Macropad v2**: общий код дисплея для упростит внесение изменений и исправлений

## 3.7.8

**Релиз прошивки 3.7.8**

**✨ Новые устройства**

- **K:03 Pro**: добавлена прошивка для версии с увеличенным тачпадом (отражено в имени файла с прошивкой: 43mm и 65mm для обычной и увеличенной версии)

**🐞 Исправления**

- **K:02**, **K:03**, **K:03 Pro**, **Imperial44, Planeta v2, Macropad v1/v2**: исправлено отображение слоя, включенного с помощью `DF(0)…DF(15)` на экране и светодиодных индикаторах

## 3.7.7

**Релиз прошивки 3.7.7**

**✨ Новые фичи**

- **Trackball Mini**: добавлена настройка для изменения ориентации
- **Trackball Mini**: добавлен новый режим работы: текстовый курсор
- **Trackball Mini**: добавлена настройка для изменения режима работы трекболла

**🐞 Исправления**

- **M4CR0Pad v2**: поправлен таймаут отображения уровня громкости
- **K:02**, **K:03**, **Imperial44**: исправлены ошибки (неверные таймауты) на экране времени и громкости
- **K:02**, **K:03**, **Imperial44**: поправлено обновление на экране медиа
- **M4CR0Pad v1/v2, Imperial44**: в дефолтной раскладке заменены клавиши `Cut`, `Copy`, `Paste`, `Undo` на `Ctrl+X`, `Ctrl+C`, `Ctrl+V`, `Ctrl+Z` как более универсальный вариант

**💄 Косметические изменения **

- **K:02**, **K:03**, **Imperial44**: для лучшего центрирования изменен вид часов (с небольшим отрывом в голосовании победил этот вариант)

## 3.7.6

**Релиз прошивки 3.7.6**

**✨ Новые фичи**

- **K:02**, **K:03**, **Imperial44**: новые режимы OLED-экранов для отображения информации от qmk-hid-host

**🐞 Исправления**

- **Imperial44**: теперь вместо пустой строки отображается I44 (сокращение от имени клавиатуры) на основном экране

## 3.7.5

**Релиз прошивки 3.7.5**

**🐞 Исправления**

- **K:03 Pro**: исправлены подрагивания курсора, когда палец касается тачпада и не движется
- **M4CR0Pad v1/v2**: `LAYER PREV` теперь переключает со слоя 0 на последний 15-й слой
- **M4CR0Pad v2**: убран большой шрифт, размер прошивки немного уменьшен

**💄 Косметические изменения **

- **M4CR0Pad v2**: добавлено новое лого
- **M4CR0Pad v2**: слегка изменены акцентные цвета (в цвет лого)

## 3.7.4

**Релиз прошивки 3.7.4**

В этом релизе добавлены новые фичи и исправлены баги для **M4CR0Pad v2**. Для других устройств ничего нового не было добавлено, можно не обновлять прошивку.

**🐞 Исправления**

- добавлены русские символы, теперь корректно отображаются треки с русскими названиями (правда, длина строки обрезается до 15 символов)

**💄 Косметические изменения **

- уменьшена толщина границ на экране раскладки
- показывается значок слоя перед его именем на экране раскладки
- на экране информации от qmk-hid-host зафиксировано положение элементов, чтобы элементы не прыгали при переключении треков

## 3.7.3

**Релиз прошивки 3.7.3**

В этом релизе добавлены новые фичи и исправлены баги для **M4CR0Pad v2**. Для других устройств ничего нового не было добавлено, можно не обновлять прошивку.

**🐞 Исправления**

- улучшена отзывчивость макропада при смене слоев

**💄 Косметические изменения **

- изменена логика показа экранов: при работающем qmk-hid-host раскладка показывается только при смене слоя
- на экране раскладки изменен цвет энкодеров для лучшего различения
- улучшено отображение длинных треков на экране qmk-hid-host
- в спящем режиме (через 10 минут) информация о раскладке и треке от qmk-hid-host пробуждает макропад на 10 секунд

## 3.7.2

**Релиз прошивки 3.7.2**

В этом релизе добавлены новые фичи и исправлены баги для **M4CR0Pad v2**. Для других устройств ничего нового не было добавлено, можно не обновлять прошивку.

**✨ Новые фичи**

- добавлен сплеш-скрин при загрузке, показывающий номер прошивки
- информация от qmk-hid-host отображается на отдельном экране

**🐞 Исправления**

- увеличен таймаут выключения экрана до 10 минут (как на других устройствах)
- уменьшен таймаут при регулировке громкости до 2 секунд
- при переходе компьютера в режим ожидания дисплей отключается не дожидаясь таймаута
- добавлена отдельная прошивка для энкодера с другой полярностью (`x.y.z_macropad_v2_ccw.uf2`)

## 3.7.1

**Релиз прошивки 3.7.1**

**✨ Новые фичи**

- **маленькие частые релизы** позволят получить самые последние изменения, а в случае проблем легко откатиться на предыдущий релиз

**🐞 Исправления**

- **K:03 Pro**: исправлен пропуск нажатий на тач при подключенной левой половинке(на MacOS также не должно быть проблем при любом подключении)

## 3.7

**✨ Новые фичи**

- добавлены настройки DPI и чувствительности скролла для трэкболла<br>
- добавлен снайпер-режим для трекболла: нужно включить Scroll Lock; также в настройках можно задать делитель DPI для этого режима<br>
- добавлена прошивка для K:03 Pro<br>
- добавлено больше опций чувствительности скролла для K:03 Pro

**🐞 Исправления**

- трэкболл теперь уменьшает мощность лазера, когда не используется, что положительно сказывается на его здоровье<br>
- исправлена одновременная работа Vial и qmk-hid-host в Windows<br>
- исправлена скорость обмена данными между половинками для K:02, K:03, Imperial44; может помочь тем, у кого были странные глюки с зависанием половинки<br>
- выключены бесполезные для трэкболла фичи: прошивка немножко похудела, а вкладок в Vial стало меньше (но не все пока удалось отключить)<br>
- возвращены RuEn кнопки в прошивке макропада (а для второй версии впервые добавлены)

**♻️ Подкапотные изменения**

- исправлена работа CI/CD

## 3.6

**✨ Новые фичи**

- кнопка `RuEn Mod`: удерживая эту клавишу можно вводить символы из другой раскладки
- кнопки `RuEn Store` / `RuEn Revert` позволяют вводить макросы в нужной раскладке
- сохранение режима переключения RuEn (Default, M0, M1M2) в энергонезависимую память
- вместо кнопки `Alt Tab` теперь пара кнопок `Next Win` и `Prev Win`: добавлена кнопка для обратного действия и кроме того эти кнопки должны теперь стать полезны для Mac (вызывают `Gui Tab` и `Gui Shift Tab`); 💡 идея для раскладки: попробуйте назначить эти кнопки на энкодер
- добавлена прошивка для Trackball Mini

**🚨 Изменения, ломающие совместимость**

- чтобы освободить место, убраны юзер-кнопки для следующего предложения и разных вариантов скобок; кому нужен подобный функционал, может легко его реализовать с помощью макросов
- убраны RuEn кнопки из макропада первой версии (вряд ли они кому-то были нужны)

**🐞 Исправления**

- отображение времени и режима CAPS WORD на ведомой половинке
- исправлены ошибки в работе макросов
- уменьшен размер прошивки для Planeta v2 (включены ранее выключенные дефолтные оптимизации)
- добавлен `?` в символьный слой для Velvet v2 и Imperial44
- исправлен [трудноуловимый баг](https://t.me/c/1464748383/7588/41874) связанный с зависанием клавиатуры в Mac при работающем Vial (на других ОС этот баг не воспроизводился, но также ожидается улучшение стабильности)
- исправлена сломанная в предыдущих релизах прошивка для Velvet v1

## 3.5

**✨ Новые фичи**

- установлен 10-минутный таймаут выключения экрана для всех клавиатур с экраном
- отображение на экране K:02, K:03, Imperial44 режима CAPS WORD
- косметические и функциональные доработки экрана для клавиатуры Planeta v2
- [цветная подсветка](https://t.me/c/1464748383/37027/40034) теперь есть для всех слоев
- добавлена прошивка для M4CR0Pad v2

**✨ Доработки режима RuEn**

- появилась [документация для режима RuEn](https://github.com/ergohaven/vial-qmk/blob/vial/keyboards/ergohaven/docs/ruen.md)
- теперь происходит меньше переключений раскладки при вводе символов
- новый [режим RuEn word](https://github.com/ergohaven/vial-qmk/blob/vial/keyboards/ergohaven/docs/ruen.md#режим-ruen-word) позволяет ввести слово в английской раскладке и автоматически вернуться на русский
- появилась возможность задать отдельные макросы для переключения на русскую и на английскую раскладку (упрощает синхронизацию раскладки в системе и в клавиатуре)
- поддержана синхронизация раскладки с помощью qmk-hid-host для всех клавиатур

**✨ Поддержка qmk-hid-host для всех клавиатур**

Пользователи клавиатуры Planeta v2 уже знакомы с этой программой, а для других клавиатур поддержка анонсирована только недавно. Эта программа позволяет отобразить на экране клавиатуры текущие время, уровень громкости, раскладку и информацию о проигрываемом медиа. На данный момент полная поддержка только для Planeta v2, но синхронизация раскладки работает для всех клавиатур, а на клавиатурах K:02, K:03, Imperial44 также показывается текущее время.

Настройка программы теперь простая, как никогда раньше. Просто скачайте и запустите наш [форк qmk-hid-host](https://github.com/ergohaven/qmk-hid-host/releases/tag/latest).

На данный момент программа работает в ОС Windows и Linux.

**🚨 Изменения, ломающие совместимость**

- в режиме RuEn вместо макроса M30 теперь используется M0, а также вместо макроса M31 теперь задействованы макросы M1 и M2
- изменены productId у всех клавиатур, скачайте наш [форк qmk-hid-host](https://github.com/ergohaven/qmk-hid-host/releases/tag/latest), чтобы не менять конфиги вручную

**🐞 Исправления**

- исправлена работа экранов во время сна компьютера и при переключении через usb-свитч
- добавлены недостающие русские символы в режим CAPS WORD
- исправлены имена слоев и цвета первых двух слоев
- исправлена версия на экране M4CR0Pad
- раскладка и режим Mac теперь отображаются на ведомой половинке

**♻️ Подкапотные изменения**

- произведена синхронизация изменений с основным репозиторием QMK от февраля 2024
