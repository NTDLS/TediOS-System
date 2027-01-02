# Theme

`API/Theme.h`. The colors that all applications share. The user chooses a [theme](../Guide/Themes.md), light or dark or their own, and that page says what each color is for.

`COLOR_CONTENT`, `COLOR_TEXT` and the others are no colors, but say which color of the theme it is. [Painter](../Forms/Painter.md) and [Canvas](../Libraries/UI.md)
look it up when they draw. So use them instead of numbers, and an application looks right in every theme without doing anything for it.

```cpp
pPainter->FillRect(0, 0, 10, 10, COLOR_CONTENT);		//Looks it up.
const uint uColor = Theme::Color(COLOR_CONTENT);		//0x00RRGGBB. Only needed to calculate with it.
```

| Function | What it does |
|---|---|
| `uint Color(uint uColor)` | The color of a `COLOR_*`, as 0x00RRGGBB. Any other color stays as it is |
| `uint Value(uint uIndex)` | The same for a `THEME_*`, like `THEME_CONTENT` |
| `bool Refresh(const Preferences *pPrefs, bool bAlways = false)` | Reads the theme that the [preferences](Preferences.md) name if it is another one, or if its file has changed, or always with `bAlways`. `true` if a color is another one now: draw everything again. Applications with forms do not need it, the others call it when they start |
| `void SetOwn(const char *sTheme)` | A theme for this application only, whatever the preferences say, like `"Light"` for one whose pictures need a light background. `NULL` goes back to that of the preferences. The name is not copied. Call it before `Application::Initialize()` |
| `uint List(THEMEINFO *pOut, uint uMaxCount)` | The themes that there are, by the name of the file. Returns how many it wrote |

| Member of `THEMEINFO` | Meaning |
|---|---|
| `char sFile[PREFERENCES_VALUE_SIZE]` | What `theme` in `Preferences.yaml` is, like `Dark` for `Dark.yaml` |
| `char sName[PREFERENCES_VALUE_SIZE]` | What the user sees: `name` in the file |

| Constant | Value | Meaning |
|---|---|---|
| `THEME_CONTENT` and the others | 0, 1, 2... | The index of a color. For each `COLOR_*` there is a `THEME_*` |
| `THEME_COLOR_COUNT` | | How many there are |
| `THEME_COLOR(uIndex)` | | The `COLOR_*` of a `THEME_*`: the index, with `THEME_MARKER` (1) in the top byte |
| `THEME_COLOR_LIST(ENTRY)` | | The list that all of them are made from: the name in the source, the name in the files, and the light color. A new color only has to be added there. `THEME_ENTRY` is only for that header |
| `THEME_DIRECTORY` | `System\Themes` | Where the files are |
| `THEME_EXTENSION` | `.yaml` | Of these files |
