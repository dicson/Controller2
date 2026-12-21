#!/usr/bin/env python3
"""Встраивает пользовательскую инструкцию в прошивку.

Скрипт читает `src/инструкция.txt`, убирает Markdown-разметку, заменяет
символы, которых нет в шрифте `ui_font_ubuntu_20`, и создаёт заголовочный
файл `include/instruction_text.h` с C-строкой для вкладки «Инструкция».

Запускается автоматически перед сборкой PlatformIO и при конфигурации
симулятора интерфейса.
"""

from __future__ import annotations

import re
from pathlib import Path


try:
    # PlatformIO запускает скрипт через SCons, где нет __file__.
    Import("env")  # type: ignore[name-defined]  # noqa: F821
    ROOT = Path(env.subst("$PROJECT_DIR")).resolve()  # type: ignore[name-defined]  # noqa: F821
except NameError:
    ROOT = Path(__file__).resolve().parent.parent

SOURCE = ROOT / "src" / "инструкция.txt"
OUTPUT = ROOT / "include" / "instruction_text.h"

# Замены для типографики, которой нет в сгенерированном шрифте контроллера.
REPLACEMENTS = {
    "«": '"',
    "»": '"',
    "–": "-",
    "—": "-",
    "×": "x",
    "→": "->",
    "180°": "180 градусов",
    "°": " градусов",
    "Ё": "Е",
}


def is_font_supported(char: str) -> bool:
    """Проверяет, что символ покрыт диапазонами ui_font_ubuntu_20."""
    code = ord(char)
    return (
        char == "\n"
        or 32 <= code <= 126
        or 1030 <= code <= 1119
        or 1122 <= code <= 1123
    )


def format_text(raw: str) -> str:
    """Готовит текст инструкции к выводу на экран."""
    lines = raw.replace("\r\n", "\n").replace("\r", "\n").split("\n")
    result: list[str] = []
    skipped_title = False

    for line in lines:
        # Заголовок файла дублирует название экрана, поэтому его пропускаем.
        if not skipped_title and line.startswith("# "):
            skipped_title = True
            continue

        if line.startswith("### "):
            line = line[4:]
        elif line.startswith("## "):
            line = line[3:]
        elif line.startswith("# "):
            line = line[2:]

        # Пункты Markdown превращаем в обычные строки с дефисом.
        line = re.sub(r"^\*\s+", "- ", line)
        # Убираем выделение жирным и моноширинный текст.
        line = re.sub(r"\*\*(.+?)\*\*", r"\1", line)
        line = line.replace("`", "")
        result.append(line.rstrip())

    text = "\n".join(result).strip("\n") + "\n"

    for source, target in REPLACEMENTS.items():
        text = text.replace(source, target)

    unsupported = sorted({char for char in text if not is_font_supported(char)})
    if unsupported:
        chars = ", ".join(f"U+{ord(char):04X}" for char in unsupported)
        raise SystemExit(
            f"В инструкции есть символы, отсутствующие в шрифте: {chars}. "
            "Добавьте их замену в scripts/embed_instruction.py."
        )

    return text


def generate() -> Path:
    """Создаёт include/instruction_text.h, если его содержимое изменилось."""
    text = format_text(SOURCE.read_text(encoding="utf-8"))
    content = (
        "// Файл создан автоматически из src/инструкция.txt.\n"
        "// Не редактируйте его вручную: запустите scripts/embed_instruction.py.\n"
        "#ifndef INSTRUCTION_TEXT_H\n"
        "#define INSTRUCTION_TEXT_H\n\n"
        'static const char instruction_text[] = R"INSTRUCTION('
        f"{text}"
        ')INSTRUCTION";\n\n'
        "#endif // INSTRUCTION_TEXT_H\n"
    )

    if OUTPUT.exists() and OUTPUT.read_text(encoding="utf-8") == content:
        return OUTPUT

    OUTPUT.parent.mkdir(parents=True, exist_ok=True)
    OUTPUT.write_text(content, encoding="utf-8", newline="\n")
    return OUTPUT


def main() -> None:
    generate()


main()
