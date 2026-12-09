# Запуск в VS Code на Windows 10

Инструкция для ветки `new-sol-v1` и 64-битной Windows 10. В этой ветке нет готовой настройки кнопки запуска VS Code. Сначала соберём приложение в терминале командой `make exe`, затем настроим кнопку. При запуске из папки с `Makefile` программа находит словари в `lib`.

## 1. Установи инструменты один раз

1. Если Git ещё не установлен, скачай и запусти установщик. [Git для Windows](https://git-scm.com/download/win)
2. В VS Code открой **Расширения** (`Ctrl+Shift+X`). В поиске набери `C/C++`, выбери расширение от Microsoft и нажми **Установить**. [Страница расширения](https://marketplace.visualstudio.com/items?itemName=ms-vscode.cpptools)
3. Установи MSYS2 (установщик `x86_64`) в `C:\msys64`. Для установщика нужна Windows 10 версии 1809 или новее. [Скачать MSYS2](https://www.msys2.org/)
4. Через меню «Пуск» открой **MSYS2 UCRT64** и выполни команду обновления.

   ```bash
   pacman -Syu
   ```

   Если окно закроется во время обновления, снова открой **MSYS2 UCRT64** и повтори `pacman -Syu`. Когда обновление завершится, установи компилятор `g++`, отладчик `gdb` и `make`. Подтверди установку клавишей `Enter`.

   ```bash
   pacman -S --needed make mingw-w64-ucrt-x86_64-gcc mingw-w64-ucrt-x86_64-gdb
   ```

## 2. Скачай или обнови ветку

**Если скачиваешь проект заново**, открой PowerShell в папке, где хочешь его сохранить, и выполни команды.

```powershell
git clone --branch new-sol-v1 https://github.com/sabinapasabekova6-dot/rhyme_semester_7_technologies.git rhyme-new-sol-v1
if ($LASTEXITCODE -eq 0) {
    code .\rhyme-new-sol-v1\rhyme_semester_7_technologies
}
```

**Если проект уже скачан через Git**, в VS Code выбери **Файл → Открыть папку…** и открой внутреннюю папку `rhyme_semester_7_technologies`. Это папка, где рядом лежат `Makefile`, `src`, `lib` и `test_MI.txt`. Затем выбери **Терминал → Создать терминал** и выполни в PowerShell команды ниже. Если открылся другой терминал, нажми стрелку `▾` рядом с `+` в правом верхнем углу панели **Терминал** и выбери **PowerShell** или **Windows PowerShell**.

```powershell
git fetch origin
if ($LASTEXITCODE -eq 0) {
    git switch new-sol-v1
    if ($LASTEXITCODE -eq 0) {
        git pull --ff-only origin new-sol-v1
    }
}
```

Если Git остановился из-за локальных изменений или расхождения веток, можно скачать отдельную копию по первому варианту. Если команда `code` недоступна, открой `rhyme-new-sol-v1\rhyme_semester_7_technologies` через **Файл → Открыть папку…**.

## 3. Проверь сборку и запуск через терминал VS Code

В окне VS Code с проектом выбери **Терминал → Создать терминал**, если терминал ещё закрыт. В PowerShell, открытом в папке с `Makefile`, вставь этот блок. Он запускает `make exe` в среде MSYS2, затем открывает программу, если сборка прошла успешно.

```powershell
$env:MSYSTEM = 'UCRT64'
$env:CHERE_INVOKING = '1'
& 'C:\msys64\usr\bin\bash.exe' --login -c 'make exe'
if ($LASTEXITCODE -eq 0) {
    .\bin\rhyme_semester_7_technologies.exe
}
```

Когда программа попросит имя файла, введи `test_MI.txt` и нажми `Enter`. При повторном запуске введи `y`, если хочешь перезаписать результаты. Рядом с исходным текстом появятся `test_MI_numbered_sentences.txt` и `test_MI_result_file.txt`. Чтобы выйти, введи `#` и нажми `Enter`.

## 4. Настрой зелёную кнопку запуска

### Создай настройки запуска

После выхода из программы на вкладке **Терминал** снова появится приглашение PowerShell `PS …>`. Вставь туда блок целиком и нажми `Enter`, если последняя строка ещё ждёт ввода. Блок создаст `.vscode/tasks.json` и `.vscode/launch.json` рядом с `Makefile`. Если такие файлы уже есть, их копии сохранятся с расширением `.bak`.

```powershell
& {
    New-Item -ItemType Directory -Path .vscode -Force -ErrorAction Stop | Out-Null
    $stamp = Get-Date -Format 'yyyyMMdd-HHmmssfff'
    foreach ($file in '.vscode\tasks.json', '.vscode\launch.json') {
        if (Test-Path -LiteralPath $file) {
            Copy-Item -LiteralPath $file -Destination "$file.$stamp.bak" -ErrorAction Stop
        }
    }

@'
{
  "version": "2.0.0",
  "tasks": [
    {
      "label": "Build rhyme (Windows)",
      "type": "process",
      "command": "C:/msys64/usr/bin/bash.exe",
      "args": ["--login", "-c", "make exe"],
      "options": {
        "cwd": "${workspaceFolder}",
        "env": { "MSYSTEM": "UCRT64", "CHERE_INVOKING": "1" }
      },
      "problemMatcher": ["$gcc"],
      "group": { "kind": "build", "isDefault": true }
    }
  ]
}
'@ | Set-Content -LiteralPath .vscode\tasks.json -Encoding Ascii -ErrorAction Stop

@'
{
  "version": "0.2.0",
  "configurations": [
    {
      "name": "Rhyme (Windows)",
      "type": "cppdbg",
      "request": "launch",
      "program": "${workspaceFolder}/bin/rhyme_semester_7_technologies.exe",
      "cwd": "${workspaceFolder}",
      "externalConsole": false,
      "MIMode": "gdb",
      "miDebuggerPath": "C:/msys64/ucrt64/bin/gdb.exe",
      "preLaunchTask": "Build rhyme (Windows)"
    }
  ]
}
'@ | Set-Content -LiteralPath .vscode\launch.json -Encoding Ascii -ErrorAction Stop
}
```

### Выбери проект и нажми зелёную кнопку

1. На вертикальной панели слева нажми **Запуск и отладка**. У этого значка треугольник и жук. Ту же панель открывает `Ctrl+Shift+D`.
2. Вверху панели **Запуск и отладка** нажми стрелку `▾` справа от поля с названием конфигурации и выбери **Rhyme (Windows)**. Название задано в `launch.json`, поэтому в русском интерфейсе оно написано так же. Если **Rhyme (Windows)** уже выбрано, переходи к следующему шагу.
3. Нажми зелёный треугольник `▶` слева от **Rhyme (Windows)**. При наведении на него появится подсказка **Начать отладку**. Тот же запуск можно выполнить клавишей `F5` или через верхнее меню **Выполнить → Запустить отладку**.
4. Дождись сборки. Внизу открой вкладку **Терминал** и найди строку `Введите имя входного файла (или # для выхода):`. Щёлкни в этом терминале, введи `test_MI.txt` и нажми `Enter`. Если программа спросит о перезаписи, ответь `y`, чтобы проверить создание файлов заново. Для выхода введи `#`.

При следующем запуске можно сразу нажать `F5`, если в панели по-прежнему выбрано **Rhyme (Windows)**. Для обычного запуска без отладчика есть **Выполнить → Запуск без отладки** (`Ctrl+F5`). В обеих командах VS Code перед запуском вызывает `make exe`. [Документация VS Code по запуску C++](https://code.visualstudio.com/docs/cpp/config-mingw), [русские подписи VS Code](https://github.com/microsoft/vscode-loc/blob/main/i18n/vscode-language-pack-ru/translations/main.i18n.json)

### Если запуск через кнопку не получился

- **В панели слева нет Rhyme (Windows).** Открой **Проводник** (`Ctrl+Shift+E`) и проверь, что `.vscode/launch.json` и `.vscode/tasks.json` лежат в папке с `Makefile`. Если оба файла на месте, проверь, что расширение **C/C++** включено, затем нажми `Ctrl+Shift+P` и выбери **Перезагрузить окно**.
- **Внизу написано «Ограниченный режим».** Нажми эту надпись и выбери **Доверять**, если доверяешь авторам проекта. В ограниченном режиме VS Code отключает отладку.
- **Кнопка справа вверху предлагает «Запустить файл C/C++» или «Сборка и отладка активного файла».** Это меню открытого исходника. Для сборки всего проекта перейди в левую панель **Запуск и отладка** и нажми `▶` рядом с **Rhyme (Windows)**.
- **Запуск прошёл, но поля ввода нет.** Открой **Вид → Терминал**. Если терминалов несколько, выбери тот, в котором появилось сообщение `Анализ рифмующихся глаголов`.

## Если что-то пошло не так

| Что видно | Что проверить |
| --- | --- |
| `bash.exe` не найден | Если MSYS2 установлен в другую папку, укажи свой путь в команде запуска и в обоих файлах `.vscode`. |
| `make: command not found` или `g++: command not found` | Проверь, что установка пакетов в **MSYS2 UCRT64** завершилась. |
| `No rule to make target 'exe'` или программа не видит `lib` | Проверь, что в открытой папке видны `Makefile` и `lib`. |
| Программа не открывает свой `.txt` | Сохрани файл в UTF-8 рядом с `Makefile` и для проверки дай ему имя латиницей, например `input.txt`. Вводи имя без кавычек. |

Если сборка всё ещё падает, скопируй из вкладки **Терминал** первую строку с ошибкой и несколько строк рядом. По ним можно выяснить причину.
