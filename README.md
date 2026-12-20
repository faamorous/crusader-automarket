# AutoMarket UA 1.0

[English](#english) · [Українська](#ukrainian) · [Build / Збірка](#build)

**Stronghold Crusader HD 1.41 · Windows x86 · Single player / Одиночна гра**

<a id="english"></a>
## English

AutoMarket UA buys and sells goods at your marketplace while you build or command troops. Press **M** to see stock and edit thresholds for 20 goods. The menu starts in Ukrainian. Click **EN** in the title bar to switch to English.

For example, set wood to **Buy below 20** and **Sell above 150**. At 19 the mod requests a purchase, at 151 it requests a sale. From 20 through 150 it does nothing. The game trades in lots, so the resulting stock may cross a threshold. Leave a gap between limits. A guard suppresses a reversal at the same observed post-trade stock until stock or limits change.

### Installation

1. Close the game. Open the Steam installation folder containing `Stronghold Crusader.exe`.
2. Back up any existing `dplayx.dll` and settings outside the game folder. Other mods using that DLL may conflict.
3. Extract **dplayx.dll** from a built Win32 package next to the executable. GitHub source archives contain no compiled mod.
4. Start a single-player match and build a marketplace. Press **M**, then **EN**. Press **F8** to pause automation before editing. New installations start active with buy 0 and sell 500. Use the Auto checkbox to disable a resource completely.

| Control | Effect |
|---|---|
| M / Esc | Toggle the menu / cancel input or close |
| F8 or status button | Pause or resume all automatic trading, without pausing the game |
| Click a number, type, Enter | Set a limit from 0 to 500. Buy cannot exceed sell |
| + / − or mouse wheel | Step by 1. Hold Shift for 10 or Ctrl for 50 |
| Star / Auto | Add to favorites / toggle both trade directions for this resource |
| Drag title bar / UA | Move the window / switch to Ukrainian |
| Reset, then Confirm | Reset all limits and favorites and enable every row |

The mod saves limits and favorites in `automarket.json`, language and position in `automarket-ui.txt`, and diagnostics in `automarket.log` beside the game. Settings apply across missions. Pause resets on relaunch. If settings fail to load, inspect the log and back up the affected file before renaming it. To uninstall, close the game, remove the mod DLL and restore the previous DLL if applicable.

The Ukrainian Steam 1.41 build was used for gameplay testing of the original ledger. Retest the final build on both game languages. Multiplayer, Extreme and combinations with other mods are outside this release’s test scope.

<a id="ukrainian"></a>
## Українська

AutoMarket UA автоматично купує й продає товари на ринку, поки ти будуєш замок або керуєш військом. Натисни **M**, щоб побачити запаси й налаштувати ліміти для 20 товарів. Мова меню за замовчуванням — українська.

Наприклад, для дерева встанови **«Купити до» 20** і **«Продати понад» 150**. Коли залишиться 19 одиниць, мод спробує купити дерево. Коли буде 151 — продати. Від 20 до 150 включно він не торгує. Гра проводить угоди партіями, тому залишай проміжок між лімітами. Якщо мод одразу побачив результат угоди, він не проводить зворотну операцію, доки запас або ліміти не зміняться.

### Встановлення

1. Закрий гру. У Steam відкрий папку з файлом `Stronghold Crusader.exe`.
2. Якщо там є `dplayx.dll` або налаштування, збережи копії поза папкою гри. Інші моди з такою ж назвою DLL можуть конфліктувати.
3. Розпакуй **dplayx.dll** зі збірки Win32 поруч із файлом гри. Архіви вихідного коду GitHub не містять готової DLL.
4. Почни одиночну гру, побудуй ринок і натисни **M**. Поки налаштовуєш пороги, можна призупинити торгівлю клавішею **F8**. Початкові пороги — 0 і 500, усі рядки активні. Щоб повністю вимкнути торгівлю товаром, зніми галочку «Авто».

| Керування | Дія |
|---|---|
| M / Esc | Відкрити чи закрити меню / скасувати введення або закрити вікно |
| F8 або кнопка стану | Призупинити чи відновити автоторгівлю. Гра продовжується |
| Клік по числу, цифри, Enter | Встановити ліміт від 0 до 500. Поріг купівлі не перевищує поріг продажу |
| + / − або колесо миші | Змінити на 1, із Shift на 10, із Ctrl на 50 |
| Зірка / Авто | Додати до обраного / увімкнути або вимкнути обидва напрямки торгівлі |
| Перетягування за заголовок / EN | Перемістити вікно / перейти на англійську |
| Скинути → Так, скинути | Очистити обране, відновити ліміти й увімкнути всі рядки |

Поруч із грою мод зберігає ліміти й обране в `automarket.json`, мову й позицію вікна в `automarket-ui.txt`, журнал у `automarket.log`. Налаштування спільні для всіх місій. Після перезапуску пауза скидається. Якщо файл налаштувань не читається, перевір журнал і зроби резервну копію перед перейменуванням файла. Для видалення закрий гру, прибери DLL мода та поверни попередню DLL, якщо вона була.

Попередню версію таблиці перевірено в місіях української Steam-версії 1.41. Фінальну збірку варто повторно перевірити на обох мовах гри. Мультиплеєр, Extreme та сумісність з іншими модами не входять до перевірок цього релізу.

<a id="build"></a>
## Build / Збірка

Use MSYS2 UCRT64 from the repository root with Git, Windows CMake 3.30+ and the 32-bit MinGW compiler.
Виконуй із кореня репозиторію в MSYS2 UCRT64. Потрібні Git, CMake 3.30+ для Windows і 32-бітний компілятор MinGW.

```bash
git submodule update --init --recursive
pacman -S --needed mingw-w64-i686-gcc mingw-w64-ucrt-x86_64-ninja
export PATH="/mingw32/bin:/c/Program Files/CMake/bin:$PATH"
g++ -dumpmachine  # i686-w64-mingw32
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_C_COMPILER=gcc -DCMAKE_CXX_COMPILER=g++ -DCMAKE_POLICY_VERSION_MINIMUM=3.5 -DBUILD_TESTING=ON
cmake --build build --parallel
ctest --test-dir build --output-on-failure
```

Output / Результат — `build/dplayx.dll`.

## Credits / Подяки

Fork of [Ciptik’s Conditional Trading](https://github.com/Ciptik/crusader-automarket) by [faamorous](https://github.com/faamorous). [MIT license](LICENSE). Includes [MinHook](https://github.com/TsudaKageyu/minhook) and [picojson 1.3.0](src/vendor/picojson.h) under their respective licenses. Unofficial fan project.

### Release automation / Публікація

The Windows workflow builds and tests on pushes to main and release branches, and on pull requests. In this fork a main commit whose title starts with `Release AutoMarket UA 1.0.0` publishes the tested ZIP and checksum. The manual **Publish** input on main can retry publication. Existing releases are never replaced.

Windows-збірка й тести запускаються після змін у main та гілках release, а також для pull request. У цьому форку коміт у main із заголовком, що починається з `Release AutoMarket UA 1.0.0`, публікує перевірений ZIP і контрольну суму. За потреби публікацію можна повторити через **Publish** у ручному запуску на main. Наявний реліз не перезаписується.
