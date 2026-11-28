# Creating Custom Translation Packs

GoldSrc Sprite Studio supports external UTF-8 JSON translation packs loaded automatically at startup without recompiling.

## Directory Location

You can open the custom translations folder directly inside the application via:
`Help → Open Translations Folder` or `Preferences → Language → Open Translations Folder`.

On each platform, Qt resolves this via `QStandardPaths::AppDataLocation`:
- **Windows**: `%APPDATA%\GoldSrcSpriteStudio\GoldSrcSpriteStudio\translations\`
- **Linux / FreeBSD**: `~/.local/share/GoldSrcSpriteStudio/GoldSrcSpriteStudio/translations/`
- **macOS**: `~/Library/Application Support/GoldSrcSpriteStudio/GoldSrcSpriteStudio/translations/`

## Exporting a Template

Use `Help → Export Translation Template...` (or `Preferences → Language → Export Translation Template...`) to save a complete `template_xx.json` file containing every English key.

## JSON Schema

```json
{
  "language": "de",
  "display_name": "Deutsch",
  "version": 1,
  "translations": {
    "menu.file": "&Datei",
    "menu.edit": "&Bearbeiten",
    "action.open": "Öffnen...",
    "action.save": "Speichern"
  }
}
```

- `language`: Non-empty language identifier (e.g., `"de"`, `"fr"`, `"es"`, `"uk"`).
- `display_name`: Human-readable language name shown in Preferences.
- `version`: Integer >= `1`.
- `translations`: JSON object mapping translation keys to UTF-8 strings.

Any missing keys automatically fall back to English. Invalid or malformed JSON files are skipped safely with an error notice in `Preferences → Language`.
