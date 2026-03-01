# Быстрый старт — asm580

Краткое руководство для сборки первого проекта и типичных сценариев.

## 1. Сборка ассемблера

```bash
g++ -std=c++11 -o asm580 asm580_canon.cpp
```

Получится исполняемый файл `asm580` (или `asm580.exe` под Windows).

## 2. Первая программа

Создайте файл `hello.asm`:

```asm
        ORG 0
        MVI A, 1
        MVI B, 2
        ADD B
        HLT
        END
```

Соберите в бинарник:

```bash
asm580 hello.asm hello.bin
```

Проверка: вывод «Assembly completed successfully!», в каталоге появился `hello.bin`.

## 3. Основные команды

| Задача | Команда |
|--------|--------|
| Бинарный вывод (по умолчанию) | `asm580 prog.asm prog.bin` |
| Intel HEX | `asm580 prog.asm prog.hex -f hex` |
| Объектный файл (.obj) | `asm580 prog.asm prog.obj -f obj` |
| Листинг | `asm580 prog.asm prog.bin -l list.txt` |
| MAP-файл символов | `asm580 prog.asm prog.bin -m map.txt` |
| Метки для дизассемблера | `asm580 prog.asm prog.bin -L labels.txt` |
| Включить предупреждения | `asm580 prog.asm prog.bin -W` |
| Режим 8080 (предупреждения для 8085-инструкций) | `asm580 prog.asm prog.bin -cpu 8080` |
| Пути для #include | `asm580 prog.asm prog.bin -I include -I lib` |

## 4. Пример с метками и EQU

```asm
        ORG 0
ZERO    EQU 0
START:  LXI SP, STACK
        MVI A, ZERO
        JMP LOOP
LOOP:   DCR A
        JNZ LOOP
        HLT
        DS 16
STACK:  END
```

```bash
asm580 prog.asm prog.bin -l list.txt -m map.txt
```

## 5. Пример с #include и препроцессором

**main.asm:**

```asm
        #include "defs.asm"
        ORG 0
        JMP MAIN
        #include "handlers.asm"
MAIN:   HLT
        END
```

Сборка с каталогом для включений:

```bash
asm580 main.asm main.bin -I .
```

## 6. Пример с макросом и секцией

```asm
        SECTION CODE
        ORG 0
MYMACRO MACRO x, y
        MVI A, x
        ADD y
        ENDM
        MYMACRO 1, 2
        SECTION DATA
BUF:    DS 10
        END
```

```bash
asm580 prog.asm prog.bin -f bin
```

## 7. Объектный файл (EXTRN/PUBLIC)

**mod1.asm:**

```asm
        PUBLIC ENTRY
        SECTION CODE
        ORG 0
ENTRY:  MVI A, 1
        CALL HELPER
        HLT
HELPER: RET
        END
```

**mod2.asm** (внешний вызов):

```asm
        EXTRN ENTRY
        SECTION CODE
        ORG 0
        JMP ENTRY
        END
```

Сборка в .obj для последующей линковки:

```bash
asm580 mod1.asm mod1.obj -f obj
asm580 mod2.asm mod2.obj -f obj
```

Линкер в данной версии не входит; формат .obj описан в [OBJ_FORMAT.md](OBJ_FORMAT.md).

## 8. Частые опции в одной команде

```bash
asm580 prog.asm prog.bin -l list.txt -m map.txt -L labels.txt -f hex -W -I include
```

Подробное описание всех директив и опций — в [DOCUMENTATION.md](DOCUMENTATION.md).
