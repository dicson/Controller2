#!/usr/bin/env python3
"""Встраивает пользовательскую инструкцию в прошивку.

Скрипт читает `src/инструкция.txt`, разбивает документ на разделы по
заголовкам Markdown, убирает разметку, заменяет символы, которых нет в
шрифтах интерфейса, и создаёт заголовочный файл `include/instruction_text.h`
с массивом разделов для экрана «Инструкция».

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

INTRO_TITLE = "Обзор"
RAW_DELIMITER = ")INSTRUCTION\""

# Замены для символов, которых нет в сгенерированных шрифтах контроллера.
REPLACEMENTS = {
    "→": "->",
}


def is_font_supported(char: str) -> bool:
    """Проверяет, что символ покрыт диапазонами шрифтов Roboto 20 и Bold 24."""
    code = ord(char)
    return (
        char == "\n"
        or 32 <= code <= 127
        or 1024 <= code <= 1103
        or code == 1105
        or code in (171, 176, 187, 215)
        or 8211 <= code <= 8212
        or 8216 <= code <= 8221
        or code == 8230
    )


def clean_inline(text: str) -> str:
    """Убирает Markdown-выделение и моноширинный текст."""
    text = re.sub(r"\*\*(.+?)\*\*", r"\1", text)
    return text.replace("`", "").strip()


def format_heading(line: str, prefix: str) -> str:
    """Готовит заголовок раздела или подраздела к выводу на экран."""
    title = clean_inline(line[len(prefix):])
    return title


def format_body(lines: list[str]) -> str:
    """Готовит текст раздела: списки, подзаголовки и абзацы."""
    result: list[str] = []

    for raw in lines:
        line = raw.rstrip()

        if line.startswith("### "):
            heading = format_heading(line, "### ").rstrip(":") + ":"
            if result and result[-1] != "":
                result.append("")
            result.append(heading)
            continue

        if line.startswith("## ") or line.startswith("# "):
            continue

        line = re.sub(r"^\*\s+", "- ", line)
        line = re.sub(r"^(\d+)\.\s+", r"\1. ", line)
        line = clean_inline(line)
        result.append(line)

    text = "\n".join(result)
    text = re.sub(r"\n{3,}", "\n\n", text).strip()
    return text


def parse_sections(raw: str) -> list[tuple[str, str]]:
    """Разбивает документ на пары «заголовок раздела — текст»."""
    lines = raw.replace("\r\n", "\n").replace("\r", "\n").split("\n")
    sections: list[tuple[str, str]] = []
    intro: list[str] = []
    title: str | None = None
    body: list[str] = []

    for line in lines:
        if line.startswith("# "):
            continue

        if line.startswith("## "):
            if title is not None:
                sections.append((title, format_body(body)))
            elif any(part.strip() for part in intro):
                sections.append((INTRO_TITLE, format_body(intro)))
            title = format_heading(line, "## ")
            body = []
        elif title is None:
            intro.append(line)
        else:
            body.append(line)

    if title is not None:
        sections.append((title, format_body(body)))
    elif any(part.strip() for part in intro):
        sections.append((INTRO_TITLE, format_body(intro)))

    return [(clean_inline(name), text) for name, text in sections if text]


def escape_c_string(text: str) -> str:
    return text.replace("\\", "\\\\").replace('"', '\\"')


def generate() -> Path:
    """Создаёт include/instruction_text.h, если его содержимое изменилось."""
    sections = parse_sections(SOURCE.read_text(encoding="utf-8"))

    processed: list[tuple[str, str]] = []
    for title, text in sections:
        for source, target in REPLACEMENTS.items():
            title = title.replace(source, target)
            text = text.replace(source, target)
        processed.append((title, text))

    unsupported: set[str] = set()
    for title, text in processed:
        for chunk in (title, text):
            unsupported.update(char for char in chunk if not is_font_supported(char))

    if unsupported:
        chars = ", ".join(f"U+{ord(char):04X}" for char in sorted(unsupported))
        raise SystemExit(
            f"В инструкции есть символы, отсутствующие в шрифте: {chars}. "
            "Добавьте их замену в scripts/embed_instruction.py."
        )

    entries: list[str] = []
    for title, text in processed:
        if RAW_DELIMITER in text:
            raise SystemExit("Текст инструкции содержит служебный разделитель C++.")
        entries.append(
            "    {\n"
            f'        "{escape_c_string(title)}",\n'
            f"        R\"INSTRUCTION({text})INSTRUCTION\"\n"
            "    },"
        )

    content = (
        "// Файл создан автоматически из src/инструкция.txt.\n"
        "// Не редактируйте его вручную: запустите scripts/embed_instruction.py.\n"
        "#ifndef INSTRUCTION_TEXT_H\n"
        "#define INSTRUCTION_TEXT_H\n\n"
        "struct InstructionSection {\n"
        "    const char *title;\n"
        "    const char *text;\n"
        "};\n\n"
        "static const InstructionSection instruction_sections[] = {\n"
        + "\n".join(entries)
        + "\n};\n"
        "static const int instruction_sections_count =\n"
        "    sizeof(instruction_sections) / sizeof(instruction_sections[0]);\n\n"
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
